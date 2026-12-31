// Tarjeta "Perfil de la planta": elegir, modificar y mandar al equipo.
(function (HAS) {
  'use strict';

  HAS.mountProfile = function (store, send, h, storage) {
    var list = HAS.createProfileList(storage);
    var inputs = {};
    var dirty = false, shown = null;

    function field(key, label, attrs) {
      inputs[key] = h(attrs.tag || 'input', attrs.tag ? { name: key } : Object.assign({ name: key, required: '' }, attrs));
      return h('label', {}, [h('span', { text: label }), inputs[key]]);
    }

    var select = h('select', { name: 'preset' });
    function fillOptions() {
      select.replaceChildren.apply(select, list.all().map(function (p) {
        return h('option', { value: p.nombre, text: p.nombre });
      }));
    }

    var fields = [field('nombre', 'Nombre', { type: 'text', maxlength: '20' }), field('luz_modo', 'Modo de luz', { tag: 'select' })];
    HAS.LIGHT_MODES.forEach(function (m) { inputs.luz_modo.appendChild(h('option', { value: m[0], text: m[1] })); });
    HAS.PROFILE_TIMES.forEach(function (f) { fields.push(field(f[0], f[1], { type: 'time' })); });
    HAS.PROFILE_NUMBERS.forEach(function (f) {
      fields.push(field(f[0], f[1], { type: 'number', min: f[2], max: f[3], step: f[4] }));
    });

    function fill(p) {
      Object.keys(inputs).forEach(function (k) { inputs[k].value = p[k]; });
    }
    function read() {
      var p = { nombre: inputs.nombre.value, luz_modo: inputs.luz_modo.value };
      HAS.PROFILE_TIMES.forEach(function (f) { p[f[0]] = inputs[f[0]].value; });
      HAS.PROFILE_NUMBERS.forEach(function (f) { p[f[0]] = parseFloat(inputs[f[0]].value); });
      return p;
    }

    var current = h('div', { class: 'muted', 'data-id': 'profile-current' });
    var encoder = h('div', { class: 'encoder', role: 'status', 'data-id': 'encoder', text: 'Se está usando el encoder: el equipo no acepta cambios hasta que se suelte.' });
    var error = h('div', { class: 'hint', role: 'alert' });
    var submit = h('button', { type: 'submit', class: 'primary' });
    var form = h('form', { class: 'card profile desktop-only', novalidate: '' }, [
      h('h2', { text: 'Perfil de la planta' }), current, encoder,
      h('label', {}, [h('span', { text: 'Cargar un perfil guardado' }), select]),
      h('div', { class: 'fields' }, fields), error, submit
    ]);

    fillOptions();
    fill(list.all()[0]);
    select.addEventListener('change', function () {
      var p = list.find(select.value);
      if (p) { dirty = true; fill(p); error.textContent = ''; }
    });
    form.addEventListener('input', function (e) { if (e.target !== select) dirty = true; });
    form.addEventListener('submit', function (e) {
      e.preventDefault();
      if (!store.isOnline() || store.state.encoder) return;
      var profile = HAS.checkProfile(read());
      error.textContent = profile ? '' : 'Revisá los valores: hay alguno vacío, fuera de rango o un mínimo mayor que su máximo.';
      if (!profile) return;
      list.save(profile);
      fillOptions();
      select.value = profile.nombre;
      dirty = false;
      send('perfil', HAS.commands.profile(profile));
    });

    function render() {
      var s = store.state;
      // Lo que se guarda en el equipo (también con el encoder) pisa el formulario.
      if (s.profile && s.profile !== shown && !dirty) {
        shown = s.profile;
        fill(s.profile);
        select.value = s.profile.nombre;
      }
      current.textContent = s.profile ? 'En el equipo: ' + s.profile.nombre : 'El equipo todavía no informó su perfil';
      encoder.hidden = !s.encoder;
      submit.disabled = !store.isOnline() || s.encoder || !!s.pending.perfil;
      var label = s.pending.perfil ? 'Esperando…' : 'Enviar al equipo';
      if (submit.textContent !== label) submit.textContent = label;
    }

    return { card: form, render: render };
  };
})(globalThis.HAS = globalThis.HAS || {});
