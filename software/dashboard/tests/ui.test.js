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
    var saved = {};
    HAS.mountDashboard(root, store, transport, {
      getItem: function (k) { return saved[k] || null; },
      setItem: function (k, v) { saved[k] = v; }
    });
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
  test('pantalla: enviar un perfil válido actualiza la banda; uno inválido muestra error', function () {
    var u = mount();
    u.run(1);
    var ph = u.$('input[name="ph_max"]');
    var form = u.$('form');
    ph.value = '20'; ph.dispatchEvent(new Event('input', { bubbles: true }));
    form.requestSubmit();
    assert(u.$('form .hint').textContent.indexOf('Revisá') === 0);
    ph.value = '6.2';
    form.requestSubmit();
    equal(u.transport.device.profile.ph_max, 6.2);
    assert(u.root.textContent.indexOf('5,5 – 6,2') >= 0);
  });
  test('pantalla: elegir albahaca la manda al equipo', function () {
    var u = mount();
    u.run(1);
    var select = u.$('select[name="preset"]');
    select.value = 'albahaca'; select.dispatchEvent(new Event('change'));
    u.$('select[name="luz_modo"]').value = 'mixto';
    u.$('form').requestSubmit();
    equal(u.transport.device.profile.nombre, 'albahaca');
    equal(u.transport.device.profile.luz_modo, 'mixto');
    assert(u.$('[data-id="profile-current"]').textContent.indexOf('albahaca') >= 0);
  });
  test('pantalla: con el encoder en uso avisa y no deja enviar', function () {
    var u = mount();
    u.run(1);
    assert(u.$('[data-id="encoder"]').hidden);
    u.transport.device.setEncoder(true);
    assert(!u.$('[data-id="encoder"]').hidden);
    assert(u.$('form button[type="submit"]').disabled);
  });
  test('pantalla: modo Seguro con botón de rearme', function () {
    var u = mount();
    u.run(3);
    u.transport.device.setLevel(false);
    u.run(2);
    assert(u.$('[data-id="faults"]').textContent.indexOf('Modo Seguro') === 0);
    equal(u.pill('circ'), 'APAGADO');
    assert(u.$('[data-mode="manual"]').disabled);
    u.$('[data-id="rearm"]').click();
    assert(u.$('[data-id="rearm"]') !== null);
    u.transport.device.setLevel(true);
    u.t.ms += 6000;
    u.store.tick();
    u.run(1);
    u.$('[data-id="rearm"]').click();
    equal(u.$('[data-id="rearm"]'), null);
    u.run(2);
    equal(u.pill('circ'), 'ENCENDIDO');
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
