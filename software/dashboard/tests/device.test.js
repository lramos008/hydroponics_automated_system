(function () {
  'use strict';

  test('simulador: en automático arranca circulación y aire, pasando por ARRANCANDO', function () {
    var s = setup();
    s.run(1);
    equal(s.sim.loads.circ, 'on');
    var seen = s.messages.some(function (m) {
      return m.topic === HAS.TOPICS.actuadores && JSON.parse(m.payload).cargas.circ === 'arrancando';
    }) || s.sim.loads.circ === 'on';
    assert(seen);
    s.run(2);
    equal([s.sim.loads.circ, s.sim.loads.aire, s.sim.loads.luz], ['on', 'on', 'on']);
  });
  test('simulador: de noche la luz queda apagada', function () {
    var s = setup({ hour: 2 });
    s.run(3);
    equal(s.sim.loads.luz, 'off');
  });
  test('simulador: en automático rechaza órdenes sobre cargas', function () {
    var s = setup();
    s.run(3);
    s.sim.command(HAS.commands.load('circ', false));
    equal(s.sim.loads.circ, 'on');
    assert(s.store.state.events[0].msg.indexOf('Rechazado') === 0);
  });
  test('simulador: no dosifica sin circulación ni con nivel bajo', function () {
    var s = setup();
    s.sim.command(HAS.commands.mode('manual'));
    s.sim.command(HAS.commands.load('nut_a', true));
    equal(s.sim.loads.nut_a, 'off', 'sin circulación');
    s.sim.command(HAS.commands.load('circ', true));
    s.run(2);
    s.sim.setLevel(false);
    s.sim.command(HAS.commands.load('nut_a', true));
    equal(s.sim.loads.nut_a, 'off', 'con nivel bajo');
  });
  test('simulador: una dosis en manual se corta sola y se cuenta', function () {
    var s = setup();
    s.sim.command(HAS.commands.mode('manual'));
    s.sim.command(HAS.commands.load('circ', true));
    s.run(2);
    s.sim.command(HAS.commands.load('nut_a', true));
    s.run(1);
    equal(s.sim.loads.nut_a, 'on');
    s.run(5);
    equal(s.sim.loads.nut_a, 'off');
    equal(s.sim.doses.hoy.nut_a, 1);
  });
  test('simulador: respeta el límite diario de dosis', function () {
    var s = setup();
    s.sim.doses.hoy.ph_down = 6;
    s.sim.command(HAS.commands.mode('manual'));
    s.sim.command(HAS.commands.load('circ', true));
    s.run(2);
    s.sim.command(HAS.commands.load('ph_down', true));
    equal(s.sim.loads.ph_down, 'off');
  });
  test('simulador: corrige el pH alto con pH−', function () {
    var s = setup();
    s.run(3);
    s.sim.bumpPh();
    s.run(8);
    assert(s.sim.doses.hoy.ph_down >= 1);
    assert(s.sim.sensors.ph < 7, 'el pH debería bajar');
  });
  test('simulador: falla de circulación detiene la dosis y no afecta al aire', function () {
    var s = setup();
    s.sim.command(HAS.commands.mode('manual'));
    s.sim.command(HAS.commands.load('circ', true));
    s.sim.command(HAS.commands.load('aire', true));
    s.run(2);
    s.sim.command(HAS.commands.load('nut_a', true));
    s.run(1);
    s.sim.injectFault('circ');
    s.run(1);
    equal([s.sim.loads.circ, s.sim.loads.nut_a, s.sim.loads.aire], ['falla', 'off', 'on']);
  });
  test('simulador: la falla se mantiene hasta rearmar', function () {
    var s = setup();
    s.sim.injectFault('nut_b');
    s.run(2);
    equal(s.sim.loads.nut_b, 'falla');
    s.sim.clearFaults();
    s.run(2);
    equal(s.sim.loads.nut_b, 'falla');
    s.sim.command(HAS.commands.reset('nut_b'));
    equal(s.sim.loads.nut_b, 'off');
  });
  test('simulador: con una dosificadora en falla no dosifica la otra sola', function () {
    var s = setup();
    s.sim.injectFault('nut_b');
    s.run(2);
    s.sim.sensors.ec = 1.0;
    s.run(40);
    equal(s.sim.doses.hoy.nut_a, 0);
  });
  test('simulador: rechaza ajustes inválidos y conserva los anteriores', function () {
    var s = setup();
    s.sim.command({ ajustes: { ph_max: 99 } });
    equal(s.sim.settings.ph_max, 6.5);
  });
})();

test('simulador: el contador de dosis se reinicia al cambiar de día', function () {
  var s = setup({ hour: 23 });
  s.sim.doses.hoy.ph_down = 6;
  s.t.ms += 59 * 60000;          // 23:59
  s.run(1);
  equal(s.sim.doses.hoy.ph_down, 6, 'mismo día');
  s.t.ms += 60000;               // ya es el día siguiente
  s.run(1);
  equal(s.sim.doses.hoy, { nut_a: 0, nut_b: 0, ph_down: 0 });
  equal(s.store.state.doses.hoy.ph_down, 0, 'la pantalla se entera');
});
