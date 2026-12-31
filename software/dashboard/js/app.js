// Arranque. En la PC usa el simulador por defecto;
// dashboard.html?fuente=mqtt&broker=ws://localhost:9001 usa un broker real.
// Abierto desde otro equipo de la red usa siempre el broker y pide la clave.
(function (HAS) {
  'use strict';
  var params = new URLSearchParams(location.search);
  var broker = HAS.brokerFor(location);
  var useMqtt = params.get('fuente') === 'mqtt' || (broker.login && params.get('fuente') !== 'sim');
  var app = document.getElementById('app');
  var KEY = 'has.clave';

  // La clave queda guardada en el celular hasta que el broker la rechace.
  function askPassword(message) {
    app.innerHTML = '<form class="has login"><h1>HAS · Hidroponía</h1><p></p>' +
      '<label>Clave del dashboard <input type="password" required autocomplete="current-password"></label>' +
      '<button type="submit" class="primary">Entrar</button></form>';
    app.querySelector('p').textContent = message;
    app.querySelector('form').onsubmit = function (e) {
      e.preventDefault();
      localStorage.setItem(KEY, app.querySelector('input').value);
      location.reload();
    };
  }

  function start() {
    var password = useMqtt && broker.login ? localStorage.getItem(KEY) : null;
    if (useMqtt && broker.login && !password) { askPassword(''); return; }
    var store = HAS.createStore();
    var transport = useMqtt
      ? HAS.createMqttTransport(params.get('broker') || broker.url, null, password && {
        username: 'celular',
        password: password,
        onAuthError: function () {
          localStorage.removeItem(KEY);
          askPassword('Clave incorrecta.');
        }
      })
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
