// Descarga de los registros de la SD: se piden por día y de a bloques, y si un
// bloque no llega se vuelve a pedir. No toca el DOM.
(function (HAS) {
  'use strict';

  var TIMEOUT_MS = 4000;
  var TRIES = 20;          // unos 80 s: aguanta un corte de WiFi sin perder lo bajado
  var ALL_MAX_DAYS = 3660;
  HAS.RECORD_MAX_DAYS = 92;

  var TYPES = {
    datos: 'fecha,hora,ph,ec,t_agua,t_amb,hum,luz,flujo,nivel,modo',
    eventos: 'fecha,hora,tipo,carga,mensaje'
  };

  function iso(date) {
    var p = function (n) { return String(n).padStart(2, '0'); };
    return date.getFullYear() + '-' + p(date.getMonth() + 1) + '-' + p(date.getDate());
  }
  function parse(day) {
    var m = /^(\d{4})-(\d\d)-(\d\d)$/.exec(day || '');
    return m ? new Date(+m[1], m[2] - 1, +m[3], 12) : null; // al mediodía: sin saltos por horario
  }

  // Días entre dos fechas, incluidas, de la más vieja a la más nueva.
  HAS.dayRange = function (from, to, max) {
    max = max || HAS.RECORD_MAX_DAYS;
    var a = parse(from), b = parse(to), out = [];
    if (!a || !b || a > b) return out;
    for (var d = a; d <= b && out.length <= max; d.setDate(d.getDate() + 1)) out.push(iso(d));
    return out;
  };

  // Los últimos n días, contando hoy.
  HAS.lastDays = function (n, nowMs) {
    if (!(n >= 1 && n <= HAS.RECORD_MAX_DAYS && Math.floor(n) === n)) return [];
    var from = new Date(nowMs), to = new Date(nowMs);
    from.setHours(12, 0, 0, 0);
    from.setDate(from.getDate() - (n - 1));
    return HAS.dayRange(iso(from), iso(to));
  };

  // Sin acentos: según con qué se abra la planilla se ven mal.
  function plain(text) { return text.normalize('NFD').replace(/[\u0300-\u036f]/g, ''); }

  // El equipo separa con ";". El CSV va separado por comas y con punto decimal;
  // un texto que lleve comas va entre comillas.
  function row(day, line) {
    return day + ',' + plain(line).split(';').map(function (field) {
      return /[,"]/.test(field) ? '"' + field.replace(/"/g, '""') + '"' : field;
    }).join(',');
  }

  // options: { send(cmd), now(), onChange(estado) }
  HAS.createDownload = function (options) {
    var state = { active: false, day: 0, days: 0, lines: 0, error: null, files: null };
    var jobs = [], rows = {}, from = 0, tries = 0, until = 0;

    function changed() { options.onChange(state); }
    function finish(error) {
      state.active = false;
      state.error = error || null;
      if (!error) {
        state.files = {};
        Object.keys(TYPES).forEach(function (t) {
          state.files[t] = { csv: [TYPES[t]].concat(rows[t]).join('\r\n') + '\r\n', rows: rows[t].length };
        });
      }
      changed();
    }
    function ask() {
      until = options.now() + TIMEOUT_MS;
      var job = jobs[0];
      options.send({ registro: job.type === 'rango' ? { tipo: 'rango' } : { dia: job.day, tipo: job.type, desde: from } });
    }
    function reset(days) {
      rows = { datos: [], eventos: [] };
      Object.assign(state, { active: true, day: 1, days: days, lines: 0, error: null, files: null });
      from = 0;
      tries = 1;
    }
    function plan(days) {
      jobs = [];
      days.forEach(function (day) {
        jobs.push({ day: day, type: 'datos' }, { day: day, type: 'eventos' });
      });
    }

    return {
      state: state,
      start: function (days) {
        if (!days.length || days.length > HAS.RECORD_MAX_DAYS) {
          state.files = null;
          finish('Elegir un período de 1 a ' + HAS.RECORD_MAX_DAYS + ' días');
          return;
        }
        reset(days.length);
        plan(days);
        changed();
        ask();
      },
      // Todo lo que haya: primero se le pregunta al equipo desde cuándo tiene.
      startAll: function () {
        reset(0);
        jobs = [{ type: 'rango' }];
        changed();
        ask();
      },
      // Un bloque recibido. Los repetidos o de otro pedido se ignoran.
      receive: function (d) {
        var job = jobs[0];
        if (state.active && job.type === 'rango') {
          if (d.tipo !== 'rango') return;
          var days = HAS.dayRange(d.primero, d.ultimo, ALL_MAX_DAYS);
          if (!days.length) { finish('El equipo no tiene registros'); return; }
          state.days = days.length;
          plan(days);
          tries = 1;
          changed();
          ask();
          return;
        }
        if (!state.active || d.dia !== job.day || d.tipo !== job.type || d.desde !== from) return;
        d.lineas.forEach(function (line) { rows[job.type].push(row(job.day, line)); });
        from += d.lineas.length;
        state.lines += d.lineas.length;
        tries = 1;
        if (d.fin || !d.lineas.length) {
          jobs.shift();
          from = 0;
          if (!jobs.length) { finish(); return; }
          state.day = state.days - Math.ceil(jobs.length / 2) + 1;
        }
        changed();
        ask();
      },
      // Llamar cada tanto: reintenta el bloque que no llegó.
      tick: function () {
        if (!state.active || options.now() < until) return;
        if (tries >= TRIES) { finish('El equipo no respondió. Probar de nuevo.'); return; }
        tries += 1;
        ask();
      },
      cancel: function () {
        if (!state.active) return;
        jobs = [];
        finish('Descarga cancelada');
      }
    };
  };
})(globalThis.HAS = globalThis.HAS || {});
