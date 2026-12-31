// Tarjeta "Registros": elegir el período, ver el avance y guardar los CSV.
(function (HAS) {
  'use strict';

  HAS.mountRecords = function (store, send, h) {
    var mode = h('select', { name: 'periodo' }, [
      h('option', { value: 'ultimos', text: 'Últimos días' }),
      h('option', { value: 'rango', text: 'Entre dos fechas' }),
      h('option', { value: 'todo', text: 'Todos los registros' })
    ]);
    var count = h('input', { type: 'number', name: 'dias', min: '1', max: String(HAS.RECORD_MAX_DAYS), value: '7' });
    var from = h('input', { type: 'date', name: 'desde' }), to = h('input', { type: 'date', name: 'hasta' });
    var today = HAS.lastDays(1, store.now())[0];
    from.value = to.value = today;
    var countBox = h('label', {}, [h('span', { text: 'Cantidad de días' }), count]);
    var fromBox = h('label', {}, [h('span', { text: 'Desde' }), from]);
    var toBox = h('label', {}, [h('span', { text: 'Hasta' }), to]);
    var start = h('button', { type: 'button', 'data-id': 'download', class: 'primary', text: 'Traer registros' });
    var cancel = h('button', { type: 'button', text: 'Cancelar' });
    var status = h('div', { class: 'muted', role: 'status', 'data-id': 'records-status' });
    var links = h('div', { class: 'cal-actions', 'data-id': 'records-files' });
    var warning = h('div', { class: 'note warning', text: 'Traer todos los registros puede tardar mucho: con un año de datos, cerca de una hora. No cierres esta página mientras tanto.' });
    var card = h('section', { class: 'card records' }, [
      h('h2', { text: 'Registros' }),
      h('div', { class: 'muted', text: 'Mediciones y eventos guardados en la SD del equipo' }),
      h('div', { class: 'cal-actions' }, [h('label', {}, [h('span', { text: 'Período' }), mode]), countBox, fromBox, toBox, start, cancel]),
      warning, status, links
    ]);

    var shown = null;
    var download = HAS.createDownload({ send: send, now: store.now, onChange: render });

    function save(name, label, file) {
      var url = URL.createObjectURL(new Blob([file.csv], { type: 'text/csv;charset=utf-8' }));
      return h('a', { href: url, download: name, class: 'button', text: label + ' (' + file.rows + ' filas)' });
    }

    function render() {
      var s = download.state;
      var byRange = mode.value === 'rango';
      countBox.hidden = mode.value !== 'ultimos';
      warning.hidden = mode.value !== 'todo';
      fromBox.hidden = toBox.hidden = !byRange;
      start.disabled = s.active || !store.isOnline();
      cancel.hidden = !s.active;
      var text = s.active && !s.days ? 'Consultando cuántos días hay…'
        : s.active ? 'Trayendo el día ' + s.day + ' de ' + s.days + ' · ' + s.lines + ' líneas'
        : s.error ? s.error : s.files ? 'Listo' : '';
      if (status.textContent !== text) status.textContent = text;
      if (s.files !== shown) {
        shown = s.files;
        Array.prototype.forEach.call(links.querySelectorAll('a'), function (a) { URL.revokeObjectURL(a.href); });
        links.replaceChildren.apply(links, s.files ? [
          save('has-datos.csv', 'Guardar mediciones', s.files.datos),
          save('has-eventos.csv', 'Guardar eventos', s.files.eventos)
        ] : []);
      }
    }

    mode.addEventListener('change', render);
    start.addEventListener('click', function () {
      if (!store.isOnline()) return;
      if (mode.value === 'todo') { download.startAll(); return; }
      download.start(mode.value === 'rango' ? HAS.dayRange(from.value, to.value)
        : HAS.lastDays(Number(count.value), store.now()));
    });
    cancel.addEventListener('click', download.cancel);

    var last = null;
    return {
      card: card,
      download: download,
      render: function () {
        var block = store.state.record;
        if (block && block !== last) { last = block; download.receive(block); }
        download.tick();
        render();
      }
    };
  };
})(globalThis.HAS = globalThis.HAS || {});
