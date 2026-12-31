// Equipo simulado conectado a un broker MQTT: hace de STM32 + ESP32.
// El dashboard no lo distingue del real, salvo por el aviso "simulado".
(function (HAS) {
  'use strict';

  var RETAINED = ['estado', 'actuadores', 'dosis', 'ajustes', 'calibracion', 'perfil', 'equipo']
    .map(function (k) { return HAS.TOPICS[k]; });

  HAS.connectSimDevice = function (url, options) {
    options = options || {};
    var lib = options.mqtt || globalThis.mqtt;
    var connected = false;
    var online = true;
    var timer = null;
    var client = lib.connect(url, {
      // Last Will: si el equipo se cae, el broker avisa por él.
      will: { topic: HAS.TOPICS.estado, payload: 'offline', retain: true, qos: 1 }
    });

    function publish(topic, payload) {
      if (topic === HAS.TOPICS.estado && payload === 'online') payload = 'simulado';
      if (connected && online) client.publish(topic, payload, { retain: RETAINED.indexOf(topic) >= 0 });
      if (options.onPublish) options.onPublish(topic, payload);
    }
    var device = HAS.createSimDevice({ publish: publish, random: options.random, clock: options.clock });

    client.on('connect', function () {
      connected = true;
      client.subscribe(HAS.TOPICS.cmd);
      device.announce();
      if (options.onLink) options.onLink(true);
    });
    client.on('close', function () {
      connected = false;
      if (options.onLink) options.onLink(false);
    });
    client.on('message', function (topic, payload, packet) {
      // Un comando retenido es viejo: no se ejecuta.
      if (topic !== HAS.TOPICS.cmd || !online || (packet && packet.retain)) return;
      var cmd;
      try { cmd = JSON.parse(payload.toString()); } catch (e) { return; }
      if (options.onCommand) options.onCommand(cmd);
      device.command(cmd);
    });

    var period = options.periodMs === undefined ? 1000 : options.periodMs;
    if (period > 0) timer = setInterval(function () { if (connected) device.step(period / 1000); }, period);

    return {
      device: device,
      setOnline: function (up) {
        if (up === online) return;
        if (!up) { publish(HAS.TOPICS.estado, 'offline'); online = false; }
        else { online = true; device.announce(); }
      },
      isDeviceOnline: function () { return online; },
      close: function () { publish(HAS.TOPICS.estado, 'offline'); clearInterval(timer); client.end(); }
    };
  };
})(globalThis.HAS = globalThis.HAS || {});
