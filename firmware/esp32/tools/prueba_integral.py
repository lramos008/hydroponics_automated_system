"""Prueba de punta a punta contra el ESP32 con el STM32 simulado, a través del broker.

Sirve igual con stm32_simulado.py o con el ESP32 conectado por WiFi (--usuario/--clave).
Manda comandos por has/cmd y comprueba lo que el equipo publica.
"""
import argparse
import json
import os
import queue
import subprocess
import sys
import threading
import time

MOSQUITTO = os.path.join(os.environ.get("ProgramFiles", r"C:\Program Files"), "mosquitto")

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--usuario")
parser.add_argument("--clave")
parser.add_argument("--puerto-broker", type=int, default=1883, help="1884 con el broker de WiFi")
args = parser.parse_args()
AUTH = ["-h", "localhost", "-p", str(args.puerto_broker)]
if args.usuario:
    AUTH += ["-u", args.usuario, "-P", args.clave]

messages = queue.Queue()
state = {}
failures = 0

sub = subprocess.Popen([os.path.join(MOSQUITTO, "mosquitto_sub.exe"), *AUTH, "-t", "has/#", "-v"],
                       stdout=subprocess.PIPE)


def reader():
    for raw in sub.stdout:
        topic, _, payload = raw.decode("utf-8", "replace").strip().partition(" ")
        messages.put((topic[4:], payload))


threading.Thread(target=reader, daemon=True).start()


def parse(topic, payload):
    return payload if topic == "estado" else json.loads(payload)


def wait(condition, timeout=8):
    """Procesa mensajes hasta que condition(tema, dato) se cumpla."""
    end = time.time() + timeout
    while time.time() < end:
        try:
            topic, payload = messages.get(timeout=0.2)
        except queue.Empty:
            continue
        if topic == "cmd":
            continue
        data = parse(topic, payload)
        state[topic] = data
        if condition(topic, data):
            return True
    return False


def send(command):
    text = command if isinstance(command, str) else json.dumps(command)
    subprocess.run([os.path.join(MOSQUITTO, "mosquitto_pub.exe"), *AUTH, "-t", "has/cmd", "-s",
                   ], input=text.encode("utf-8"), check=True)


def check(name, condition, timeout=8):
    global failures
    ok = wait(condition, timeout)
    failures += not ok
    print(("OK    " if ok else "FALLA ") + name, flush=True)


def on(topic, predicate):
    return lambda t, d: t == topic and predicate(d)


def load(name, value):
    return on("actuadores", lambda d: d["cargas"][name] == value)


def mode(value):
    return on("actuadores", lambda d: d["modo"] == value)


def said(text):
    return on("eventos", lambda d: text in d["msg"])


# --- estado inicial -------------------------------------------------------
for topic in ("estado", "perfil", "actuadores", "dosis", "calibracion", "equipo"):
    ok = topic in state or wait(lambda t, d, topic=topic: t == topic)
    failures += not ok
    print(("OK    " if ok else "FALLA ") + f"llega has/{topic}")
check("llegan mediciones", on("sensores", lambda d: "ph" in d and "nivel" in d))
check("llegan lecturas de las cargas", on("lecturas", lambda d: "circ" in d))

# --- modo manual ----------------------------------------------------------
send({"carga": "fan", "on": True})
check("en Automático rechaza accionar una carga", said("automático"))
send({"modo": "manual"})
check("pasa a Manual", mode("manual"))
send({"carga": "fan", "on": True})
check("enciende el ventilador", load("fan", "on"))
send({"carga": "fan", "on": False})
check("apaga el ventilador", load("fan", "off"))
send({"modo": "auto"})
check("vuelve a Automático", mode("auto"))

# --- fallas y modo Seguro -------------------------------------------------
send({"sim": {"falla": "circ"}})
check("falla de circulación: modo Seguro",
      on("actuadores", lambda d: d["modo"] == "seguro" and d.get("causa") == "circulacion"))
