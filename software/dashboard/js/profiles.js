// Perfiles de plantas (docs/system_description/03_plant_presets.md). La lista
// vive en la PC; el equipo solo guarda el que está en uso.
(function (HAS) {
  'use strict';

  // [clave, etiqueta, mínimo, máximo, paso] para números; las mismas
  // validaciones que hace el equipo.
  HAS.PROFILE_NUMBERS = [
    ['horas_luz', 'Horas de luz por día', 0, 24, 1],
    ['luz_umbral', 'Umbral de luz (klx)', 0, 100, 0.1],
    ['ph_min', 'pH mínimo', 4, 8, 0.1],
    ['ph_max', 'pH máximo', 4, 8, 0.1],
    ['ec_min', 'EC mínima (mS/cm)', 0.5, 3, 0.1],
    ['ec_max', 'EC máxima (mS/cm)', 0.5, 3, 0.1],
    ['fan_t_on', 'Ventilador enciende (°C)', 10, 45, 0.5],
    ['fan_t_off', 'Ventilador apaga (°C)', 10, 45, 0.5],
    ['fan_h_on', 'Ventilador enciende (% humedad)', 20, 100, 1],
    ['fan_h_off', 'Ventilador apaga (% humedad)', 20, 100, 1],
    ['agua_min', 'Agua mínima (°C)', 5, 35, 0.5],
    ['agua_max', 'Agua máxima (°C)', 5, 35, 0.5]
  ];
  HAS.PROFILE_TIMES = [
    ['inicio_dia', 'Inicio del día'],
    ['luz_on', 'Luz habilitada desde'],
    ['luz_off', 'Luz habilitada hasta']
  ];
  HAS.LIGHT_MODES = [['sensor', 'Sensor'], ['calendario', 'Calendario'], ['mixto', 'Mixto']];

  var base = {
    inicio_dia: '06:00', luz_modo: 'calendario', luz_on: '06:00', luz_off: '22:00',
    horas_luz: 16, luz_umbral: 5, ph_min: 5.5, ph_max: 6.5
  };
  HAS.PROFILES = [
    Object.assign({ nombre: 'lechuga', ec_min: 1.0, ec_max: 1.4, fan_t_on: 27, fan_t_off: 25, fan_h_on: 75, fan_h_off: 65, agua_min: 18, agua_max: 22 }, base),
    Object.assign({ nombre: 'albahaca', ec_min: 1.0, ec_max: 1.6, fan_t_on: 30, fan_t_off: 27, fan_h_on: 70, fan_h_off: 60, agua_min: 20, agua_max: 25 }, base)
  ];

  var HHMM = /^([01]\d|2[0-3]):[0-5]\d$/;

  // Devuelve una copia limpia del perfil, o null si algo no vale.
  HAS.checkProfile = function (p) {
    if (!p || typeof p.nombre !== 'string') return null;
    var name = p.nombre.trim();
    // El equipo guarda hasta 23 bytes.
    if (!name || new TextEncoder().encode(name).length > 23) return null;
    var out = { nombre: name };
    if (!HAS.LIGHT_MODES.some(function (m) { return m[0] === p.luz_modo; })) return null;
    out.luz_modo = p.luz_modo;
    if (!HAS.PROFILE_TIMES.every(function (f) { out[f[0]] = p[f[0]]; return HHMM.test(p[f[0]]); })) return null;
    var numbers = HAS.PROFILE_NUMBERS.every(function (f) {
      var v = p[f[0]];
      out[f[0]] = v;
      return typeof v === 'number' && v >= f[2] && v <= f[3];
    });
    if (!numbers) return null;
    var ordered = out.ph_min < out.ph_max && out.ec_min < out.ec_max && out.fan_t_off < out.fan_t_on &&
      out.fan_h_off < out.fan_h_on && out.agua_min < out.agua_max;
    return ordered ? out : null;
  };

  // Precargados más los propios guardados en este navegador.
  HAS.createProfileList = function (storage) {
    var KEY = 'has-perfiles';
    var own = [];
    try {
      own = (JSON.parse(storage.getItem(KEY)) || []).map(HAS.checkProfile).filter(Boolean);
    } catch (e) { own = []; }

    function all() {
      var list = HAS.PROFILES.map(function (p) { return own.find(function (o) { return o.nombre === p.nombre; }) || p; });
      return list.concat(own.filter(function (o) { return !HAS.PROFILES.some(function (p) { return p.nombre === o.nombre; }); }));
    }
    return {
      all: all,
      find: function (name) { return all().find(function (p) { return p.nombre === name; }); },
      save: function (profile) {
        own = own.filter(function (o) { return o.nombre !== profile.nombre; }).concat([profile]);
        try { storage.setItem(KEY, JSON.stringify(own)); } catch (e) { /* sin almacenamiento: dura hasta cerrar */ }
      }
    };
  };
})(globalThis.HAS = globalThis.HAS || {});
