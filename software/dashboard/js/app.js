// Arranque. Por defecto usa el simulador.
// dashboard.html?fuente=mqtt&broker=ws://localhost:9001 usa un broker real.
(function (HAS) {
  'use strict';
  var params = new URLSearchParams(location.search);
  var useMqtt = params.get('fuente') === 'mqtt';
  var app = document.getElementById('app');

  function start() {
    var store = HAS.createStore();
    var transport = useMqtt
      ? HAS.createMqttTransport(params.get('broker') || 'ws://localhost:9001')
      : HAS.createSimTransport();
    try {
      HAS.mountDashboard(app, store, transport);
    } catch (e) {
      app.textContent = e.message;
      return;
    }
    setInterval(store.tick, 1000);
    if (!useMqtt) HAS.mountSimPanel(transport);
  }

  if (!useMqtt) { start(); return; }
  // mqtt.js se guarda local: la demo tiene que andar sin internet.
  var script = document.createElement('script');
  script.src = 'lib/mqtt.min.js';
  script.onload = script.onerror = start;
  document.body.appendChild(script);
})(globalThis.HAS);
