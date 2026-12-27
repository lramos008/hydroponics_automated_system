(function () {
  'use strict';
  var T = HAS.TOPICS;

  test('store: en línea solo con broker, equipo y datos recientes', function () {
    var s = setup();
    assert(s.store.isOnline());
    s.t.ms += 11000;
    assert(!s.store.isOnline(), 'datos viejos');
    s.run(1);
    assert(s.store.isOnline());
    s.store.receive(T.estado, 'offline');
    assert(!s.store.isOnline(), 'Last Will');
    s.store.receive(T.estado, 'online');
    s.store.setLink(false);
    assert(!s.store.isOnline(), 'sin broker');
  });
  test('store: pedido sin respuesta vence y queda registrado', function () {
    var s = setup();
    s.store.expect('carga fan', function (st) { return st.loads.fan === 'on'; });
    s.t.ms += 6000;
    s.store.tick();
    equal(s.store.state.pending, {});
    assert(s.store.state.events[0].msg.indexOf('no confirmó') > 0);
  });
  test('store: el historial no crece sin límite', function () {
    var s = setup();
    for (var i = 0; i < 1000; i++) s.store.receive(T.sensores, '{"ph":6}');
    equal(s.store.state.history.length, 900);
  });

  test('vista: el botón solo se habilita en manual, en línea y sin bloqueo', function () {
    var s = setup();
    var fan = HAS.loadById('fan'), nut = HAS.loadById('nut_a');
    assert(HAS.loadView(fan, s.store.state, true).disabled, 'automático');
    s.sim.command(HAS.commands.mode('manual'));
    assert(!HAS.loadView(fan, s.store.state, true).disabled, 'manual');
    assert(HAS.loadView(fan, s.store.state, false).disabled, 'sin conexión');
    var v = HAS.loadView(nut, s.store.state, true);
    assert(v.disabled);
    equal(v.hint, 'Requiere circulación funcionando');
  });
  test('vista: una carga en falla ofrece rearmar y muestra el aviso', function () {
    var s = setup();
    s.sim.injectFault('nut_b');
    s.run(2);
    var v = HAS.loadView(HAS.loadById('nut_b'), s.store.state, true);
    equal([v.action, v.disabled, v.command], ['Rearmar', false, { reset: 'nut_b' }]);
    equal(HAS.faultView(s.store.state)[0].title, 'Falla en Nutriente B');
  });
  test('vista: estados de sensores', function () {
    var ph = HAS.SENSORS[0];
    equal(HAS.sensorView(ph, 7).note, 'Alto');
    equal(HAS.sensorView(ph, 6).value, '6,0');
    equal(HAS.sensorView(ph, undefined).note, 'Sin datos');
    equal(HAS.sensorView(HAS.SENSORS[3], 0).level, 'bad');
  });
  test('gráfico: la geometría escala dentro del área', function () {
    var g = HAS.chartGeometry([{ t: 0, v: 5 }, { t: 10, v: 7 }], [5.5, 6.5]);
    assert(g.xy[0][0] < g.xy[1][0]);
    assert(g.xy[0][1] > g.xy[1][1], 'mayor valor, más arriba');
    assert(g.lo < 5 && g.hi > 7);
    var one = HAS.chartGeometry([{ t: 3, v: 6 }], null);
    assert(isFinite(one.xy[0][0]) && isFinite(one.xy[0][1]));
  });
})();

test('vista: la banda objetivo conserva su ancho con cualquier ajuste válido', function () {
  var ph = HAS.SENSORS[0], ec = HAS.SENSORS[1];
  var r = function (s, settings) { return HAS.targetRange(s, settings).map(function (v) { return +v.toFixed(2); }); };
  equal(r(ph, { ph_max: 6.5, ec_min: 1.4 }), [5.5, 6.5]);
  equal(r(ec, { ph_max: 6.5, ec_min: 1.4 }), [1.4, 1.8]);
  equal(r(ph, { ph_max: 5, ec_min: 2 }), [4, 5]);
  equal(r(ec, { ph_max: 5, ec_min: 2 }), [2, 2.4]);
});
