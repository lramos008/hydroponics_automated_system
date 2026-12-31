// Estado del dashboard. Solo cambia con mensajes del equipo (comandos confirmados).
(function (HAS) {
  'use strict';

  var STALE_MS = 10000;
  var PENDING_MS = 5000;
  var MAX_HISTORY = 900;
  var MAX_EVENTS = 50;

  HAS.createStore = function (now) {
    now = now || Date.now;
    var state = {
      link: false,          // conexión con el broker o el simulador
      device: null,         // 'online' | 'offline' | null
      simulated: false,     // el equipo avisa que sus datos son de prueba
      lastData: null,       // ms del último mensaje de sensores
      sensors: {}, readings: {}, mode: null, loads: {}, doses: null, settings: null, cal: null,
      profile: null, encoder: false, cause: null,
      record: null,         // último bloque de registros recibido
      update: null,         // último aviso de la actualización del equipo
      version: null,        // versión instalada en el equipo
      history: [],          // { t, ph, ec }
      events: [],           // más nuevo primero
      faultMsg: {},         // id de carga -> última alarma
      pending: {}           // clave -> { expected, until }
    };
    var listeners = [];

    function emit() { listeners.forEach(function (fn) { fn(state); }); }

    function settle() {
      Object.keys(state.pending).forEach(function (key) {
        var p = state.pending[key];
        if (p.done(state)) delete state.pending[key];
      });
    }

    function addEvent(ev, alarm) {
      state.events.unshift({ hora: ev.hora, msg: ev.msg, carga: ev.carga, alarm: alarm });
      state.events.length = Math.min(state.events.length, MAX_EVENTS);
    }

    var apply = {
      estado: function (d) {
        state.simulated = d === 'simulado';
        state.device = d === 'offline' ? 'offline' : 'online';
      },
      sensores: function (d) {
        Object.assign(state.sensors, d);
        state.lastData = now();
        if (d.ph !== undefined || d.ec !== undefined) {
          state.history.push({ t: state.lastData, ph: d.ph, ec: d.ec });
          if (state.history.length > MAX_HISTORY) state.history.shift();
        }
      },
      lecturas: function (d) { Object.assign(state.readings, d); },
      actuadores: function (d) { state.mode = d.modo; state.cause = d.causa || null; Object.assign(state.loads, d.cargas); },
      perfil: function (d) { state.profile = d; },
      equipo: function (d) { state.encoder = d.encoder; state.version = d.version || null; },
      registro: function (d) { state.record = d; },
      actualizacion: function (d) { state.update = d; },
      dosis: function (d) { state.doses = d; },
      ajustes: function (d) { state.settings = d; },
      calibracion: function (d) { state.cal = d; },
      alarmas: function (d) { if (d.carga) state.faultMsg[d.carga] = d; addEvent(d, true); },
      eventos: function (d) { addEvent(d, false); }
    };

    HAS.isCalibrating = function (s) { return !!s.cal && s.cal.fase !== 'inactiva'; };

    return {
      state: state,
      subscribe: function (fn) { listeners.push(fn); },
      receive: function (topic, payload) {
        var msg = HAS.parseMessage(topic, payload);
        if (!msg) return false;
        apply[msg.type](msg.data);
        // Los ajustes se confirman con el eco por has/ajustes.
        if (msg.type === 'ajustes') delete state.pending.ajustes;
        if (msg.type === 'calibracion') delete state.pending.calibracion;
        if (msg.type === 'perfil') delete state.pending.perfil;
        settle();
        emit();
        return true;
      },
      setLink: function (up) {
        state.link = up;
        if (!up) { state.device = null; state.pending = {}; }
        emit();
      },
      // done(state) indica cuándo el equipo confirmó el pedido.
      expect: function (key, done) {
        state.pending[key] = { done: done || function () { return false; }, until: now() + PENDING_MS };
        emit();
      },
      // Vence pedidos sin respuesta y refresca la antigüedad de los datos.
      tick: function () {
        Object.keys(state.pending).forEach(function (key) {
          if (now() < state.pending[key].until) return;
          delete state.pending[key];
          addEvent({ hora: HAS.formatTime(now()), msg: 'El equipo no confirmó el pedido (' + key + ')' }, true);
        });
        emit();
      },
      isOnline: function () {
        return state.link && state.device === 'online' &&
          state.lastData !== null && now() - state.lastData < STALE_MS;
      },
      now: now
    };
  };

  HAS.formatTime = function (ms) {
    var d = new Date(ms);
    var p = function (n) { return String(n).padStart(2, '0'); };
    return p(d.getHours()) + ':' + p(d.getMinutes()) + ':' + p(d.getSeconds());
  };
})(globalThis.HAS = globalThis.HAS || {});
