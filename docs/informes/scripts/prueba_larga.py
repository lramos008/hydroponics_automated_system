"""Prueba larga: huecos en las mediciones, comandos sin respuesta, errores y memoria libre.

Uso: soak.py minutos ruta_de_stm32_simulado.py
"""
import json
import os
import subprocess
import sys
import threading
import time

import serial

M = r"C:\Program Files\mosquitto"
BROKER = ["-h", "localhost", "-p", "1884"]
minutes, sim_script = float(sys.argv[1]), sys.argv[2]
log_path = os.path.join(os.path.dirname(__file__), "soak_sim.log")


def stamp():
    return time.strftime("%H:%M:%S")


def status():
    """Pregunta 'estado' a la placa; COM3 tiene que estar libre."""
    port = serial.Serial()
    port.port, port.baudrate, port.timeout = "COM3", 115200, 0.2
    port.dtr = port.rts = False
    port.open()
    port.reset_input_buffer()
    port.write(b"\nestado\n")
    end, data = time.time() + 4, b""
    while time.time() < end:
        data += port.read(port.in_waiting or 1)
    port.close()
    lines = [x for x in data.decode("utf-8", "replace").splitlines() if x.startswith("stm32=")]
    return lines[-1] if lines else "sin respuesta"


print(stamp(), "inicio:", status(), flush=True)
log = open(log_path, "wb")
sim = subprocess.Popen([sys.executable, "-u", sim_script, "--sin-puente", "--puerto", "COM3"],
                       stdout=log, stderr=log)
time.sleep(10)

sub = subprocess.Popen([os.path.join(M, "mosquitto_sub.exe"), *BROKER, "-t", "has/#", "-v", "-R"],
                       stdout=subprocess.PIPE)
stats = {"sensores": 0, "huecos": 0, "mayor": 0.0, "comandos": 0, "sin_respuesta": 0, "peor_ms": 0.0}
last = time.time()
waiting = {}
reply = threading.Event()


def reader():
    global last
    for raw in sub.stdout:
        topic, _, payload = raw.decode("utf-8", "replace").strip().partition(" ")
        now = time.time()
        if topic == "has/sensores":
            gap = now - last
            stats["sensores"] += 1
            stats["mayor"] = max(stats["mayor"], gap)
            if gap > 3:
                stats["huecos"] += 1
                print(stamp(), f"hueco de {gap:.1f} s", flush=True)
            last = now
        elif topic == "has/actuadores" and json.loads(payload)["modo"] == waiting.get("modo"):
            reply.set()
        elif topic == "has/estado":
            print(stamp(), "estado:", payload, flush=True)


threading.Thread(target=reader, daemon=True).start()
end, next_report = time.time() + minutes * 60, time.time() + 1800
while time.time() < end and sim.poll() is None:
    for mode in ("manual", "auto"):
        reply.clear()
        waiting["modo"] = mode
        start = time.time()
        subprocess.run([os.path.join(M, "mosquitto_pub.exe"), *BROKER, "-t", "has/cmd", "-s"],
                       input=json.dumps({"modo": mode}).encode(), check=False)
        stats["comandos"] += 1
        if reply.wait(10):
            stats["peor_ms"] = max(stats["peor_ms"], (time.time() - start) * 1000)
        else:
            stats["sin_respuesta"] += 1
            print(stamp(), "sin respuesta a modo", mode, flush=True)
    time.sleep(60)
    if time.time() > next_report:
        print(stamp(), "parcial:", stats, flush=True)
        next_report += 1800

died = sim.poll() is not None
sub.kill()
sim.kill()
log.close()
time.sleep(5)
print(stamp(), "simulador se cortó solo:", died)
print("resumen:", stats)
with open(log_path, "rb") as f:
    errors = [x for x in f.read().decode("utf-8", "replace").splitlines() if x.startswith("esp32: E ")]
print("errores en la placa:", len(errors), errors[:5])
print(stamp(), "final:", status())
