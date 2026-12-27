// Transporte real por MQTT sobre WebSockets. Necesita mqtt.js (lib/mqtt.min.js).
(function (HAS) {
  'use strict';

  HAS.createMqttTransport = function (url, mqttLib) {
    var client = null;
    return {
      kind: 'mqtt',
      connect: function (handlers) {
        var lib = mqttLib || globalThis.mqtt;
        if (!lib) throw new Error('Falta mqtt.js en software/dashboard/lib/mqtt.min.js');
        client = lib.connect(url);
        client.on('connect', function () {
          handlers.onLink(true);
          var topics = Object.keys(HAS.TOPICS).filter(function (k) { return k !== 'cmd'; })
            .map(function (k) { return HAS.TOPICS[k]; });
          client.subscribe(topics);
        });
        client.on('close', function () { handlers.onLink(false); });
        client.on('message', function (topic, payload) { handlers.onMessage(topic, payload.toString()); });
      },
      send: function (cmd) {
        // Sin retained: un comando viejo no debe repetirse al reconectar.
        if (client) client.publish(HAS.TOPICS.cmd, JSON.stringify(cmd), { retain: false });
      },
      close: function () { if (client) client.end(); }
    };
  };
})(globalThis.HAS = globalThis.HAS || {});
