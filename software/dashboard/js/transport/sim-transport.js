// Transporte: la única puerta entre la pantalla y el equipo.
// Interfaz: connect({ onMessage, onLink }), send(cmd), close().
(function (HAS) {
  'use strict';

  HAS.createSimTransport = function (options) {
    options = options || {};
    var handlers = null;
    var timer = null;
    var online = true;
    var device = HAS.createSimDevice({
      random: options.random,
      clock: options.clock,
      publish: function (topic, payload) {
        if (handlers && online) handlers.onMessage(topic, payload);
      }
    });
    var delay = options.delayMs === undefined ? 250 : options.delayMs;

    return {
      kind: 'sim',
      device: device,
      connect: function (h) {
        handlers = h;
        handlers.onLink(true);
        device.announce();
        var period = options.periodMs === undefined ? 1000 : options.periodMs;
        if (period > 0) timer = setInterval(function () { device.step(period / 1000); }, period);
      },
      send: function (cmd) {
        if (!online) return;
        var copy = JSON.parse(JSON.stringify(cmd));
        if (delay > 0) setTimeout(function () { device.command(copy); }, delay);
        else device.command(copy);
      },
      // Simula la pérdida del WiFi del equipo (Last Will).
      setOnline: function (up) {
        if (up === online) return;
        if (!up) { handlers.onMessage(HAS.TOPICS.estado, 'offline'); online = false; }
        else { online = true; device.announce(); }
      },
      isDeviceOnline: function () { return online; },
      close: function () { clearInterval(timer); handlers = null; }
    };
  };
})(globalThis.HAS = globalThis.HAS || {});
