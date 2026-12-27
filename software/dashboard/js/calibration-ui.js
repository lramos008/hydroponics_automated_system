// Tarjeta de calibración: botones para iniciar y asistente paso a paso.
// Refleja el estado del equipo, también si la calibración se inició desde él.
(function (HAS) {
  'use strict';

  HAS.mountCalibration = function (store, send, h) {
    var temp = h('input', { type: 'number', step: '0.5', value: '25', name: 'cal_temp',
      min: HAS.CALIBRATION.ec.temp[0], max: HAS.CALIBRATION.ec.temp[1] });
    var error = h('div', { class: 'hint', role: 'alert' });
    var lasts = {}, starts = [];
    // Un bloque por sensor: sus patrones, su fecha y su botón.
    var blocks = Object.keys(HAS.CALIBRATION).map(function (key) {
      var def = HAS.CALIBRATION[key];
      var values = def.patrones.map(function (v) { return HAS.formatNumber(v, key === 'ph' ? 2 : 3); });
      lasts[key] = h('div', { class: 'muted', 'data-cal-last': key });
      var b = h('button', { type: 'button', class: 'primary', 'data-cal-start': key, text: 'Calibrar ' + def.name });
      b.addEventListener('click', function () {
        var cmd = HAS.commands.calibration('iniciar', key, parseFloat(temp.value));
        error.textContent = cmd ? '' : 'Ingresá la temperatura del patrón, entre 5 y 40 °C.';
        if (cmd) send(cmd);
      });
      starts.push(b);
      var parts = [
        h('h3', { text: 'Sensor de ' + def.name }),
        h('div', { text: (key === 'ph' ? 'Buffers ' : 'Patrones ') + values.join(' y ') + (def.unit ? ' ' + def.unit : '') }),
        lasts[key]
      ];
      if (def.temp) parts.push(h('label', {}, [h('span', { text: 'Temperatura del patrón (°C)' }), temp]), error);
      parts.push(b);
      return h('div', { class: 'cal-block', 'data-cal-block': key }, parts);
    });
    var idle = h('div', { class: 'cal-blocks' }, blocks);

    var progress = h('div', { class: 'muted', 'data-id': 'cal-progress' });
    var steps = h('ol', { 'data-id': 'cal-steps' });
    var reading = h('div', { class: 'cal-reading', 'data-id': 'cal-reading' });
    var status = h('div', { class: 'note', 'data-id': 'cal-status', role: 'status' });
    var action = h('button', { type: 'button', class: 'primary', 'data-id': 'cal-action' });
    var cancel = h('button', { type: 'button', 'data-id': 'cal-cancel', text: 'Cancelar' });
    var wizard = h('div', {}, [progress, steps, reading, status, h('div', { class: 'cal-actions' }, [action, cancel])]);

    var title = h('h2');
    var card = h('section', { class: 'card calibration', 'data-id': 'calibration' }, [title, idle, wizard]);

    action.addEventListener('click', function () {
      var view = HAS.calibrationView(store.state, store.isOnline());
      if (view && !view.action.disabled) send(view.action.command);
    });
    cancel.addEventListener('click', function () { send(HAS.commands.calibration('cancelar')); });

    var stepsKey = '';
    function setText(node, text) { if (node.textContent !== text) node.textContent = text; }

    return {
      card: card,
      render: function () {
        var s = store.state;
        var online = store.isOnline();
        var pending = !!s.pending.calibracion;
        var view = HAS.calibrationView(s, online);
        idle.hidden = !!view;
        wizard.hidden = !view;
        card.classList.toggle('active', !!view);
        setText(title, view ? view.title : 'Calibración');
        Object.keys(lasts).forEach(function (k) {
          setText(lasts[k], 'Última calibración: ' + ((s.cal && s.cal.ultima[k]) || 'sin registro'));
        });
        starts.forEach(function (b) { b.disabled = !online || !s.cal || pending; });
        if (!view) return;
        setText(progress, 'Paso ' + view.step + ' de ' + view.total);
        var key = view.instructions.join('|');
        if (key !== stepsKey) {
          stepsKey = key;
          steps.replaceChildren.apply(steps, view.instructions.map(function (t) { return h('li', { text: t }); }));
        }
        setText(reading, view.reading);
        setText(status, view.status);
        status.parentElement.dataset.level = view.level;
        setText(action, pending ? 'Esperando…' : view.action.label);
        action.disabled = view.action.disabled || pending;
        cancel.hidden = !view.cancel;
        cancel.disabled = !online || pending;
      }
    };
  };
})(globalThis.HAS = globalThis.HAS || {});
