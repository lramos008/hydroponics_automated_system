"""Genera un .bin para probar la actualización: tiene la tabla de vectores de un
STM32F401 y el resto es relleno. No sirve para grabar en una placa real."""
import pathlib
import random
import struct
import sys

size = int(sys.argv[1]) * 1024 if len(sys.argv) > 1 else 64 * 1024
out = pathlib.Path(__file__).resolve().parents[1] / "local" / "prueba_stm32.bin"
out.parent.mkdir(exist_ok=True)
head = struct.pack("<II", 0x20018000, 0x08000201)  # pila y arranque
out.write_bytes(head + random.Random(1).randbytes(size - len(head)))
print(out)
