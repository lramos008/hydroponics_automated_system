// Calibración en el equipo simulado. El equipo lleva los pasos; el dashboard
// (o el encoder, en el equipo real) solo pide avanzar.
(function (HAS) {
  'use strict';

  var STABLE_S = 8;        // tiempo hasta que la lectura se considera estable
  var TIMEOUT_S = 600;     // sin actividad, se cancela
  var IDEAL_SLOPE = 59.16; // mV por unidad de pH a 25 °C

  HAS.createSimCalibration = function (options) {
    var clock = options.clock;
    var cal = { fase: 'inactiva', sensor: null, worn: false, ultima: { ph: null, ec: null } };
    var paso = 1, temp = 25, inStep = 0, idle = 0, raw = 0, captured = [], result = null, saved = false;

    function def() { return HAS.CALIBRATION[cal.sensor]; }

    // Conductividad real de un patrón (definido a 25 °C) a la temperatura actual.
    function atTemp(patron) { return patron * (1 + 0.019 * (temp - 25)); }

    // Lectura de la sonda dentro del patrón actual, ya asentada.
    function target() {
      var patron = def().patrones[paso - 1];
      if (cal.sensor === 'ph') return (7 - patron) * IDEAL_SLOPE * (cal.worn ? 0.6 : 0.97);
      return atTemp(patron) * (cal.worn ? 0.5 : 0.94) + 0.03;
    }

    function measure() {
      paso = captured.length + 1;
      inStep = 0;
      raw = target() * 0.8 + (cal.sensor === 'ph' ? 25 : 0);
      cal.fase = 'medir';
    }

    function compute() {
      if (cal.sensor === 'ph') {
        var p = def().patrones;
        var percent = (captured[1] - captured[0]) / (p[0] - p[1]) / IDEAL_SLOPE * 100;
        return { ok: percent >= 85 && percent <= 105, valor: Math.round(percent * 10) / 10 };
      }
      // Recta EC = ganancia × lectura + offset.
      var low = atTemp(def().patrones[0]), high = atTemp(def().patrones[1]);
      var span = captured[1] - captured[0];
      // Dos lecturas casi iguales: se usó el mismo patrón o la sonda no responde.
      if (span < 0.2) return { ok: false, valor: 0, offset: 0 };
      var gain = (high - low) / span;
      var offset = low - gain * captured[0];
      return {
        ok: gain >= 0.7 && gain <= 1.3 && Math.abs(offset) <= 0.2,
        valor: Math.round(gain * 1000) / 1000,
        offset: Math.round(offset * 1000) / 1000
      };
    }

    function finish(wasSaved) { saved = wasSaved; cal.fase = 'volver'; }

    cal.active = function () { return cal.fase !== 'inactiva'; };
    cal.stable = function () { return cal.fase === 'medir' && inStep >= STABLE_S; };

    cal.message = function () {
      var m = { fase: cal.fase, ultima: cal.ultima };
      if (cal.fase === 'inactiva') return m;
      m.sensor = cal.sensor;
      if (cal.fase === 'medir') {
        m.paso = paso;
        m.crudo = Math.round(raw * 1000) / 1000;
        m.estable = cal.stable();
      }
      if (cal.fase === 'resultado') m.resultado = result;
      if (cal.fase === 'volver') m.guardado = saved;
      return m;
    };

    cal.step = function (dt) {
      if (!cal.active()) return;
      if (cal.fase === 'medir') {
        inStep += dt;
        raw += (target() - raw) * Math.min(1, 0.6 * dt);
      }
      if (cal.fase !== 'volver') {
        idle += dt;
        if (idle >= TIMEOUT_S) finish(false);
      }
    };

    // Devuelve el motivo del rechazo, o null si la orden se aceptó.
    cal.command = function (cmd) {
      var accion = cmd.cal;
      if (accion === 'iniciar') {
        if (cal.active()) return 'Ya hay una calibración en curso';
        var valid = HAS.commands.calibration('iniciar', cmd.sensor, cmd.temp);
        if (!valid) return 'Sensor o temperatura inválidos';
        cal.sensor = cmd.sensor;
        temp = valid.temp === undefined ? 25 : valid.temp;
        captured = [];
        idle = 0;
        measure();
        return null;
      }
      if (accion === 'capturar' && cal.fase === 'medir') {
        if (!cal.stable()) return 'La lectura todavía no está estable';
        captured.push(raw);
        idle = 0;
        if (captured.length < def().patrones.length) measure();
        else { result = compute(); cal.fase = 'resultado'; }
        return null;
      }
      if (accion === 'guardar' && cal.fase === 'resultado') {
        if (!result.ok) return 'Resultado fuera de rango: no se guarda';
        var d = new Date(clock());
        var p = function (n) { return String(n).padStart(2, '0'); };
        cal.ultima[cal.sensor] = p(d.getDate()) + '/' + p(d.getMonth() + 1) + ' ' + p(d.getHours()) + ':' + p(d.getMinutes());
        finish(true);
        return null;
      }
      if (accion === 'cancelar' && (cal.fase === 'medir' || cal.fase === 'resultado')) {
        finish(false);
        return null;
      }
      // La dosificación sigue bloqueada hasta confirmar que la sonda volvió.
      if (accion === 'terminar' && cal.fase === 'volver') {
        cal.fase = 'inactiva';
        return null;
      }
      return 'Orden de calibración fuera de secuencia';
    };

    return cal;
  };
})(globalThis.HAS = globalThis.HAS || {});
