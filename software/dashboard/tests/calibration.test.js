(function () {
  'use strict';
  var C = function (a, s, t) { return HAS.commands.calibration(a, s, t); };

  function capture(s) { s.run(10); s.sim.command(C('capturar')); }

  test('calibración: el recorrido de pH captura dos buffers, guarda y termina', function () {
    var s = setup();
    s.run(3);
    s.sim.command(C('iniciar', 'ph'));
    equal([s.store.state.cal.fase, s.store.state.cal.paso], ['medir', 1]);
    capture(s);
    equal(s.store.state.cal.paso, 2);
    capture(s);
    equal([s.store.state.cal.fase, s.store.state.cal.resultado.ok], ['resultado', true]);
    s.sim.command(C('guardar'));
    equal([s.store.state.cal.fase, s.store.state.cal.guardado], ['volver', true]);
    s.sim.command(C('terminar'));
    equal(s.store.state.cal.fase, 'inactiva');
    assert(s.store.state.cal.ultima.ph, 'queda la fecha');
  });
  test('calibración: EC usa dos patrones y obtiene ganancia y offset', function () {
    var s = setup();
    s.sim.command(C('iniciar', 'ec', 20));
    capture(s);
    equal([s.store.state.cal.fase, s.store.state.cal.paso], ['medir', 2]);
    capture(s);
    var r = s.store.state.cal.resultado;
    equal([s.store.state.cal.fase, r.ok], ['resultado', true]);
    // La sonda simulada lee real × 0,94 + 0,03.
    assert(Math.abs(r.valor - 1 / 0.94) < 0.01, 'ganancia ' + r.valor);
    assert(Math.abs(r.offset + 0.03 / 0.94) < 0.01, 'offset ' + r.offset);
  });
  test('calibración: EC con sonda gastada se rechaza', function () {
    var s = setup();
    s.sim.calibration.worn = true;
    s.sim.command(C('iniciar', 'ec', 25));
    capture(s);
    capture(s);
    equal(s.store.state.cal.resultado.ok, false);
    s.sim.command(C('guardar'));
    equal(s.store.state.cal.ultima.ec, null);
  });
  test('calibración: un resultado de EC sin offset se descarta', function () {
    var msg = { fase: 'resultado', sensor: 'ec', resultado: { ok: true, valor: 1 } };
    equal(HAS.parseMessage(HAS.TOPICS.calibracion, JSON.stringify(msg)), null);
  });
  test('calibración: no captura hasta que la lectura está estable', function () {
    var s = setup();
    s.sim.command(C('iniciar', 'ph'));
    s.run(2);
    s.sim.command(C('capturar'));
    equal(s.sim.calibration.message().paso, 1);
    assert(!s.store.state.cal.estable);
  });
  test('calibración: con sonda gastada el resultado no se puede guardar', function () {
    var s = setup();
    s.sim.calibration.worn = true;
    s.sim.command(C('iniciar', 'ph'));
    capture(s);
    capture(s);
    equal(s.store.state.cal.resultado.ok, false);
    s.sim.command(C('guardar'));
    equal(s.store.state.cal.fase, 'resultado');
    equal(s.store.state.cal.ultima.ph, null);
  });
  test('calibración: bloquea y corta la dosificación hasta que la sonda vuelve', function () {
    var s = setup();
    s.sim.command(HAS.commands.mode('manual'));
    s.sim.command(HAS.commands.load('circ', true));
    s.run(2);
    s.sim.command(HAS.commands.load('nut_a', true));
    s.run(1);
    s.sim.command(C('iniciar', 'ph'));
    equal(s.sim.loads.nut_a, 'off', 'corta la dosis en curso');
    s.sim.command(HAS.commands.load('nut_a', true));
    equal(s.sim.loads.nut_a, 'off');
    s.sim.command(C('cancelar'));
    s.sim.command(HAS.commands.load('nut_a', true));
    equal(s.sim.loads.nut_a, 'off', 'cancelada pero la sonda sigue afuera');
    s.sim.command(C('terminar'));
    s.sim.command(HAS.commands.load('nut_a', true));
    equal(s.sim.loads.nut_a, 'arrancando');
    equal(s.sim.loads.circ, 'on', 'la circulación no se toca');
  });
  test('calibración: no publica la sonda que se está calibrando', function () {
    var s = setup();
    var points = s.store.state.history.length;
    s.sim.command(C('iniciar', 'ph'));
    s.run(2);
    var last = s.messages.filter(function (m) { return m.topic === HAS.TOPICS.sensores; }).pop();
    var data = JSON.parse(last.payload);
    assert(data.ph === undefined && data.ec !== undefined);
    assert(s.store.state.history.slice(points).every(function (p) { return p.ph === undefined; }));
  });
  test('calibración: sin actividad se cancela sola', function () {
    var s = setup();
    s.sim.command(C('iniciar', 'ph'));
    s.run(601);
    equal([s.store.state.cal.fase, s.store.state.cal.guardado], ['volver', false]);
  });
  test('calibración: rechaza temperatura inválida y un segundo inicio', function () {
    var s = setup();
    equal(C('iniciar', 'ec', 80), null);
    s.sim.command({ cal: 'iniciar', sensor: 'ec', temp: 80 });
    equal(s.sim.calibration.active(), false);
    s.sim.command(C('iniciar', 'ph'));
    s.sim.command(C('iniciar', 'ec', 25));
    equal(s.sim.calibration.message().sensor, 'ph');
  });

  test('pantalla: el asistente guía el pH de principio a fin', function () {
    var t = { ms: new Date(2026, 0, 1, 12).getTime() };
    var clock = function () { return t.ms; };
    var store = HAS.createStore(clock);
    var tr = HAS.createSimTransport({ periodMs: 0, delayMs: 0, clock: clock, random: function () { return 0.5; } });
    var root = document.createElement('div');
    document.getElementById('sandbox').replaceChildren(root);
    HAS.mountDashboard(root, store, tr);
    var run = function () { for (var i = 0; i < 10; i++) { t.ms += 1000; tr.device.step(1); } };
    var $ = function (q) { return root.querySelector(q); };
    var progress = function () { return $('[data-id="cal-progress"]').textContent; };

    $('[data-cal-start="ph"]').click();
    equal(progress(), 'Paso 1 de 4');
    assert($('[data-id="cal-steps"]').textContent.indexOf('7,00') > 0);
    assert($('[data-id="cal-action"]').disabled, 'todavía inestable');
    equal($('[data-sensor="ph"] .note').textContent, 'En calibración');
    run();
    $('[data-id="cal-action"]').click();
    equal(progress(), 'Paso 2 de 4');
    assert($('[data-id="cal-steps"]').textContent.indexOf('4,01') > 0);
    run();
    $('[data-id="cal-action"]').click();
    equal(progress(), 'Paso 3 de 4');
    $('[data-id="cal-action"]').click();
    equal(progress(), 'Paso 4 de 4');
    assert($('[data-id="cal-cancel"]').hidden);
    $('[data-id="cal-action"]').click();
    assert($('[data-id="cal-steps"]').closest('[hidden]'), 'vuelve al inicio');
  });
})();
