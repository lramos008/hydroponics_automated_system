"""Corta el broker, manda eventos como STM32 y verifica que lleguen al reconectar."""
import binascii, json, os, subprocess, sys, threading, time
import serial

M = r"C:\Program Files\mosquitto"
CONF = sys.argv[1]
BROKER_PID = int(sys.argv[2])


def log(*a):
    print(time.strftime("%H:%M:%S"), *a, flush=True)


port = serial.Serial()
port.port, port.baudrate, port.timeout = "COM3", 115200, 0.2
port.dtr = port.rts = False
port.open()


def status():
    port.reset_input_buffer()
    port.write(b"\nestado\n")
    end, data = time.time() + 2, b""
    while time.time() < end:
        data += port.read(port.in_waiting or 1)
    lines = [x for x in data.decode("utf-8", "replace").splitlines() if x.startswith("stm32=")]
    return lines[-1] if lines else "sin respuesta"


def send(tipo, msg):
    body = json.dumps({"t": tipo, "d": {"hora": time.strftime("%H:%M:%S"), "msg": msg}},
                      separators=(",", ":"), ensure_ascii=False).encode()
    port.write(body + b"*%04X\n" % binascii.crc_hqx(body, 0xFFFF))
    log("STM32 ->", tipo, msg)
    time.sleep(1)


received = []
sub = subprocess.Popen([os.path.join(M, "mosquitto_sub.exe"), "-h", "localhost", "-p", "1884",
                        "-q", "1", "-t", "has/eventos", "-t", "has/alarmas", "-v", "-R"],
                       stdout=subprocess.PIPE)


def reader():
    for raw in sub.stdout:
        line = raw.decode("utf-8", "replace").strip()
        received.append(line)
        log("PC <-", line)


threading.Thread(target=reader, daemon=True).start()
time.sleep(2)
log("antes del corte:", status())
send("eventos", "control: con enlace")
time.sleep(3)

subprocess.run(["taskkill", "/F", "/PID", str(BROKER_PID)], check=True, capture_output=True)
log("BROKER CORTADO")
time.sleep(5)
for i in (1, 2, 3):
    send("eventos", f"evento {i} durante el corte")
send("alarmas", "alarma durante el corte")
time.sleep(45)
log("antes de restablecer:", status())
subprocess.run(["powershell", "-NoProfile", "-Command",
                f"Start-Process \"$env:ProgramFiles\\mosquitto\\mosquitto.exe\" -ArgumentList '-c', '\"{CONF}\"' -WindowStyle Minimized"],
               check=True)
log("BROKER RESTABLECIDO")
time.sleep(40)
log("después:", status())
sub.kill()
port.close()
esperados = ["control: con enlace", "evento 1", "evento 2", "evento 3", "alarma durante"]
for e in esperados:
    print(f"{e:22} recibido {sum(e in r for r in received)} vez/veces")
