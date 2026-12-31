// Controles de demostración. "source" es el transporte simulado o el puente MQTT.
(function (HAS) {
  'use strict';

  HAS.mountSimPanel = function (source) {
    var panel = document.getElementById('sim-panel');
    panel.hidden = false;
    var select = document.getElementById('sim-load');
    HAS.LOADS.forEach(function (l) { select.add(new Option(l.name, l.id)); });
    var on = function (id, fn) { document.getElementById(id).addEventListener('click', fn); };
    var level = true;
    on('sim-fault', function () { source.device.injectFault(select.value); });
    on('sim-worn', function (e) { source.device.calibration.worn = e.target.checked; });
    on('sim-encoder', function (e) { source.device.setEncoder(e.target.checked); });
    on('sim-clear', function () { source.device.clearFaults(); });
    on('sim-ph', function () { source.device.bumpPh(); });
    on('sim-level', function (e) {
      level = !level;
      source.device.setLevel(level);
      e.target.textContent = level ? 'Vaciar tanque' : 'Llenar tanque';
    });
    on('sim-wifi', function (e) {
      var up = !source.isDeviceOnline();
      source.setOnline(up);
      e.target.textContent = up ? 'Cortar WiFi' : 'Restaurar WiFi';
    });
  };
})(globalThis.HAS = globalThis.HAS || {});
