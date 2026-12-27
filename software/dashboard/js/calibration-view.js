// Qué mostrar en cada paso de la calibración. Funciones puras, sin DOM.
(function (HAS) {
  'use strict';

  function patron(sensor, value) {
    var def = HAS.CALIBRATION[sensor];
    return HAS.formatNumber(value, sensor === 'ph' ? 2 : 3) + (def.unit ? ' ' + def.unit : '');
  }
  function solution(sensor) { return sensor === 'ph' ? 'buffer' : 'patrón'; }

  // Devuelve null si no hay calibración en curso.
  HAS.calibrationView = function (state, online) {
    var c = state.cal;
    if (!c || c.fase === 'inactiva') return null;
    var def = HAS.CALIBRATION[c.sensor];
    var captures = def.patrones.length;
    var total = captures + 2; // capturas + guardar + volver al tanque
    var view = {
      title: 'Calibrando ' + def.name, total: total, reading: '', status: '', level: 'ok',
      cancel: c.fase !== 'volver'
    };

    if (c.fase === 'medir') {
      var p = patron(c.sensor, def.patrones[c.paso - 1]);
      view.step = c.paso;
      view.instructions = [
        c.paso === 1 ? 'Sacá la sonda de ' + def.name + ' del tanque.' : 'Sacá la sonda del ' + solution(c.sensor) + ' anterior.',
        'Enjuagala con agua destilada y secala sin frotar.',
        'Sumergila en el ' + solution(c.sensor) + ' de ' + p + ' y dejala quieta.',
        'Cuando la lectura esté estable, tocá Capturar.'
      ];
      view.reading = 'Lectura de la sonda: ' + HAS.formatNumber(c.crudo, c.sensor === 'ph' ? 1 : 3) + ' ' + def.rawUnit;
      view.status = c.estable ? 'Lectura estable' : 'Esperando que se estabilice…';
      view.level = c.estable ? 'ok' : 'warn';
      view.action = { label: 'Capturar', disabled: !c.estable, command: HAS.commands.calibration('capturar') };
    } else if (c.fase === 'resultado') {
      var r = c.resultado;
      view.step = captures + 1;
      view.status = c.sensor === 'ph'
        ? 'Pendiente de la sonda: ' + HAS.formatNumber(r.valor, 1) + ' % de la ideal'
        : 'Ganancia: ' + HAS.formatNumber(r.valor, 3) + ' · offset: ' + HAS.formatNumber(r.offset, 3) + ' mS/cm';
      view.level = r.ok ? 'ok' : 'bad';
      view.instructions = r.ok
        ? ['El resultado está dentro de lo esperado. Guardalo para aplicarlo.']
        : ['El resultado está fuera de rango: se conserva la calibración anterior.',
           'Revisá que el ' + solution(c.sensor) + ' sea el correcto y el estado de la sonda, cancelá y volvé a empezar.'];
      view.action = { label: 'Guardar', disabled: !r.ok, command: HAS.commands.calibration('guardar') };
    } else {
      view.step = total;
      view.status = c.guardado ? 'Calibración guardada' : 'Calibración cancelada: no se cambió nada';
      view.level = c.guardado ? 'ok' : 'warn';
      view.instructions = ['Enjuagá la sonda y volvé a ponerla en el tanque.',
        'La dosificación sigue bloqueada hasta que lo confirmes.'];
      view.action = { label: 'La sonda está en el tanque', disabled: false, command: HAS.commands.calibration('terminar') };
    }
    if (!online) view.action.disabled = true;
    return view;
  };
})(globalThis.HAS = globalThis.HAS || {});
