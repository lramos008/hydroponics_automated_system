// Transporte real por MQTT sobre WebSockets. Necesita mqtt.js (lib/mqtt.min.js).
(function (HAS) {
  'use strict';

  // Desde otro equipo de la red (el celular) el broker es el mismo que sirve la
  // página, por el puerto 9002 y con clave. En la PC sigue siendo el local.
  HAS.brokerFor = function (location) {
    var local = ['', 'localhost', '127.0.0.1', '[::1]'].indexOf(location.hostname) >= 0;
    return local ? { url: 'ws://localhost:9001', login: false }
      : { url: 'ws://' + location.hostname + ':9002', login: true };
  };

  // options: { username, password, onAuthError } si el broker pide clave.
  HAS.createMqttTransport = function (url, mqttLib, options) {
    options = options || {};
    var client = null;
    return {
      kind: 'mqtt',
      connect: function (handlers) {
        var lib = mqttLib || globalThis.mqtt;
        if (!lib) throw new Error('Falta mqtt.js en software/dashboard/lib/mqtt.min.js');
        client = options.password
          ? lib.connect(url, { username: options.username, password: options.password })
          : lib.connect(url);
        client.on('error', function (e) {
          // CONNACK 4 y 5 (o 134 y 135 en MQTT 5): usuario o clave rechazados.
          if (options.onAuthError && [4, 5, 134, 135].indexOf(e && e.code) >= 0) {
            client.end();
            options.onAuthError();
          }
        });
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
