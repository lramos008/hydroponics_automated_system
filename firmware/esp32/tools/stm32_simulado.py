"""STM32 simulado en la PC: habla con el ESP32 por el puerto serie.

    este script --COM--> ESP32 --WiFi/MQTT--> Mosquitto --> dashboard

Sin WiFi hace además de puente: lleva al broker local lo que el ESP32 publica y le
devuelve los comandos (con --sin-puente no, cuando el ESP32 ya está en la red).
Compila el simulador (components/has_core) con gcc la primera vez.
"""
import argparse
import os
import pathlib
import subprocess
import tempfile
import threading
import time

import serial

ROOT = pathlib.Path(__file__).resolve().parents[1]
MOSQUITTO = os.path.join(os.environ.get("ProgramFiles", r"C:\Program Files"), "mosquitto")
RETAINED = {"has/estado", "has/actuadores", "has/dosis", "has/ajustes", "has/calibracion",
            "has/perfil", "has/equipo"}


def build():
    core = ROOT / "components" / "has_core"
    cjson = next((ROOT / "managed_components").rglob("cJSON.c"), None)
    if cjson is None:
        raise SystemExit("Falta cJSON: compilar antes el firmware (idf.py build).")
    sources = [ROOT / "tools" / "stm32_host.c", core / "has_sim.c", core / "has_proto.c", cjson]
    exe = pathlib.Path(tempfile.gettempdir()) / "has_stm32_simulado.exe"
    subprocess.run(["gcc", "-std=gnu11", "-O1", f"-I{core / 'include'}", f"-I{cjson.parent}",
                    *map(str, sources), "-lm", "-o", str(exe)], check=True)
    return exe


def mosquitto(name, *args, **kwargs):
    return subprocess.Popen([os.path.join(MOSQUITTO, name), "-h", "localhost", "-p", "1883", *args], **kwargs)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--puerto", default="COM3")
    parser.add_argument("--sin-puente", action="store_true", help="el ESP32 ya publica por WiFi")
    args = parser.parse_args()

    sim = subprocess.Popen([str(build())], stdin=subprocess.PIPE, stdout=subprocess.PIPE)
    port = serial.Serial()
    port.port, port.baudrate, port.timeout = args.puerto, 115200, 0.1
    port.dtr = port.rts = False  # no reiniciar la placa al abrir
    port.open()
    serial_lock, sim_lock = threading.Lock(), threading.Lock()
    done = threading.Event()

    def to_esp(line):
        with serial_lock:
            port.write(line.rstrip(b"\r\n") + b"\n")

    def to_sim(line):
        with sim_lock:
            sim.stdin.write(line + b"\n")
            sim.stdin.flush()

    def from_sim():
        for line in sim.stdout:
            to_esp(line)

    def clock():
        while not done.wait(1):
            to_sim(b"#paso")

    threading.Thread(target=from_sim, daemon=True).start()
    threading.Thread(target=clock, daemon=True).start()

    publishers, subscriber = {}, None

    def publish(topic, payload):
        pub = publishers.get(topic)
        if pub is None or pub.poll() is not None:
            extra = ["-r"] if topic in RETAINED else []
            pub = publishers[topic] = mosquitto("mosquitto_pub.exe", "-t", topic, "-l", *extra,
                                                stdin=subprocess.PIPE)
        pub.stdin.write(payload + b"\n")
        pub.stdin.flush()

    if not args.sin_puente:
        # -R descarta comandos retenidos, igual que el ESP32.
        subscriber = mosquitto("mosquitto_sub.exe", "-t", "has/cmd", "-R", stdout=subprocess.PIPE)

        def commands():
            for line in subscriber.stdout:
                to_esp(b"cmd " + line)

        threading.Thread(target=commands, daemon=True).start()
        to_esp(f"hora {int(time.time())}".encode())
        to_esp(b"usb on")
    print(f"STM32 simulado en {args.puerto}. Ctrl+C para cortar.", flush=True)

    buffer = b""
    try:
        while sim.poll() is None:
            buffer += port.read(port.in_waiting or 1)
            *lines, buffer = buffer.split(b"\n")
            for line in lines:
                line = line.strip()
                if line.startswith(b"{"):  # del ESP32 al STM32
                    to_sim(line)
                elif line.startswith(b"@has/"):  # copia de lo publicado
                    if not args.sin_puente:
                        topic, _, payload = line[1:].partition(b" ")
                        publish(topic.decode(), payload)
                elif line:
                    print("esp32:", line.decode("utf-8", "replace"), flush=True)
    except KeyboardInterrupt:
        pass
    finally:
        done.set()
        if not args.sin_puente:
            to_esp(b"usb off")
            publish("has/estado", b"offline")
        for process in publishers.values():
            process.stdin.close()
            process.wait(timeout=5)
        if subscriber:
            subscriber.kill()
        sim.kill()
        port.close()


if __name__ == "__main__":
    main()
