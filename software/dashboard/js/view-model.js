// Convierte el estado en lo que la pantalla muestra. Funciones puras, sin DOM.
(function (HAS) {
  'use strict';

  var LABELS = { off: 'APAGADO', arrancando: 'ARRANCANDO', on: 'ENCENDIDO', falla: 'FALLA' };

  HAS.formatNumber = function (v, decimals) {
    return v === undefined || v === null ? '—' : v.toFixed(decimals).replace('.', ',');
  };

  HAS.sensorView = function (sensor, value, settings, profile) {
    var view = { key: sensor.key, name: sensor.name, unit: sensor.unit, value: '—', note: 'Sin datos', level: 'none' };
    if (value === undefined) return view;
    if (sensor.binario) {
      view.value = value ? 'OK' : 'BAJO';
      view.note = value ? 'Sobre el mínimo' : 'Reponer agua';
      view.level = value ? 'ok' : 'bad';
      return view;
    }
    view.value = HAS.formatNumber(value, sensor.decimals);
    var range = HAS.targetRange(sensor, settings, profile);
    if (!range) { view.note = ''; view.level = 'ok'; return view; }
    view.level = value < range[0] || value > range[1] ? 'warn' : 'ok';
    view.note = value < range[0] ? 'Bajo' : value > range[1] ? 'Alto' : 'En rango';
    return view;
  };

  // Las bandas siguen al perfil en uso; sin perfil, a los ajustes del equipo.
  HAS.targetRange = function (sensor, settings, profile) {
    if (!sensor.rango) return null;
    if (profile) {
      var keys = { ph: ['ph_min', 'ph_max'], ec: ['ec_min', 'ec_max'], t_agua: ['agua_min', 'agua_max'] }[sensor.key];
      if (keys) return [profile[keys[0]], profile[keys[1]]];
    }
    var r = sensor.rango.slice();
    var width = r[1] - r[0];
    if (settings && sensor.key === 'ph') r = [settings.ph_max - width, settings.ph_max];
    if (settings && sensor.key === 'ec') r = [settings.ec_min, settings.ec_min + width];
    return r;
  };

  HAS.loadView = function (load, state, online) {
    var st = state.loads[load.id];
    var pending = !!state.pending['carga ' + load.id];
    var reading = state.readings[load.id];
    var view = {
      id: load.id, name: load.name, kind: load.kind,
      state: st || 'none',
      label: st ? LABELS[st] : 'SIN DATOS',
      reading: st === 'off' || reading === undefined ? '—' : HAS.formatNumber(reading, load.decimals) + ' ' + load.unit,
      action: 'Encender', disabled: true, hint: '', command: null
    };
    if (st === 'falla') {
      view.hint = state.faultMsg[load.id] ? state.faultMsg[load.id].msg : 'Falla';
      view.action = 'Rearmar';
      view.disabled = !online;
      view.command = HAS.commands.reset(load.id);
    } else {
      var isOn = st === 'on' || st === 'arrancando';
      view.action = isOn ? 'Apagar' : 'Encender';
      var blocked = isOn ? null : HAS.blockReason(load.id, state.loads, state.sensors.nivel, state.doses, HAS.isCalibrating(state));
      view.hint = blocked || '';
      view.disabled = !online || state.mode !== 'manual' || !st || !!blocked;
      view.command = HAS.commands.load(load.id, !isOn);
    }
    if (pending) { view.action = 'Esperando…'; view.disabled = true; }
    return view;
  };

  HAS.connectionView = function (store) {
    var s = store.state;
    var age = s.lastData === null ? null : Math.max(0, Math.round((store.now() - s.lastData) / 1000));
    var ago = age === null ? 'sin datos todavía' : 'actualizado hace ' + age + ' s';
    if (!s.link) return { online: false, text: 'Sin conexión con el broker · ' + ago };
    if (s.device === 'offline') return { online: false, text: 'Equipo desconectado · ' + ago };
    if (!store.isOnline()) return { online: false, text: 'Sin datos recientes del equipo · ' + ago };
    return { online: true, text: 'En línea · ' + ago };
  };

  HAS.faultView = function (state) {
    var list = HAS.LOADS.filter(function (l) { return state.loads[l.id] === 'falla'; }).map(function (l) {
      var alarm = state.faultMsg[l.id];
      var effect = l.id === 'circ' ? ' La dosificación queda bloqueada.' : '';
      return { id: l.id, title: 'Falla en ' + l.name, text: (alarm ? alarm.msg : 'Sin detalle') + '.' + effect, hora: alarm ? alarm.hora : '' };
    });
    if (state.mode === 'seguro') {
      var cause = state.cause === 'nivel' ? 'El tanque se quedó sin solución.' : 'La bomba de circulación dejó de funcionar.';
      list.unshift({ id: 'seguro', title: 'Modo Seguro', text: cause + ' Resolvé la causa y rearmá.', hora: '', rearm: true });
    }
    return list;
  };
})(globalThis.HAS = globalThis.HAS || {});
