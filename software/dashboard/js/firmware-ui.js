// Tarjeta "Actualización del equipo". El usuario ve versiones y un botón; la
// carga de un .bin suelto es solo para el técnico (?tecnico).
(function (HAS) {
  'use strict';

  // Motivos que dice el equipo y tienen sentido para el usuario.
  var REASONS = ['El equipo está en modo Seguro', 'Hay una calibración en curso'];
  // Parte de la barra que ocupa cada fase: [desde, ancho].
  var SPAN = { subiendo: [0, 30], preparando: [30, 0], borrando: [30, 0], grabando: [35, 35], verificando: [70, 30] };

  HAS.newerVersion = function (a, b) {
    var x = String(a).split('.'), y = String(b).split('.');
    for (var i = 0; i < Math.max(x.length, y.length); i++) {
      var d = (Number(x[i]) || 0) - (Number(y[i]) || 0);
      if (d) return d > 0;
    }
    return false;
  };

  HAS.packageBytes = function (pkg) {
    var text = atob(pkg.data), bytes = new Uint8Array(text.length);
    for (var i = 0; i < text.length; i++) bytes[i] = text.charCodeAt(i);
    return bytes;
  };

  HAS.mountFirmware = function (store, send, h, technician, demo) {
    var pkg = HAS.PACKAGE;
    var version = h('div', { 'data-id': 'update-version' });
    var notes = h('div', { class: 'muted' });
    var hint = h('div', { class: 'note', text: 'Puede tardar unos minutos y la bomba se detiene mientras tanto. No desenchufes el equipo.' });
    var start = h('button', { type: 'button', 'data-id': 'update', class: 'primary', text: 'Actualizar' });
    var bar = h('progress', { max: '100', value: '0' });
    var status = h('div', { class: 'muted', role: 'status', 'data-id': 'firmware-status' });
    var input = technician ? h('input', { type: 'file', name: 'firmware', accept: '.bin' }) : null;
    var install = technician ? h('button', { type: 'button', 'data-id': 'flash', text: 'Instalar el archivo' }) : null;
    var card = h('section', { class: 'card records' }, [
      h('h2', { text: 'Actualización del equipo' }),
      version, notes, hint,
      h('div', { class: 'cal-actions' }, [start]),
      technician ? h('div', { class: 'cal-actions' }, [h('label', {}, [h('span', { text: 'Archivo .bin' }), input]), install]) : null,
      bar, status
    ].filter(Boolean));

    var update = HAS.createUpdate({ send: send, now: store.now, onChange: render });

    function render() {
      var s = update.state;
      // Con el equipo sin responder se ofrece reinstalar: así se lo recupera.
      var offline = store.state.link && store.state.device === 'offline';
      var ready = offline || store.isOnline();
      var installed = store.state.version;
      // El paquete de prueba no se ofrece nunca a un equipo real en marcha.
      var usable = !!pkg && (!pkg.prueba || offline || demo || store.state.simulated);
      var newer = usable && !offline && !!installed && HAS.newerVersion(pkg.version, installed);
      var offer = newer || (usable && offline);

      var line = offline ? 'El equipo no responde'
        : !installed ? 'Versión desconocida'
        : 'Versión ' + installed + (newer ? ' · Hay una versión ' + pkg.version + ' disponible' : ' · El equipo está al día');
      if (version.textContent !== line) version.textContent = line;
      notes.textContent = newer ? pkg.notas : '';
      notes.hidden = !newer;
      hint.hidden = !offer || s.active;
      start.hidden = !offer && !s.active;
      start.disabled = s.active || !ready || !offer;
      start.textContent = s.error ? 'Reintentar' : offline ? 'Reinstalar la versión ' + (pkg ? pkg.version : '') : 'Actualizar';
      if (install) {
        input.disabled = s.active;
        install.disabled = s.active || !ready || !input.files.length;
      }

      var span = SPAN[s.phase] || [0, 0];
      bar.hidden = !s.active;
      bar.value = Math.round(span[0] + span[1] * s.percent / 100);
      var text = s.active ? 'Actualizando… ' + bar.value + ' %'
        : s.error ? (technician ? s.error
          : 'No se pudo actualizar' + (REASONS.indexOf(s.error) >= 0 ? ': ' + s.error.toLowerCase() : ''))
        : s.phase === 'ok' ? 'El equipo quedó actualizado' : '';
      if (status.textContent !== text) status.textContent = text;
    }

    start.addEventListener('click', function () { update.start(HAS.packageBytes(pkg)); });
    if (install) {
      input.addEventListener('change', render);
      install.addEventListener('click', function () {
        input.files[0].arrayBuffer().then(function (buffer) { update.start(new Uint8Array(buffer)); });
      });
    }

    var last = null;
    return {
      card: card,
      update: update,
      render: function () {
        var msg = store.state.update;
        if (msg && msg !== last) { last = msg; update.receive(msg); }
        update.tick();
        render();
      }
    };
  };
})(globalThis.HAS = globalThis.HAS || {});
