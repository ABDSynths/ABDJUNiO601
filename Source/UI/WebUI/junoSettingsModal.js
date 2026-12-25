// WebUI/src/app/junoSettingsModal.js — Modal de configuración global de JUNiO 601.
// < 90 L.
import { createGlobalSettingsModal } from '@abdsynths/shared/components';

export function createJunoSettingsModal(opts = {}) {
  return createGlobalSettingsModal({
    labels: {
      badge: 'Configuración',
      title: 'Configuración global',
      close: 'Cerrar',
      workDirLabel: 'Directorio de trabajo',
      workDirPlaceholder: 'Selecciona carpeta de presets/bancos...',
      browseBtn: 'Examinar',
      banksRootLabel: 'Carpeta de bancos del suite',
      banksRootPlaceholder: 'Predeterminada Documents/ABDSynths/Banks',
      banksRootPickBtn: 'Cambiar carpeta...',
      localeLabel: 'Idioma',
      schemeLabel: 'Apariencia',
      schemeDark: 'Oscuro',
      schemeLight: 'Claro',
      themeLabel: 'Familia de tema',
      engineLabel: 'Motor DSP',
      engineNative: 'Nativo',
      engineWasm: 'WebAssembly AudioWorklet',
      audioDeviceLabel: 'Dispositivo de salida de audio',
      audioDefaultTag: 'Predeterminado',
      sampleRateLabel: 'Frecuencia de muestreo',
      bufferSizeLabel: 'Tamaño de buffer',
      samplesUnit: 'samples',
      dawControlledNote: 'Salida de audio, frecuencia de muestreo y tamaño de buffer gestionados por el host DAW.',
      midiSection: 'Dispositivos MIDI',
      midiRefresh: 'Actualizar',
      midiInputs: 'Entradas',
      midiOutputs: 'Salidas',
      midiConnected: 'Activo',
      midiDisconnected: 'Inactivo',
      midiEmpty: 'No se detectaron dispositivos',
    },
    ...opts,
  });
}
