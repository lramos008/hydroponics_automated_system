(function () {
  'use strict';
  var T = HAS.TOPICS;

  test('protocolo: acepta el ejemplo de has/sensores', function () {
    var m = HAS.parseMessage(T.sensores, '{"ph":6.1,"ec":1.6,"nivel":1,"flujo":4.2}');
    equal(m.data, { ph: 6.1, ec: 1.6, nivel: 1, flujo: 4.2 });
  });
  test('protocolo: descarta JSON roto, tema desconocido y tipos erróneos', function () {
    equal(HAS.parseMessage(T.sensores, '{ph:'), null);
    equal(HAS.parseMessage('otra/cosa', '{}'), null);
    equal(HAS.parseMessage(T.sensores, '{"ph":"6.1"}'), null);
    equal(HAS.parseMessage(T.sensores, '[1,2]'), null);
    equal(HAS.parseMessage(T.actuadores, '{"modo":"turbo","cargas":{}}'), null);
    equal(HAS.parseMessage(T.estado, 'quizas'), null);
  });
  test('protocolo: ignora estados de carga inválidos', function () {
    var m = HAS.parseMessage(T.actuadores, '{"modo":"auto","cargas":{"circ":"on","aire":"volando","xx":"on"}}');
    equal(m.data.cargas, { circ: 'on' });
  });
  test('protocolo: los ajustes fuera de rango no generan comando', function () {
    var ok = { ph_max: 6.5, ec_min: 1.4, luz_on: '07:00', luz_off: '23:00' };
    assert(HAS.commands.settings(ok));
    equal(HAS.commands.settings(Object.assign({}, ok, { ph_max: 12 })), null);
    equal(HAS.commands.settings(Object.assign({}, ok, { ec_min: NaN })), null);
    equal(HAS.commands.settings(Object.assign({}, ok, { luz_on: '25:00' })), null);
  });
})();
