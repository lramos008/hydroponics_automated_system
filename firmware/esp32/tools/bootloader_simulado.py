"""El bootloader de fábrica del STM32F401 (AN3155), imitado en la PC.

Lo usa stm32_simulado.py cuando el ESP32 avisa que va a grabar ("@BOOT entrar").
"""
import pathlib
import tempfile
import time

ACK, NACK = b"\x79", b"\x1f"
BASE = 0x08000000
SECTORS = [16, 16, 16, 16, 64, 128, 128, 128]  # KB
# La flash grabada queda acá, para compararla con el archivo que se subió.
FLASH_FILE = pathlib.Path(tempfile.gettempdir()) / "has_stm32_flash.bin"


class Exit(Exception):
    pass


def run(read, write, fail=False):
    """read(n) devuelve n bytes o lanza Exit; termina con "@BOOT salir"."""
    flash = bytearray(b"\xff" * (sum(SECTORS) * 1024))
    written = 0

    def send(data):
        time.sleep(len(data) * 11 / 115200)  # lo que tardaría la UART real
        write(data)

    def receive(n):
        data = read(n)
        time.sleep(n * 11 / 115200)
        return data

    def checked(data):
        x = 0
        for b in data:
            x ^= b
        return x == 0

    def address():
        frame = receive(5)
        if not checked(frame):
            send(NACK)
            return None
        send(ACK)
        return int.from_bytes(frame[:4], "big") - BASE

    try:
        while True:
            code = receive(1)
            if code == b"\x7f":
                send(ACK)
                continue
            if code in (b"\n", b"@"):  # texto del ESP32, no del protocolo
                line = code
                while not line.endswith(b"\n") or len(line) == 1:
                    line += read(1)
                if b"@BOOT salir" in line:
                    return written
                continue
            if code[0] ^ receive(1)[0] != 0xFF:
                send(NACK)
                continue
            send(ACK)
            if code == b"\x02":  # Get ID: F401xD/E
                send(b"\x01\x04\x33" + ACK)
            elif code == b"\x44":  # borrado extendido
                count = int.from_bytes(receive(2), "big") + 1
                pages = receive(2 * count + 1)
                for i in range(count):
                    sector = int.from_bytes(pages[2 * i:2 * i + 2], "big")
                    start = sum(SECTORS[:sector]) * 1024
                    flash[start:start + SECTORS[sector] * 1024] = b"\xff" * (SECTORS[sector] * 1024)
                    time.sleep(0.5)
                print(f"bootloader: borrados {count} sectores", flush=True)
                send(ACK)
            elif code == b"\x31":  # escribir
                addr = address()
                n = receive(1)[0]
                data = receive(n + 2)[:-1]
                if fail and written > 8192:
                    print("bootloader: fallo simulado al grabar", flush=True)
                    send(NACK)
                    continue
                flash[addr:addr + n + 1] = data
                written = max(written, addr + n + 1)
                send(ACK)
            elif code == b"\x11":  # leer
                addr = address()
                n = receive(2)[0] + 1
                send(ACK + bytes(flash[addr:addr + n]))
    finally:
        FLASH_FILE.write_bytes(flash[:written])
        print(f"bootloader: {written} bytes grabados, copia en {FLASH_FILE}", flush=True)
