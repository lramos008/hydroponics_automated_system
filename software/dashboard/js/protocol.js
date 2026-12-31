// Lectura y validación de mensajes. Lo que llega por la red no es confiable:
// cualquier cosa fuera de formato se descarta (devuelve null).
(function (HAS) {
  'use strict';

  function isObject(v) { return v !== null && typeof v === 'object' && !Array.isArray(v); }
  function isNum(v) { return typeof v === 'number' && isFinite(v); }
  var HHMM = /^([01]\d|2[0-3]):[0-5]\d$/;

  function pickNumbers(data, keys) {
    var out = {};
    keys.forEach(function (k) { if (isNum(data[k])) out[k] = data[k]; });
    return Object.keys(out).length ? out : null;
  }

  function loadIds() { return HAS.LOADS.map(function (l) { return l.id; }); }

  function settings(d) {
    var lim = HAS.SETTINGS_LIMITS;
    var within = function (v, r) { return isNum(v) && v >= r[0] && v <= r[1]; };
    if (!isObject(d) || !within(d.ph_max, lim.ph_max) || !within(d.ec_min, lim.ec_min)) return null;
    if (!HHMM.test(d.luz_on) || !HHMM.test(d.luz_off)) return null;
    return { ph_max: d.ph_max, ec_min: d.ec_min, luz_on: d.luz_on, luz_off: d.luz_off };
  }

  var parsers = {};
  parsers.sensores = function (d) {
    return pickNumbers(d, HAS.SENSORS.map(function (s) { return s.key; }));
  };
  parsers.lecturas = function (d) { return pickNumbers(d, loadIds()); };
  parsers.actuadores = function (d) {
    if (HAS.DEVICE_MODES.indexOf(d.modo) < 0 || !isObject(d.cargas)) return null;
    var cargas = {};
    loadIds().forEach(function (id) {
      if (HAS.LOAD_STATES.indexOf(d.cargas[id]) >= 0) cargas[id] = d.cargas[id];
    });
    var out = { modo: d.modo, cargas: cargas };
    if (d.causa === 'nivel' || d.causa === 'circulacion') out.causa = d.causa;
    return out;
  };
  parsers.dosis = function (d) {
    if (!isObject(d.hoy) || !isObject(d.max)) return null;
    var ids = HAS.LOADS.filter(function (l) { return l.dosificadora; }).map(function (l) { return l.id; });
    var ok = ids.every(function (id) { return isNum(d.hoy[id]) && isNum(d.max[id]); });
    return ok ? { hoy: d.hoy, max: d.max } : null;
  };
  parsers.ajustes = settings;
  parsers.perfil = function (d) { return HAS.checkProfile(d); };
  parsers.equipo = function (d) {
    if (typeof d.encoder !== 'boolean' || typeof d.hora !== 'boolean') return null;
    var out = { encoder: d.encoder, hora: d.hora };
    if (/^\d{1,3}(\.\d{1,3}){0,2}$/.test(d.version)) out.version = d.version;
    return out;
  };
  parsers.calibracion = function (d) {
    if (HAS.CAL_PHASES.indexOf(d.fase) < 0) return null;
    var ultima = {};
    Object.keys(HAS.CALIBRATION).forEach(function (k) {
      ultima[k] = isObject(d.ultima) && typeof d.ultima[k] === 'string' ? d.ultima[k].slice(0, 20) : null;
    });
    var out = { fase: d.fase, ultima: ultima };
    if (d.fase === 'inactiva') return out;
    var def = HAS.CALIBRATION[d.sensor];
    if (!def) return null;
    out.sensor = d.sensor;
    if (d.fase === 'medir') {
      if (!(d.paso >= 1 && d.paso <= def.patrones.length) || !isNum(d.crudo)) return null;
      out.paso = d.paso;
      out.crudo = d.crudo;
      out.estable = d.estable === true;
    }
    if (d.fase === 'resultado') {
      if (!isObject(d.resultado) || !isNum(d.resultado.valor)) return null;
      out.resultado = { ok: d.resultado.ok === true, valor: d.resultado.valor };
      if (d.sensor === 'ec') {
        if (!isNum(d.resultado.offset)) return null;
        out.resultado.offset = d.resultado.offset;
      }
    }
    if (d.fase === 'volver') out.guardado = d.guardado === true;
    return out;
  };
  function event(d) {
    if (typeof d.msg !== 'string' || typeof d.hora !== 'string') return null;
    var out = { hora: d.hora.slice(0, 8), msg: d.msg.slice(0, 200) };
    if (loadIds().indexOf(d.carga) >= 0) out.carga = d.carga;
    return out;
  }
  parsers.alarmas = event;
  parsers.eventos = event;

  parsers.registro = function (d) {
    var line = function (l) { return typeof l === 'string' && l.length <= 200 && !/[\r\n]/.test(l); };
    if (d.tipo === 'rango') {
      if (typeof d.primero !== 'string' || typeof d.ultimo !== 'string') return null;
      return { tipo: 'rango', primero: d.primero, ultimo: d.ultimo };
    }
    if (typeof d.dia !== 'string' || (d.tipo !== 'datos' && d.tipo !== 'eventos')) return null;
    if (!isNum(d.desde) || !Array.isArray(d.lineas) || !d.lineas.every(line)) return null;
    return { dia: d.dia, tipo: d.tipo, desde: d.desde, lineas: d.lineas, fin: d.fin === true };
  };

  var UPDATE_PHASES = ['subiendo', 'listo', 'preparando', 'borrando', 'grabando', 'verificando', 'ok', 'error'];
  parsers.actualizacion = function (d) {
    if (UPDATE_PHASES.indexOf(d.fase) < 0) return null;
    var out = { fase: d.fase };
    if (isNum(d.p)) out.p = d.p;
    if (isNum(d.off)) out.off = d.off;
    if (typeof d.msg === 'string') out.msg = d.msg.slice(0, 200);
    return out;
  };

  // Devuelve { type, data } o null.
  HAS.parseMessage = function (topic, payload) {
    var type = Object.keys(HAS.TOPICS).find(function (k) { return HAS.TOPICS[k] === topic; });
    if (!type) return null;
    var text = String(payload);
    if (type === 'estado') {
      return ['online', 'offline', 'simulado'].indexOf(text) >= 0 ? { type: type, data: text } : null;
    }
    if (!parsers[type]) return null;
    var json;
    try { json = JSON.parse(text); } catch (e) { return null; }
    if (!isObject(json)) return null;
    var data = parsers[type](json);
    return data ? { type: type, data: data } : null;
  };

  HAS.commands = {
    mode: function (modo) { return { modo: modo }; },
    load: function (id, on) { return { carga: id, on: !!on }; },
    reset: function (id) { return { reset: id }; },
    rearm: function () { return { rearme: true }; },
    profile: function (p) {
      var data = HAS.checkProfile(p);
      return data ? { perfil: data } : null;
    },
    // accion: iniciar | capturar | guardar | cancelar | terminar
    calibration: function (accion, sensor, temp) {
      if (accion !== 'iniciar') return { cal: accion };
      var def = HAS.CALIBRATION[sensor];
      if (!def) return null;
      if (!def.temp) return { cal: accion, sensor: sensor };
      if (!isNum(temp) || temp < def.temp[0] || temp > def.temp[1]) return null;
      return { cal: accion, sensor: sensor, temp: temp };
    },
    settings: function (s) {
      var data = settings(s);
      return data ? { ajustes: data } : null;
    }
  };
})(globalThis.HAS = globalThis.HAS || {});
