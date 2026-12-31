"""STM32 simulado en la PC: habla con el ESP32 por el puerto serie.

    este script --COM--> ESP32 --WiFi/MQTT--> Mosquitto --> dashboard

Sin WiFi hace además de puente: lleva al broker local lo que el ESP32 publica y le
devuelve los comandos (con --sin-puente no, cuando el ESP32 ya está en la red).
También imita el bootloader del STM32 cuando el ESP32 va a actualizar su firmware.
Compila el simulador (components/has_core) con gcc la primera vez.
"""
import argparse
import os
import pathlib
import re
import subprocess
import tempfile
import threading
import time

import serial

import bootloader_simulado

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
    parser.add_argument("--fallar-grabacion", action="store_true", help="la primera grabación falla a la mitad")
    args = parser.parse_args()

    exe = build()

    version = "1.0"

    def start_sim():
        return subprocess.Popen([str(exe), version], stdin=subprocess.PIPE, stdout=subprocess.PIPE)

    sim = start_sim()
    in_bootloader = threading.Event()
    fail_next, broken = args.fallar_grabacion, False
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
            if sim.poll() is None:
                sim.stdin.write(line + b"\n")
                sim.stdin.flush()

    def from_sim(process):
        for line in process.stdout:
            if not in_bootloader.is_set():
                to_esp(line)

    def clock():
        while not done.wait(1):
            to_sim(b"#paso")

    threading.Thread(target=from_sim, args=(sim,), daemon=True).start()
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

    def read_exact(n):
        nonlocal buffer
        limit = time.time() + 60
        while len(buffer) < n:
            buffer += port.read(port.in_waiting or 1)
            if time.time() > limit:
                raise bootloader_simulado.Exit("el ESP32 dejó de hablar")
        data, buffer = buffer[:n], buffer[n:]
        return data

    def write_raw(data):
        with serial_lock:
            port.write(data)

    def bootloader():
        nonlocal sim, fail_next, broken, version
        print("esp32 pide el bootloader", flush=True)
        in_bootloader.set()
        with sim_lock:
            sim.kill()
        try:
            bootloader_simulado.run(read_exact, write_raw, fail_next)
        except bootloader_simulado.Exit as error:
            print(f"bootloader: {error}", flush=True)
        in_bootloader.clear()
        # Grabado a medias, el STM32 real no arranca: queda mudo hasta regrabarlo.
        broken, fail_next = fail_next, False
        if broken:
            print("bootloader: el STM32 queda sin firmware válido", flush=True)
            return
        # La versión la trae el firmware grabado.
        if bootloader_simulado.FLASH_FILE.exists():
            found = re.search(rb"HAS-VERSION=([0-9.]+)\0", bootloader_simulado.FLASH_FILE.read_bytes())
            version = found.group(1).decode() if found else version
        # Como tras un reset real, el programa arranca de nuevo y saluda.
        with sim_lock:
            sim = start_sim()
        threading.Thread(target=from_sim, args=(sim,), daemon=True).start()

    try:
        while broken or sim.poll() is None:
            buffer += port.read(port.in_waiting or 1)
            while b"\n" in buffer:
                line, buffer = buffer.split(b"\n", 1)
                line = line.strip()
                if line.endswith(b"@BOOT entrar"):
                    bootloader()
                elif line.startswith(b"{"):  # del ESP32 al STM32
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
