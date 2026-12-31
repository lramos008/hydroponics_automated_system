// Equipo simulado: imita al STM32 + ESP32 detrás del protocolo MQTT.
// No toca el DOM ni usa reloj propio: avanza con step(segundos).
// Las reglas son las propuestas en ARQUITECTURA_DASHBOARD.md, sección 5.
(function (HAS) {
  'use strict';

  var START_S = 1;     // tiempo en ARRANCANDO
  var DOSE_S = 4;      // duración de una dosis (también limita el modo Manual)
  var SETTLE_S = 30;   // espera entre dosis automáticas, para que se mezcle
  var NOMINAL = { circ: 0.62, aire: 0.11, luz: 0.45, nut_a: 0.42, nut_b: 0.42, ph_down: 0.42, fan: 1800 };

  HAS.createSimDevice = function (options) {
    options = options || {};
    var publish = options.publish || function () {};
    var random = options.random || Math.random;
    var clock = options.clock || Date.now;

    var sim = {
      mode: 'auto',
      loads: {},
      settings: { ph_max: 6.5, ec_min: 1.4, luz_on: '07:00', luz_off: '23:00' },
      doses: { hoy: { nut_a: 0, nut_b: 0, ph_down: 0 }, max: { nut_a: 8, nut_b: 8, ph_down: 6 } },
      sensors: { ph: 6.1, ec: 1.6, t_agua: 21.4, t_amb: 24.8, hum: 58, luz: 14, nivel: 1, flujo: 4.2 },
      faults: {},      // fallas inyectadas: id -> true
      encoder: false,
      safe: null       // causa del modo Seguro
    };
    sim.profile = Object.assign({}, HAS.PROFILES[0], { ec_max: 1.8 }, sim.settings);
    var NATURAL = 0.2; // luz natural simulada (klx)
    var cal = sim.calibration = HAS.createSimCalibration({ clock: clock });
    var elapsed = {};  // segundos en el estado actual
    var lastDose = -SETTLE_S;
    var time = 0;
    var dirty = false;
    HAS.LOADS.forEach(function (l) { sim.loads[l.id] = 'off'; elapsed[l.id] = 0; });

    function send(type, data) {
      publish(HAS.TOPICS[type], typeof data === 'string' ? data : JSON.stringify(data));
    }
    function hora() { return HAS.formatTime(clock()).slice(0, 5); }
    function log(msg, carga) { send('eventos', { hora: hora(), msg: msg, carga: carga }); }
    function isActive(id) { return sim.loads[id] === 'on' || sim.loads[id] === 'arrancando'; }
    function setLoad(id, st) {
      if (sim.loads[id] === st) return;
      sim.loads[id] = st;
      elapsed[id] = 0;
      dirty = true;
    }

    // Único camino para encender: acá mandan las protecciones.
    function start(id) {
      if (sim.loads[id] === 'falla') return 'La carga está en falla';
      if (isActive(id)) return null;
      if (sim.safe && (id === 'circ' || HAS.loadById(id).dosificadora)) return 'El equipo está en modo Seguro';
      var reason = HAS.blockReason(id, sim.loads, sim.sensors.nivel, sim.doses, cal.active());
      if (reason) return reason;
      setLoad(id, 'arrancando');
      return null;
    }
    function stop(id) { if (sim.loads[id] !== 'falla') setLoad(id, 'off'); }

    function fail(id) {
      setLoad(id, 'falla');
      var msg = id === 'fan' ? 'Sin señal del tacómetro' : 'Se ordenó arrancar y no consume';
      send('alarmas', { hora: hora(), carga: id, msg: msg });
    }

    function runSupervisors(dt) {
      HAS.LOADS.forEach(function (l) {
        var id = l.id;
        elapsed[id] += dt;
        if (sim.loads[id] === 'on' && sim.faults[id]) fail(id);
        else if (sim.loads[id] === 'arrancando' && elapsed[id] >= START_S) {
          if (sim.faults[id]) { fail(id); return; }
          setLoad(id, 'on');
          if (l.dosificadora) {
            sim.doses.hoy[id] += 1;
            send('dosis', sim.doses);
            log('Dosis aplicada', id);
          }
        } else if (sim.loads[id] === 'on' && l.dosificadora && elapsed[id] >= DOSE_S) {
          stop(id);
        }
        if (l.dosificadora && isActive(id) && (sim.loads.circ !== 'on' || !sim.sensors.nivel || cal.active())) {
          stop(id);
          log('Dosificación detenida por protección', id);
        }
      });
    }

    function inSchedule() {
      var now = HAS.formatTime(clock()).slice(0, 5);
      var on = sim.settings.luz_on, off = sim.settings.luz_off;
      return on <= off ? now >= on && now < off : now >= on || now < off;
    }

    function want(id, on) {
      if (sim.loads[id] === 'falla' || isActive(id) === on) return;
      if (on) start(id); else stop(id);
      log(on ? 'Encendido automático' : 'Apagado automático', id);
    }

    function wantLight() {
      var p = sim.profile, dark = NATURAL < p.luz_umbral;
      if (p.luz_modo === 'sensor') return dark;
      return inSchedule() && (p.luz_modo !== 'mixto' || dark);
    }

    // Falla grave: el agua no puede circular. Sale solo con el rearme.
    function checkSafe() {
      var cause = !sim.sensors.nivel ? 'nivel' : sim.loads.circ === 'falla' ? 'circulacion' : null;
      if (cause && !sim.safe) {
        sim.safe = cause;
        dirty = true;
        send('alarmas', { hora: hora(), msg: cause === 'nivel' ? 'El tanque se quedó sin solución' : 'La bomba de circulación dejó de funcionar' });
      }
      if (sim.safe) HAS.LOADS.forEach(function (l) {
        if (l.id === 'circ' || l.dosificadora) stop(l.id);
      });
    }

    function runAutomatic() {
      var p = sim.profile;
      if (!sim.safe) want('circ', true);
      want('aire', true);
      want('luz', wantLight());
      if (sim.sensors.t_amb > p.fan_t_on || sim.sensors.hum > p.fan_h_on) want('fan', true);
      else if (sim.sensors.t_amb < p.fan_t_off && sim.sensors.hum < p.fan_h_off) want('fan', false);
      if (sim.safe) return;

      var dosing = HAS.LOADS.some(function (l) { return l.dosificadora && isActive(l.id); });
      if (dosing || time - lastDose < SETTLE_S) return;
      var targets = [];
      if (sim.sensors.ec < sim.settings.ec_min) targets = ['nut_a', 'nut_b'];
      else if (sim.sensors.ph > sim.settings.ph_max) targets = ['ph_down'];
      // A y B van juntos: si uno no puede, no se dosifica ninguno.
      var ready = targets.length && targets.every(function (id) {
        return sim.loads[id] === 'off' && !HAS.blockReason(id, sim.loads, sim.sensors.nivel, sim.doses, cal.active());
      });
      if (!ready) return;
      targets.forEach(start);
      lastDose = time;
    }

    function updateSensors(dt) {
      var s = sim.sensors;
      var noise = function (a) { return (random() - 0.5) * a; };
      var toward = function (v, target, rate) { return v + (target - v) * Math.min(1, rate * dt); };
      var round = function (v) { return Math.round(v * 100) / 100; };
      // Deriva acelerada para que en la demo se vea actuar al equipo.
      s.ph += 0.004 * dt + noise(0.02);
      s.ec += -0.002 * dt + noise(0.01);
      if (sim.loads.ph_down === 'on') s.ph -= 0.08 * dt;
      if (sim.loads.nut_a === 'on') s.ec += 0.02 * dt;
      if (sim.loads.nut_b === 'on') s.ec += 0.02 * dt;
      s.ph = round(Math.max(4, Math.min(8, s.ph)));
      s.ec = round(Math.max(0.4, Math.min(3, s.ec)));
      s.t_amb = round(toward(s.t_amb, sim.loads.fan === 'on' ? 23.5 : 28.5, 0.008) + noise(0.1));
      s.t_agua = round(toward(s.t_agua, s.t_amb - 3, 0.005) + noise(0.05));
      s.hum = round(toward(s.hum, 58, 0.05) + noise(0.6));
      s.luz = round(sim.loads.luz === 'on' ? 14 + noise(0.4) : 0.2);
      s.flujo = round(sim.loads.circ === 'on' ? 4.2 + noise(0.2) : 0);
    }

    function readings() {
      var out = {};
      HAS.LOADS.forEach(function (l) {
        var v = sim.loads[l.id] === 'on' ? NOMINAL[l.id] * (1 + (random() - 0.5) * 0.04) : 0;
        out[l.id] = Math.round(v * 100) / 100;
      });
      return out;
    }

    // La sonda que se está calibrando no mide el tanque: no se publica.
    function sendSensors() {
      var out = Object.assign({}, sim.sensors);
      if (cal.active()) delete out[cal.sensor];
      send('sensores', out);
    }
    function sendDevice() { send('equipo', { encoder: sim.encoder, hora: true, version: sim.version || '1.0' }); }
    function sendCalibration() { send('calibracion', cal.message()); }

    function publishLoads() {
      dirty = false;
      var modo = sim.safe ? 'seguro' : cal.active() ? 'calibracion' : sim.mode;
      send('actuadores', sim.safe ? { modo: modo, causa: sim.safe, cargas: sim.loads } : { modo: modo, cargas: sim.loads });
    }

    // Publica todo, como al conectarse (los temas retained).
    sim.announce = function () {
      send('estado', 'online');
      send('perfil', sim.profile);
      sendDevice();
      send('ajustes', sim.settings);
      send('dosis', sim.doses);
      sendCalibration();
      publishLoads();
      sendSensors();
      send('lecturas', readings());
    };

    // El límite de dosis es diario: el contador vuelve a cero al cambiar la fecha.
    var day = new Date(clock()).toDateString();
    function newDay() {
      var today = new Date(clock()).toDateString();
      if (today === day) return;
      day = today;
      Object.keys(sim.doses.hoy).forEach(function (id) { sim.doses.hoy[id] = 0; });
      send('dosis', sim.doses);
      log('Contador de dosis reiniciado');
    }

    sim.step = function (dt) {
      time += dt;
      newDay();
      updateSensors(dt);
      var wasMeasuring = cal.active() && cal.fase !== 'volver';
      cal.step(dt);
      checkSafe();
      if (sim.mode === 'auto') runAutomatic();
      runSupervisors(dt);
      checkSafe();
      if (dirty) publishLoads();
      if (cal.fase === 'medir' || (wasMeasuring && cal.fase === 'volver')) sendCalibration();
      sendSensors();
      send('lecturas', readings());
    };

    // Registros inventados de los últimos 30 días, uno por minuto.
    var LOG_EVENTS = [[360, '06:00;evento;luz;Encendido automático'], [555, '09:15;evento;nut_a;Dosis aplicada'],
      [1320, '22:00;evento;luz;Apagado automático']];
    function sendRecord(q) {
      var days = HAS.lastDays(30, clock());
      if (q && q.tipo === 'rango') {
        send('registro', { tipo: 'rango', primero: days[0], ultimo: days[days.length - 1] });
        return;
      }
      if (!q || (q.tipo !== 'datos' && q.tipo !== 'eventos') || !(q.desde >= 0)) return;
      var now = new Date(clock());
      var minutes = days.indexOf(q.dia) < 0 ? 0
        : q.dia === days[days.length - 1] ? now.getHours() * 60 + now.getMinutes() + 1 : 1440;
      var all = [];
      if (q.tipo === 'eventos') {
        all = LOG_EVENTS.filter(function (e) { return e[0] < minutes; }).map(function (e) { return e[1]; });
      }
      var total = q.tipo === 'eventos' ? all.length : minutes;
      var p = function (n) { return String(n).padStart(2, '0'); };
      var lines = [], used = 0;
      for (var n = q.desde; n < total; n++) {
        var text = q.tipo === 'eventos' ? all[n]
          : p(Math.floor(n / 60)) + ':' + p(n % 60) + ';' + (6.1 + 0.25 * Math.sin(n / 230)).toFixed(2) +
            ';' + (1.2 + 0.12 * Math.sin(n / 330)).toFixed(2) + ';21.0;24.5;58;14.2;4.2;1;auto';
        used += text.length + 3;
        if (used > 850) break;
        lines.push(text);
      }
      send('registro', { dia: q.dia, tipo: q.tipo, desde: q.desde, lineas: lines, fin: q.desde + lines.length >= total });
    }

    // Actualización del STM32: en el equipo real la recibe y la graba el ESP32.
    var fw = { size: 0, received: 0, data: '' };
    function updateFirmware(c) {
      if (c.inicio) {
        fw = { size: c.inicio.size, received: 0, data: '' };
        send('actualizacion', { fase: 'subiendo', off: 0, p: 0 });
      } else if (typeof c.data === 'string' && c.off === fw.received) {
        fw.data += atob(c.data);
        fw.received = fw.data.length;
        if (fw.received < fw.size) {
          send('actualizacion', { fase: 'subiendo', off: fw.received, p: Math.floor(fw.received * 100 / fw.size) });
        } else send('actualizacion', { fase: 'listo' });
      } else if (c.grabar) {
        var why = sim.safe ? 'El equipo está en modo Seguro' : cal.active() ? 'Hay una calibración en curso' : null;
        if (why) {
          send('actualizacion', { fase: 'error', msg: why });
          return;
        }
        HAS.LOADS.forEach(function (l) { stop(l.id); });
        publishLoads();
        ['borrando', 'grabando', 'verificando', 'ok'].forEach(function (phase) {
          send('actualizacion', { fase: phase, p: phase === 'borrando' ? 0 : 100 });
        });
        // Arranca de nuevo, en Automático y con la versión del firmware grabado.
        var found = /HAS-VERSION=([0-9.]+)\0/.exec(fw.data);
        if (found) sim.version = found[1];
        sim.mode = 'auto';
        publishLoads();
        sendDevice();
      }
    }

    // Recibe lo que llega por has/cmd. El equipo decide si lo permite.
    sim.command = function (cmd) {
      if (!cmd || typeof cmd !== 'object') return;
      if (cmd.registro) { sendRecord(cmd.registro); return; }
      if (cmd.fw) { updateFirmware(cmd.fw); return; }
      if (cmd.cal !== undefined) {
        var rejected = cal.command(cmd);
        if (rejected) log('Rechazado: ' + rejected);
        else if (cmd.cal === 'iniciar') log('Calibración de ' + HAS.CALIBRATION[cmd.sensor].name + ' iniciada');
        else if (cmd.cal === 'guardar') log('Calibración guardada');
        else if (cmd.cal === 'cancelar') log('Calibración cancelada');
        else if (cmd.cal === 'terminar') log('Calibración terminada');
        runSupervisors(0); // corta una dosis en curso sin esperar
        if (dirty) publishLoads();
        publishLoads();
        sendCalibration();
      } else if (cmd.modo !== undefined && HAS.MODES.indexOf(cmd.modo) >= 0) {
        if (sim.safe) log('Rechazado: el equipo está en modo Seguro');
        else {
          sim.mode = cmd.modo;
          log('Modo ' + (cmd.modo === 'auto' ? 'automático' : 'manual'));
        }
        publishLoads();
      } else if (HAS.loadById(cmd.carga)) {
        if (sim.mode !== 'manual') log('Rechazado: el equipo está en automático', cmd.carga);
        else {
          var reason = cmd.on ? start(cmd.carga) : (stop(cmd.carga), null);
          if (reason) log('Rechazado: ' + reason, cmd.carga);
        }
        publishLoads();
      } else if (HAS.loadById(cmd.reset)) {
        if (sim.loads[cmd.reset] === 'falla') {
          setLoad(cmd.reset, 'off');
          log('Falla rearmada', cmd.reset);
        }
        publishLoads();
      } else if (cmd.rearme === true) {
        if (!sim.safe) log('Rechazado: no está en modo Seguro');
        else if (!sim.sensors.nivel || sim.faults.circ) log('Rechazado: la causa sigue presente');
        else {
          setLoad('circ', 'off');
          sim.safe = null;
          sim.mode = 'auto';
          log('Modo Seguro rearmado');
        }
        publishLoads();
      } else if (cmd.perfil) {
        var profile = HAS.checkProfile(cmd.perfil);
        if (sim.encoder) log('Rechazado: se está usando el encoder');
        else if (!profile) log('Rechazado: valores fuera de rango');
        else {
          sim.profile = profile;
          sim.settings = { ph_max: profile.ph_max, ec_min: profile.ec_min, luz_on: profile.luz_on, luz_off: profile.luz_off };
          log('Perfil actualizado');
        }
        send('perfil', sim.profile);
        send('ajustes', sim.settings);
      } else if (cmd.ajustes) {
        var valid = HAS.commands.settings(cmd.ajustes);
        if (sim.encoder) log('Rechazado: se está usando el encoder');
        else if (valid) {
          sim.settings = valid.ajustes;
          Object.assign(sim.profile, valid.ajustes);
          log('Ajustes actualizados');
        } else log('Rechazado: ajustes fuera de rango');
        send('perfil', sim.profile);
        send('ajustes', sim.settings);
      }
    };

    // Controles de demostración (no existen en el equipo real).
    sim.injectFault = function (id) {
      if (!HAS.loadById(id)) return;
      sim.faults[id] = true;
      // Si está apagada se intenta arrancar, para que la falla se vea.
      if (sim.loads[id] === 'off') setLoad(id, 'arrancando');
    };
    sim.setEncoder = function (on) { sim.encoder = !!on; sendDevice(); };
    sim.clearFaults = function () { sim.faults = {}; };
    sim.setLevel = function (ok) { sim.sensors.nivel = ok ? 1 : 0; };
    sim.bumpPh = function () { sim.sensors.ph = 7.0; lastDose = time - SETTLE_S; };

    return sim;
  };
})(globalThis.HAS = globalThis.HAS || {});
