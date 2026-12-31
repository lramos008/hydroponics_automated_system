"""Arma el paquete de actualización que ofrece el dashboard (js/paquete.js).

  armar_paquete.py 1.2 "Novedades" firmware.bin     con el firmware real
  armar_paquete.py 1.1 "Novedades"                  uno de prueba, para el simulador
"""
import base64
import json
import pathlib
import random
import struct
import sys

version, notes = sys.argv[1], sys.argv[2]
if len(sys.argv) > 3:
    data, test = pathlib.Path(sys.argv[3]).read_bytes(), False
else:
    # Tabla de vectores de un F401, la versión (la lee el simulador) y relleno.
    head = struct.pack("<II", 0x20018000, 0x08000201) + f"HAS-VERSION={version}\0".encode()
    data, test = head + random.Random(1).randbytes(64 * 1024 - len(head)), True

package = {"version": version, "notas": notes, "prueba": test, "data": base64.b64encode(data).decode()}
out = pathlib.Path(__file__).resolve().parents[3] / "software" / "dashboard" / "js" / "paquete.js"
out.write_text("// Generado por firmware/esp32/tools/armar_paquete.py: no editar.\n"
               "(globalThis.HAS = globalThis.HAS || {}).PACKAGE = " + json.dumps(package, ensure_ascii=False) + ";\n",
               encoding="utf-8")
print(out, len(data), "bytes")
