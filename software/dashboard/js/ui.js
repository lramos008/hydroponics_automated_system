// Arma la pantalla una vez y después solo actualiza textos y estados.
// Todo dato recibido se escribe con textContent, nunca como HTML.
(function (HAS) {
  'use strict';

  function h(tag, attrs, children) {
    var node = document.createElement(tag);
    Object.keys(attrs || {}).forEach(function (k) {
      if (k === 'text') node.textContent = attrs[k];
      else node.setAttribute(k, attrs[k]);
    });
    (children || []).forEach(function (c) { node.appendChild(c); });
    return node;
  }
  function setText(node, text) { if (node.textContent !== text) node.textContent = text; }

  HAS.mountDashboard = function (root, store, transport) {
    root.replaceChildren();
    root.classList.add('has');

    function send(key, cmd, done) {
      store.expect(key, done);
      transport.send(cmd);
    }

    // Encabezado y modo
    var conn = h('div', { class: 'conn', role: 'status', 'data-id': 'conn' });
    var badge = h('span', { class: 'sim-badge', text: 'DATOS SIMULADOS' });
    var modeButtons = {};
    var modeBox = h('div', { class: 'modes' }, HAS.MODES.map(function (m) {
      var b = h('button', { type: 'button', 'data-mode': m, text: m === 'auto' ? 'Automático' : 'Manual' });
      b.addEventListener('click', function () {
        if (store.state.mode === m) return;
        send('modo', HAS.commands.mode(m), function (s) { return s.mode === m; });
      });
      modeButtons[m] = b;
      return b;
    }));
    root.appendChild(h('header', {}, [h('div', {}, [h('h1', { text: 'HAS · Hidroponía' }), conn, badge]), modeBox]));

    var faults = h('div', { class: 'faults', 'data-id': 'faults', 'aria-live': 'polite' });
    root.appendChild(faults);

    // Mediciones
    var sensorCards = {};
    root.appendChild(h('section', { class: 'sensors' }, HAS.SENSORS.map(function (s) {
      var value = h('span', { class: 'value' }), note = h('div', { class: 'note' });
      var card = h('div', { class: 'card sensor' + (s.principal ? '' : ' extra'), 'data-sensor': s.key }, [
        h('div', { class: 'muted', text: s.name }),
        h('div', {}, [value, h('span', { class: 'unit', text: ' ' + s.unit })]),
        note
      ]);
      sensorCards[s.key] = { card: card, value: value, note: note };
      return card;
    })));

    var calibration = HAS.mountCalibration(store, function (cmd) { send('calibracion', cmd); }, h);
    root.appendChild(calibration.card);

    // Actuadores
    var modeHint = h('div', { class: 'muted', 'data-id': 'mode-hint' });
    var rows = {};
    var loadCard = h('section', { class: 'card loads' }, [h('h2', { text: 'Actuadores' }), modeHint]);
    HAS.LOADS.forEach(function (l) {
      var reading = h('div', { class: 'reading' }), pill = h('span', { class: 'pill' });
      var hint = h('div', { class: 'hint' }), button = h('button', { type: 'button' });
      var row = h('div', { class: 'load', 'data-load': l.id }, [
        h('div', {}, [h('div', { class: 'name', text: l.name }), h('div', { class: 'muted small kind', text: l.kind }), hint]),
        reading, h('div', {}, [pill]), button
      ]);
      button.addEventListener('click', function () {
        var view = HAS.loadView(l, store.state, store.isOnline());
        if (view.disabled) return;
        var cmd = view.command;
        send('carga ' + l.id, cmd, function (s) {
          var st = s.loads[l.id];
          if (cmd.reset) return st !== 'falla';
          return cmd.on ? st !== 'off' : st !== 'on' && st !== 'arrancando';
        });
      });
      rows[l.id] = { row: row, reading: reading, pill: pill, hint: hint, button: button };
      loadCard.appendChild(row);
    });

    // Dosificación y ajustes
    var doseList = h('div', { 'data-id': 'doses' });
    var inputs = {
      ph_max: h('input', { type: 'number', step: '0.1', name: 'ph_max', min: HAS.SETTINGS_LIMITS.ph_max[0], max: HAS.SETTINGS_LIMITS.ph_max[1], required: '' }),
      ec_min: h('input', { type: 'number', step: '0.1', name: 'ec_min', min: HAS.SETTINGS_LIMITS.ec_min[0], max: HAS.SETTINGS_LIMITS.ec_min[1], required: '' }),
      luz_on: h('input', { type: 'time', name: 'luz_on', required: '' }),
      luz_off: h('input', { type: 'time', name: 'luz_off', required: '' })
    };
    var labels = { ph_max: 'pH máximo', ec_min: 'EC mínima (mS/cm)', luz_on: 'Luz encendida desde', luz_off: 'Luz encendida hasta' };
    var submit = h('button', { type: 'submit', class: 'primary' });
    var formError = h('div', { class: 'hint', role: 'alert' });
    var dirty = false;
    var form = h('form', { class: 'card', novalidate: '' }, [h('h2', { text: 'Ajustes' })].concat(
      Object.keys(inputs).map(function (k) {
        inputs[k].addEventListener('input', function () { dirty = true; });
        return h('label', {}, [h('span', { text: labels[k] }), inputs[k]]);
      }), [formError, submit]));
    form.addEventListener('submit', function (e) {
      e.preventDefault();
      if (!store.isOnline()) return;
      var cmd = HAS.commands.settings({
        ph_max: parseFloat(inputs.ph_max.value), ec_min: parseFloat(inputs.ec_min.value),
        luz_on: inputs.luz_on.value, luz_off: inputs.luz_off.value
      });
      formError.textContent = cmd ? '' : 'Revisá los valores: pH entre 4 y 8, EC entre 0,5 y 3, y horarios completos.';
      if (!cmd) return;
      dirty = false;
      send('ajustes', cmd);
    });
    var side = h('div', { class: 'side desktop-only' }, [
      h('section', { class: 'card' }, [h('h2', { text: 'Dosificación' }), h('div', { class: 'muted', text: 'Dosis aplicadas hoy, sobre el máximo diario' }), doseList]), form
    ]);
    root.appendChild(h('div', { class: 'main' }, [loadCard, side]));

    // Gráficos y eventos
    function chartCard(key, title, color, bandColor) {
      var sensor = HAS.SENSORS.find(function (s) { return s.key === key; });
      var sub = h('div', { class: 'muted' });
      var body = h('div', { 'data-chart': key });
      var card = h('section', { class: 'card' }, [h('h2', { text: title }), sub, body]);
      var chart = HAS.createChart(body, { color: color, bandColor: bandColor, decimals: sensor.decimals, label: title });
      var tbody = h('tbody');
      var table = h('details', {}, [h('summary', { text: 'Ver tabla' }), h('table', {}, [tbody])]);
      card.appendChild(table);
      return {
        card: card,
        update: function (state) {
          var band = HAS.targetRange(sensor, state.settings);
          setText(sub, 'Banda objetivo ' + HAS.formatNumber(band[0], 1) + ' – ' + HAS.formatNumber(band[1], 1) + (sensor.unit ? ' ' + sensor.unit : ''));
          var points = state.history.filter(function (p) { return p[key] !== undefined; })
            .map(function (p) { return { t: p.t, v: p[key] }; });
          chart.update(points, band);
          if (table.open) {
            tbody.replaceChildren.apply(tbody, points.slice(-10).reverse().map(function (p) {
              return h('tr', {}, [h('td', { text: HAS.formatTime(p.t) }), h('td', { text: HAS.formatNumber(p.v, sensor.decimals) })]);
            }));
          }
        }
      };
    }
    var charts = [chartCard('ph', 'pH', '#14523c', '#e2efe8'), chartCard('ec', 'EC', '#1d5f8a', '#e6eef6')];
    var eventList = h('ul', { 'data-id': 'events' });
    root.appendChild(h('div', { class: 'bottom desktop-only' }, charts.map(function (c) { return c.card; }).concat(
      [h('section', { class: 'card' }, [h('h2', { text: 'Eventos' }), eventList])])));

    var lastHistory = -1, lastSettings = null, lastEvent = null, faultKey = '';

    function render() {
      var s = store.state;
      var online = store.isOnline();
      var connection = HAS.connectionView(store);
      setText(conn, connection.text);
      badge.hidden = transport.kind !== 'sim' && !s.simulated;
      conn.classList.toggle('off', !connection.online);

      HAS.MODES.forEach(function (m) {
        modeButtons[m].setAttribute('aria-pressed', String(s.mode === m));
        modeButtons[m].disabled = !online || !!s.pending.modo;
      });
      setText(modeHint, s.mode === 'manual'
        ? 'Manual: podés accionar las cargas. Las protecciones siguen activas.'
        : 'Automático: decide el equipo. Pasá a Manual para accionar.');

      var list = HAS.faultView(s);
      var key = JSON.stringify(list);
      if (key !== faultKey) {
        faultKey = key;
        faults.replaceChildren.apply(faults, list.map(function (f) {
          return h('div', { class: 'fault' }, [
            h('div', {}, [h('b', { text: f.title + ': ' }), h('span', { text: f.text })]),
            h('b', { text: f.hora })
          ]);
        }));
      }

      HAS.SENSORS.forEach(function (sensor) {
        var v = HAS.sensorView(sensor, s.sensors[sensor.key], s.settings);
        var c = sensorCards[sensor.key];
        if (HAS.isCalibrating(s) && s.cal.sensor === sensor.key) v = { value: '—', note: 'En calibración', level: 'warn' };
        setText(c.value, v.value);
        setText(c.note, v.note);
        c.card.dataset.level = v.level;
        c.card.classList.toggle('stale', !online);
      });

      HAS.LOADS.forEach(function (l) {
        var v = HAS.loadView(l, s, online);
        var r = rows[l.id];
        r.row.dataset.state = v.state;
        setText(r.reading, v.reading);
        setText(r.pill, v.label);
        setText(r.hint, v.hint);
        setText(r.button, v.action);
        r.button.disabled = v.disabled;
        r.button.setAttribute('aria-label', v.action + ' ' + v.name);
      });

      if (s.doses) {
        var text = HAS.LOADS.filter(function (l) { return l.dosificadora; }).map(function (l) {
          return l.name + ': ' + s.doses.hoy[l.id] + ' de ' + s.doses.max[l.id];
        });
        if (doseList.textContent !== text.join('')) {
          doseList.replaceChildren.apply(doseList, text.map(function (t) { return h('div', { text: t }); }));
        }
      } else setText(doseList, 'Sin datos');

      if (s.settings !== lastSettings && !dirty) {
        lastSettings = s.settings;
        if (s.settings) Object.keys(inputs).forEach(function (k) { inputs[k].value = s.settings[k]; });
      }
      submit.disabled = !online || !!s.pending.ajustes;
      setText(submit, s.pending.ajustes ? 'Esperando…' : 'Enviar al equipo');

      var stamp = s.history.length ? s.history[s.history.length - 1].t + ':' + s.history.length : 0;
      var chartKey = stamp + JSON.stringify(s.settings);
      if (chartKey !== lastHistory) {
        lastHistory = chartKey;
        charts.forEach(function (c) { c.update(s); });
      }

      if (s.events[0] !== lastEvent) {
        lastEvent = s.events[0];
        eventList.replaceChildren.apply(eventList, s.events.slice(0, 10).map(function (e) {
          return h('li', { class: e.alarm ? 'alarm' : '', text: e.hora + ' · ' + (e.alarm ? 'Alarma: ' : '') + (e.carga ? HAS.loadById(e.carga).name + ' · ' : '') + e.msg });
        }));
      }
    }

    store.subscribe(render);
    store.subscribe(calibration.render);
    calibration.render();
    render();
    transport.connect({
      onMessage: function (topic, payload) { store.receive(topic, payload); },
      onLink: function (up) { store.setLink(up); }
    });
    return { render: render };
  };
})(globalThis.HAS = globalThis.HAS || {});
