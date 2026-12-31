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
  test('MQTT: desde la red usa el broker de esa PC y pide clave', function () {
    equal(HAS.brokerFor({ hostname: 'localhost' }), { url: 'ws://localhost:9001', login: false });
    equal(HAS.brokerFor({ hostname: '' }).login, false);
    equal(HAS.brokerFor({ hostname: '192.168.1.37' }), { url: 'ws://192.168.1.37:9002', login: true });
  });
  test('MQTT: avisa si el broker rechaza la clave', function () {
    var handlers = {}, opts, rejected = 0;
    var client = { on: function (e, f) { handlers[e] = f; }, end: function () {} };
    var tr = HAS.createMqttTransport('ws://x', { connect: function (u, o) { opts = o; return client; } },
      { username: 'celular', password: 'mala', onAuthError: function () { rejected++; } });
    tr.connect({ onMessage: function () {}, onLink: function () {} });
    handlers.error({ code: 1 });
    handlers.error({ code: 5 });
    equal([opts.username, opts.password, rejected], ['celular', 'mala', 1]);
  });
  test('registros: últimos días y período entre fechas', function () {
    var now = new Date(2026, 2, 2, 8, 0).getTime();
    equal(HAS.lastDays(3, now), ['2026-02-28', '2026-03-01', '2026-03-02']);
    equal(HAS.dayRange('2026-03-02', '2026-03-01'), []);
    equal([HAS.lastDays(0, now).length, HAS.lastDays(500, now).length], [0, 0]);
  });
  test('registros: descarga dos días del equipo y arma los CSV', function () {
    var s = setup();
    var d = HAS.createDownload({ now: s.store.now, onChange: function () {},
      send: function (cmd) { s.sim.command(cmd); } });
    s.store.subscribe(function (st) { if (st.record) { var r = st.record; st.record = null; d.receive(r); } });
    d.start(HAS.lastDays(2, s.store.now()));
    assert(!d.state.active && !d.state.error);
    equal(d.state.files.datos.rows, 1440 + 12 * 60 + 1);
    equal(d.state.files.eventos.rows, 5);
    assert(d.state.files.datos.csv.indexOf('2025-12-31,00:00,6.10,1.20,21.0') > 0);
  });
  test('registros: reintenta un bloque perdido y se rinde', function () {
    var now = 0, sent = [];
    var d = HAS.createDownload({ now: function () { return now; }, onChange: function () {},
      send: function (cmd) { sent.push(cmd.registro.desde); } });
    d.start(['2026-01-01']);
    d.receive({ dia: '2026-01-01', tipo: 'datos', desde: 0, lineas: ['00:00;1'], fin: false });
    d.receive({ dia: '2026-01-01', tipo: 'datos', desde: 0, lineas: ['00:00;1'], fin: false });
    for (var i = 0; i < 21; i++) { now += 5000; d.tick(); }
    equal([sent.length, sent[0], sent[20]], [21, 0, 1]);
    assert(!d.state.active && d.state.error && !d.state.files);
  });
  test('registros: trae todo lo que tenga el equipo, sin acentos', function () {
    var s = setup();
    // Son miles de bloques: se contestan de a uno, como por la red, sin recursión.
    var queue = [];
    var d = HAS.createDownload({ now: s.store.now, onChange: function () {},
      send: function (cmd) { queue.push(cmd); } });
    s.store.subscribe(function (st) { if (st.record) { var r = st.record; st.record = null; d.receive(r); } });
    d.startAll();
    while (queue.length) s.sim.command(queue.shift());
    assert(!d.state.active && !d.state.error);
    equal([d.state.days, d.state.files.datos.rows], [30, 29 * 1440 + 12 * 60 + 1]);
    assert(d.state.files.eventos.csv.indexOf('Encendido automatico') > 0);
    assert(!/[^\x00-\x7f]/.test(d.state.files.datos.csv + d.state.files.eventos.csv));
  });
  test('actualización del STM32: valida el archivo, lo manda entero y avisa', function () {
    var s = setup();
    var bytes = new Uint8Array(1500);
    bytes.set([0x00, 0x80, 0x01, 0x20, 0x01, 0x02, 0x00, 0x08]);
    equal(HAS.crc32(new TextEncoder().encode('123456789')), 0xCBF43926);
    assert(HAS.firmwareProblem(new Uint8Array(1500)));
    var sent = [];
    var u = HAS.createUpdate({ now: s.store.now, onChange: function () {},
      send: function (cmd) { sent.push(cmd); s.sim.command(cmd); } });
    s.store.subscribe(function (st) { if (st.update) { var m = st.update; st.update = null; u.receive(m); } });
    u.start(bytes);
    assert(!u.state.active && !u.state.error);
    equal([u.state.phase, sent.map(function (c) { return Object.keys(c.fw)[0]; })],
      ['ok', ['inicio', 'off', 'off', 'off', 'grabar']]);
  });
  test('actualización: ofrece la versión nueva y la instala con un botón', function () {
    var u = mount();
    var card = u.$('[data-id="update-version"]');
    assert(card.textContent.indexOf('Versión 1.0 · Hay una versión ' + HAS.PACKAGE.version) === 0);
    assert(!u.$('[data-id="update"]').disabled);
    assert(!u.$('[name="firmware"]'));
  });

  test('paquete: es un firmware válido que dice su versión', function () {
    var bytes = HAS.packageBytes(HAS.PACKAGE);
    equal(HAS.firmwareProblem(bytes), null);
    assert(String.fromCharCode.apply(null, bytes.subarray(0, 64)).indexOf('HAS-VERSION=' + HAS.PACKAGE.version) > 0);
    assert(HAS.newerVersion('1.10', '1.9') && !HAS.newerVersion('1.0', '1.0'));
  });
})();
