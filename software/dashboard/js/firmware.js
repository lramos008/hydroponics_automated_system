// Envío del firmware del STM32 al equipo, de a pedazos, y seguimiento del
// grabado. No toca el DOM.
(function (HAS) {
  'use strict';

  var CHUNK = 600;
  var UPLOAD_MS = 8000, FIRST_MS = 30000, FLASH_MS = 60000;
  var TRIES = 10;
  HAS.FIRMWARE_MAX = 384 * 1024;

  HAS.crc32 = function (bytes) {
    var c = 0xFFFFFFFF;
    for (var i = 0; i < bytes.length; i++) {
      c ^= bytes[i];
      for (var k = 0; k < 8; k++) c = c & 1 ? (c >>> 1) ^ 0xEDB88320 : c >>> 1;
    }
    return (c ^ 0xFFFFFFFF) >>> 0;
  };

  // Motivo por el que el archivo no sirve, o null. El equipo lo vuelve a revisar.
  HAS.firmwareProblem = function (bytes) {
    if (!bytes || bytes.length < 8) return 'El archivo está vacío';
    if (bytes.length > HAS.FIRMWARE_MAX) return 'El archivo supera los 384 KB';
    var word = function (i) { return (bytes[i] | bytes[i + 1] << 8 | bytes[i + 2] << 16 | bytes[i + 3] << 24) >>> 0; };
    var sp = word(0), pc = word(4);
    if (sp <= 0x20000000 || sp > 0x20018000 || pc < 0x08000000 || pc >= 0x08000000 + HAS.FIRMWARE_MAX) {
      return 'No parece un .bin para el STM32F401';
    }
    return null;
  };

  // options: { send(cmd), now(), onChange(estado) }
  HAS.createUpdate = function (options) {
    var state = { active: false, phase: null, percent: 0, error: null };
    var file = null, sent = -1, lastCmd = null, tries = 0, until = 0;

    function changed() { options.onChange(state); }
    function send(cmd, wait) {
      lastCmd = cmd;
      until = options.now() + wait;
      options.send({ fw: cmd });
    }
    function finish(error) {
      state.active = false;
      state.error = error || null;
      changed();
    }

    return {
      state: state,
      start: function (bytes) {
        var problem = HAS.firmwareProblem(bytes);
        if (problem) { state.phase = null; finish(problem); return; }
        file = bytes;
        sent = -1;
        tries = 1;
        Object.assign(state, { active: true, phase: 'subiendo', percent: 0, error: null });
        changed();
        send({ inicio: { size: bytes.length, crc: HAS.crc32(bytes) } }, FIRST_MS);
      },
      receive: function (d) {
        if (!state.active) return;
        if (d.fase === 'error') { finish(d.msg || 'Falló la actualización'); return; }
        state.phase = d.fase;
        if (d.p !== undefined) state.percent = d.p;
        if (d.fase === 'ok') { state.percent = 100; finish(); return; }
        if (d.fase === 'subiendo') {
          // Una respuesta repetida no vuelve a mandar el pedazo.
          if (d.off > sent && d.off < file.length) {
            sent = d.off;
            tries = 1;
            var piece = file.subarray(d.off, d.off + CHUNK);
            changed();
            send({ off: d.off, data: btoa(String.fromCharCode.apply(null, piece)) }, UPLOAD_MS);
            return;
          }
        } else if (d.fase === 'listo') {
          state.phase = 'preparando';
          changed();
          send({ grabar: true }, FLASH_MS);
          return;
        } else {
          until = options.now() + FLASH_MS;
        }
        changed();
      },
      // Reintenta solo la subida: repetir "grabar" grabaría dos veces.
      tick: function () {
        if (!state.active || options.now() < until) return;
        if (state.phase !== 'subiendo' || tries >= TRIES) { finish('El equipo no respondió'); return; }
        tries += 1;
        send(lastCmd, UPLOAD_MS);
      },
      cancel: function () {
        if (!state.active || state.phase !== 'subiendo') return;
        send({ cancelar: true }, 0);
        finish('Envío cancelado');
      }
    };
  };
})(globalThis.HAS = globalThis.HAS || {});
