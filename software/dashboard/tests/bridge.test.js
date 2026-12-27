(function () {
  'use strict';

  // Broker mínimo en memoria entre el equipo simulado y el transporte real.
  function fakeBroker() {
    var clients = [], sent = [], retained = {};
    return {
      sent: sent, retained: retained,
      lib: {
        connect: function (url, options) {
          var handlers = {}, subs = [];
          var client = {
            options: options || {},
            on: function (ev, fn) { handlers[ev] = fn; },
            emit: function (ev) { handlers[ev].apply(null, [].slice.call(arguments, 1)); },
            subscribe: function (t) {
              [].concat(t).forEach(function (topic) {
                subs.push(topic);
                if (retained[topic] !== undefined) client.deliver(topic, retained[topic], true);
              });
            },
            deliver: function (topic, payload, retain) {
              if (subs.indexOf(topic) >= 0) handlers.message(topic, { toString: function () { return payload; } }, { retain: retain });
            },
            publish: function (topic, payload, o) {
              sent.push({ topic: topic, payload: payload, retain: o.retain });
              if (o.retain) retained[topic] = payload;
              clients.forEach(function (c) { c.deliver(topic, payload, false); });
            },
            end: function () {}
          };
          clients.push(client);
          return client;
        }
      },
      connectAll: function () { clients.forEach(function (c) { c.emit('connect'); }); },
      clients: clients
    };
  }

  function setupMqtt() {
    var broker = fakeBroker();
    var t = { ms: new Date(2026, 0, 1, 12).getTime() };
    var clock = function () { return t.ms; };
    var bridge = HAS.connectSimDevice('ws://x', { mqtt: broker.lib, periodMs: 0, clock: clock, random: function () { return 0.5; } });
    var store = HAS.createStore(clock);
    var transport = HAS.createMqttTransport('ws://x', broker.lib);
    transport.connect({
      onMessage: function (topic, payload) { store.receive(topic, payload); },
      onLink: function (up) { store.setLink(up); }
    });
    broker.connectAll();
    var run = function (n) { for (var i = 0; i < n; i++) { t.ms += 1000; bridge.device.step(1); } };
    return { broker: broker, bridge: bridge, store: store, transport: transport, run: run };
  }

  test('MQTT: el equipo simulado llega al dashboard y se anuncia como simulado', function () {
    var s = setupMqtt();
    s.run(3);
    assert(s.store.isOnline());
    assert(s.store.state.simulated);
    equal(s.store.state.loads.circ, 'on');
  });
  test('MQTT: una orden del dashboard vuelve confirmada', function () {
    var s = setupMqtt();
    s.run(3);
    s.transport.send(HAS.commands.mode('manual'));
    s.transport.send(HAS.commands.load('circ', false));
    equal([s.store.state.mode, s.store.state.loads.circ], ['manual', 'off']);
  });
  test('MQTT: retiene el estado pero no las mediciones ni los comandos', function () {
    var s = setupMqtt();
    s.run(2);
    s.transport.send(HAS.commands.mode('manual'));
    var retain = function (topic) { return s.broker.sent.filter(function (m) { return m.topic === topic; }).pop().retain; };
    equal([retain('has/actuadores'), retain('has/estado'), retain('has/sensores'), retain('has/cmd')], [true, true, false, false]);
    equal(s.broker.clients[0].options.will.payload, 'offline');
  });
  test('MQTT: un comando retenido no se ejecuta', function () {
    var s = setupMqtt();
    s.broker.clients[0].deliver('has/cmd', '{"modo":"manual"}', true);
    equal(s.bridge.device.mode, 'auto');
  });
  test('MQTT: el corte de WiFi se ve en el dashboard y se recupera', function () {
    var s = setupMqtt();
    s.run(2);
    s.bridge.setOnline(false);
    equal([s.store.state.device, s.store.state.simulated], ['offline', false]);
    s.bridge.setOnline(true);
    s.run(1);
    assert(s.store.isOnline());
  });
})();
