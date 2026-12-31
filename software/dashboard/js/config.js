// Definiciones compartidas. Todos los archivos cuelgan de globalThis.HAS para
// funcionar abriendo el HTML con doble clic (file://), sin servidor ni build.
(function (HAS) {
  'use strict';

  HAS.TOPICS = {
    sensores: 'has/sensores',
    actuadores: 'has/actuadores',
    lecturas: 'has/lecturas',
    dosis: 'has/dosis',
    ajustes: 'has/ajustes',
    alarmas: 'has/alarmas',
    eventos: 'has/eventos',
    estado: 'has/estado',
    calibracion: 'has/calibracion',
    perfil: 'has/perfil',
    equipo: 'has/equipo',
    registro: 'has/registro',
    actualizacion: 'has/actualizacion',
    cmd: 'has/cmd'
  };

  // rango: [min, max] considerado normal (valores de ejemplo, a calibrar).
  HAS.SENSORS = [
    { key: 'ph', name: 'pH', unit: '', decimals: 1, rango: [5.5, 6.5], principal: true },
    { key: 'ec', name: 'EC', unit: 'mS/cm', decimals: 2, rango: [1.4, 1.8], principal: true },
    { key: 't_agua', name: 'Temp. del agua', unit: '°C', decimals: 1, rango: [18, 24], principal: true },
    { key: 'nivel', name: 'Nivel del tanque', unit: '', decimals: 0, binario: true, principal: true },
    { key: 't_amb', name: 'Temp. ambiente', unit: '°C', decimals: 1, rango: [18, 28] },
    { key: 'hum', name: 'Humedad', unit: '%', decimals: 0, rango: [40, 75] },
    { key: 'luz', name: 'Luz', unit: 'klx', decimals: 1 },
    { key: 'flujo', name: 'Flujo', unit: 'L/min', decimals: 1 }
  ];

  HAS.LOADS = [
    { id: 'circ', name: 'Circulación', kind: '220 V · corriente + flujo', unit: 'A', decimals: 2 },
    { id: 'aire', name: 'Aire', kind: '220 V · corriente (CT)', unit: 'A', decimals: 2 },
    { id: 'luz', name: 'Grow light', kind: '220 V · CT + sensor de luz', unit: 'A', decimals: 2 },
    { id: 'nut_a', name: 'Nutriente A', kind: '12 V · INA219', unit: 'A', decimals: 2, dosificadora: true },
    { id: 'nut_b', name: 'Nutriente B', kind: '12 V · INA219', unit: 'A', decimals: 2, dosificadora: true },
    { id: 'ph_down', name: 'Corrector pH−', kind: '12 V · INA219', unit: 'A', decimals: 2, dosificadora: true },
    { id: 'fan', name: 'Ventilador', kind: '12 V · tacómetro', unit: 'rpm', decimals: 0 }
  ];

  HAS.LOAD_STATES = ['off', 'arrancando', 'on', 'falla'];
  HAS.MODES = ['auto', 'manual'];   // los que se pueden pedir
  HAS.DEVICE_MODES = ['auto', 'manual', 'calibracion', 'seguro'];

  HAS.SETTINGS_LIMITS = {
    ph_max: [4, 8],
    ec_min: [0.5, 3]
  };

  // Calibración: solo pH y EC. Cada patrón es un paso de captura.
  HAS.CALIBRATION = {
    ph: { name: 'pH', patrones: [7.00, 4.01], unit: '', rawUnit: 'mV' },
    ec: { name: 'EC', patrones: [1.413, 2.764], unit: 'mS/cm', rawUnit: 'mS/cm sin corregir', temp: [5, 40] }
  };
  HAS.CAL_PHASES = ['inactiva', 'medir', 'resultado', 'volver'];

  HAS.loadById = function (id) {
    return HAS.LOADS.find(function (l) { return l.id === id; });
  };

  // Devuelve el motivo por el que una carga no puede encenderse, o null.
  // La usan el simulador (decide) y la pantalla (solo para explicar).
  HAS.blockReason = function (id, loads, nivel, doses, calibrating) {
    var load = HAS.loadById(id);
    if (!load || !load.dosificadora) return null;
    if (calibrating) return 'Calibración en curso';
    if (loads.circ !== 'on') return 'Requiere circulación funcionando';
    if (nivel === 0) return 'Nivel del tanque bajo';
    if (doses && doses.hoy[id] >= doses.max[id]) return 'Límite diario de dosis alcanzado';
    return null;
  };
})(globalThis.HAS = globalThis.HAS || {});
