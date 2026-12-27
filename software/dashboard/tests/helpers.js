// Equipo simulado determinista (sin azar ni reloj real) conectado a un store.
(function (g) {
  'use strict';
  g.setup = function (options) {
    options = options || {};
    var t = { ms: new Date(2026, 0, 1, options.hour === undefined ? 12 : options.hour, 0, 0).getTime() };
    var store = HAS.createStore(function () { return t.ms; });
    var messages = [];
    var sim = HAS.createSimDevice({
      random: function () { return 0.5; },
      clock: function () { return t.ms; },
      publish: function (topic, payload) {
        messages.push({ topic: topic, payload: payload });
        store.receive(topic, payload);
      }
    });
    store.setLink(true);
    sim.announce();
    var run = function (seconds) {
      for (var i = 0; i < seconds; i++) { t.ms += 1000; sim.step(1); }
    };
    return { t: t, store: store, sim: sim, messages: messages, run: run };
  };
})(globalThis);
