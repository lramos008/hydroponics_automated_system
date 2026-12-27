(function () {
  'use strict';

  // Monta la pantalla real sobre el transporte simulado, sin temporizadores.
  function mount() {
    var t = { ms: new Date(2026, 0, 1, 12).getTime() };
    var clock = function () { return t.ms; };
    var store = HAS.createStore(clock);
    var transport = HAS.createSimTransport({ periodMs: 0, delayMs: 0, clock: clock, random: function () { return 0.5; } });
    var root = document.createElement('div');
    document.getElementById('sandbox').replaceChildren(root);
    HAS.mountDashboard(root, store, transport);
    var run = function (n) { for (var i = 0; i < n; i++) { t.ms += 1000; transport.device.step(1); } };
    var $ = function (sel) { return root.querySelector(sel); };
    var button = function (id) { return $('[data-load="' + id + '"] button'); };
    var pill = function (id) { return $('[data-load="' + id + '"] .pill').textContent; };
    return { t: t, store: store, transport: transport, root: root, run: run, $: $, button: button, pill: pill };
  }

  test('pantalla: muestra mediciones, 7 actuadores y aviso de simulación', function () {
    var u = mount();
    equal(u.root.querySelectorAll('[data-load]').length, 7);
    equal(u.$('[data-sensor="ph"] .value').textContent, '6,1');
    assert(!u.$('.sim-badge').hidden);
    assert(u.$('[data-id="conn"]').textContent.indexOf('En línea') === 0);
  });
  test('pantalla: pasar a Manual y apagar la circulación ida y vuelta', function () {
    var u = mount();
    u.run(3);
    assert(u.button('circ').disabled);
    u.$('[data-mode="manual"]').click();
    equal(u.button('circ').textContent, 'Apagar');
    u.button('circ').click();
    equal(u.pill('circ'), 'APAGADO');
    equal(u.button('circ').textContent, 'Encender');
  });
  test('pantalla: no cambia de estado hasta que el equipo confirma', function () {
    var u = mount();
    u.run(3);
    u.$('[data-mode="manual"]').click();
    var sent = [];
    u.transport.send = function (cmd) { sent.push(cmd); };
    u.button('circ').click();
    equal(sent, [{ carga: 'circ', on: false }]);
    equal(u.pill('circ'), 'ENCENDIDO');
    equal(u.button('circ').textContent, 'Esperando…');
    u.t.ms += 6000;
    u.store.tick();
    equal(u.button('circ').textContent, 'Apagar');
  });
  test('pantalla: falla con banner y rearme', function () {
    var u = mount();
    u.transport.device.injectFault('nut_b');
    u.run(2);
    assert(u.$('[data-id="faults"]').textContent.indexOf('Falla en Nutriente B') === 0);
    u.transport.device.clearFaults();
    u.button('nut_b').click();
    equal(u.$('[data-id="faults"]').textContent, '');
  });
  test('pantalla: sin WiFi deshabilita los controles y se recupera', function () {
    var u = mount();
    u.transport.setOnline(false);
    assert(u.$('[data-id="conn"]').textContent.indexOf('Equipo desconectado') === 0);
    assert(u.$('[data-mode="manual"]').disabled);
    u.transport.setOnline(true);
    assert(!u.$('[data-mode="manual"]').disabled);
  });
  test('pantalla: enviar ajustes válidos actualiza la banda; inválidos muestran error', function () {
    var u = mount();
    u.run(1);
    var ph = u.$('input[name="ph_max"]');
    var form = u.$('form');
    ph.value = '20'; ph.dispatchEvent(new Event('input'));
    form.requestSubmit();
    assert(u.$('form .hint').textContent.indexOf('Revisá') === 0);
    ph.value = '6.2';
    form.requestSubmit();
    equal(u.transport.device.settings.ph_max, 6.2);
    assert(u.root.textContent.indexOf('5,2 – 6,2') >= 0);
  });
  test('pantalla: un texto recibido no se interpreta como HTML', function () {
    var u = mount();
    u.store.receive(HAS.TOPICS.eventos, JSON.stringify({ hora: '12:00', msg: '<img src=x id=xss>' }));
    equal(u.root.querySelector('#xss'), null);
    assert(u.$('[data-id="events"]').textContent.indexOf('<img') >= 0);
  });

  test('transporte MQTT: se suscribe, entrega mensajes y publica comandos sin retained', function () {
    var handlers = {}, published = [], subscribed = [], got = [], link = [];
    var client = {
      on: function (ev, fn) { handlers[ev] = fn; },
      subscribe: function (t) { subscribed = t; },
      publish: function (t, p, o) { published.push([t, p, o.retain]); },
      end: function () {}
    };
    var tr = HAS.createMqttTransport('ws://x', { connect: function () { return client; } });
    tr.connect({ onMessage: function (t, p) { got.push([t, p]); }, onLink: function (u) { link.push(u); } });
    handlers.connect();
    handlers.message('has/estado', { toString: function () { return 'online'; } });
    handlers.close();
    tr.send(HAS.commands.load('fan', true));
    assert(subscribed.indexOf('has/sensores') >= 0 && subscribed.indexOf('has/cmd') < 0);
    equal(got, [['has/estado', 'online']]);
    equal(link, [true, false]);
    equal(published, [['has/cmd', '{"carga":"fan","on":true}', false]]);
  });
})();