send({"rearme": True})
check("no rearma con la causa presente", said("la causa sigue presente"))
send({"sim": {"limpiar": True}})
send({"rearme": True})
check("rearma y vuelve a circular",
      on("actuadores", lambda d: d["modo"] == "auto" and d["cargas"]["circ"] == "on"))
send({"sim": {"nivel": 0}})
check("tanque vacío: modo Seguro", on("actuadores", lambda d: d.get("causa") == "nivel"))
send({"sim": {"nivel": 1}})
send({"rearme": True})
check("rearma al reponer la solución", load("circ", "on"))
send({"sim": {"falla": "fan"}})
check("falla menor: solo esa carga, sin Seguro",
      on("actuadores", lambda d: d["cargas"]["fan"] == "falla" and d["modo"] == "auto"))
send({"sim": {"limpiar": True}})
send({"reset": "fan"})
check("rearma la carga en falla", on("actuadores", lambda d: d["cargas"]["fan"] != "falla"))

# --- dosificación ---------------------------------------------------------
before = state.get("dosis", {}).get("hoy", {}).get("ph_down", 0)
send({"sim": {"ph_alto": True}})
check("pH alto: dosifica corrector", on("dosis", lambda d: d["hoy"]["ph_down"] > before), 45)

# --- perfil y encoder -----------------------------------------------------
lettuce = dict(state["perfil"])
basil = dict(lettuce, nombre="albahaca", ec_max=1.6, fan_t_on=30, fan_t_off=27, fan_h_on=70,
             fan_h_off=60, agua_min=20, agua_max=25)
send({"sim": {"encoder": True}})
check("avisa que se usa el encoder", on("equipo", lambda d: d["encoder"]))
send({"perfil": basil})
check("con el encoder en uso rechaza el perfil", said("encoder"))
send({"sim": {"encoder": False}})
send({"perfil": basil})
check("cambia el perfil", on("perfil", lambda d: d["nombre"] == "albahaca"))
send({"perfil": dict(basil, ph_max=12)})
check("rechaza un perfil fuera de rango", said("fuera de rango"))
send({"ajustes": {"ph_max": 6.3, "ec_min": 1.1, "luz_on": "07:00", "luz_off": "23:00"}})
check("acepta ajustes sueltos", on("ajustes", lambda d: d["ph_max"] == 6.3))

# --- modos de luz ---------------------------------------------------------
send({"perfil": dict(lettuce, luz_modo="sensor")})
check("modo Sensor, oscuro: lámpara encendida", load("luz", "on"))
send({"sim": {"luz_natural": 20}})
check("modo Sensor, con luz natural: apagada", load("luz", "off"))
send({"sim": {"luz_natural": 0.2}})
send({"perfil": lettuce})
check("vuelve al perfil lechuga", on("perfil", lambda d: d == lettuce))


# --- calibración ----------------------------------------------------------
def calibrate(sensor, **extra):
    send(dict(cal="iniciar", sensor=sensor, **extra))
    check(f"calibración de {sensor}: modo Calibración", mode("calibracion"))
    for step in (1, 2):
        check(f"calibración de {sensor}: paso {step} estable",
              on("calibracion", lambda d: d.get("paso") == step and d.get("estable")), 20)
        send({"cal": "capturar"})
    check(f"calibración de {sensor}: resultado correcto",
          on("calibracion", lambda d: d["fase"] == "resultado" and d["resultado"]["ok"]))
    send({"cal": "guardar"})
    check(f"calibración de {sensor}: guardada", on("calibracion", lambda d: d.get("guardado")))
    send({"cal": "terminar"})
    check(f"calibración de {sensor}: vuelve a Automático", mode("auto"))


calibrate("ph")
calibrate("ec", temp=22)

# --- entradas inválidas ---------------------------------------------------
send("esto no es json")
send({"modo": "turbo"})
check("sigue publicando después de comandos inválidos", on("sensores", lambda d: True))

sub.kill()
print(f"\n{failures} fallas")
sys.exit(1 if failures else 0)
