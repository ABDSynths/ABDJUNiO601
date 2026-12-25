// WebUI/src/app/junoBlockDrawer.js — Cajón de bloques JUNiO 601.
// < 110 L.
import { createBlockDrawer } from '@abdsynths/shared/components/unit-kit';

const junoBlocks = {
  dco: {
    id: 'dco',
    title: 'DCO',
    titleEs: 'DCO',
    basic: [
      { id: 'dcoWave', label: 'Wave', labelEs: 'Onda', type: 'select', choices: [{ value: 0, label: 'Saw' }, { value: 1, label: 'Square' }, { value: 2, label: 'Triangle' }, { value: 3, label: 'Sine' }] },
      { id: 'dcoRange', label: 'Range', labelEs: 'Rango', type: 'select', choices: [{ value: 0, label: '16' }, { value: 1, label: '8' }, { value: 2, label: '4' }] },
      { id: 'dcoTune', label: 'Tune', labelEs: 'Afinación', type: 'knob', min: -12, max: 12, defaultValue: 0 },
    ],
  },
  hpfVcf: {
    id: 'hpfVcf',
    title: 'HPF / VCF',
    titleEs: 'HPF / VCF',
    basic: [
      { id: 'hpfCutoff', label: 'HPF Cutoff', labelEs: 'HPF Corte', type: 'knob', min: 0, max: 127, defaultValue: 0 },
      { id: 'vcfCutoff', label: 'VCF Cutoff', labelEs: 'VCF Corte', type: 'knob', min: 0, max: 127, defaultValue: 0 },
      { id: 'vcfResonance', label: 'Resonance', labelEs: 'Resonancia', type: 'knob', min: 0, max: 127, defaultValue: 0 },
    ],
  },
  vcaEnv: {
    id: 'vcaEnv',
    title: 'VCA ENV',
    titleEs: 'VCA ENV',
    basic: [
      { id: 'ampLevel', label: 'Amp Level', labelEs: 'Nivel VCA', type: 'knob', min: 0, max: 127, defaultValue: 100 },
      { id: 'eg2Attack', label: 'EG2 Attack', labelEs: 'EG2 Ataque', type: 'knob', min: 0, max: 127, defaultValue: 0 },
      { id: 'eg2Decay', label: 'EG2 Decay', labelEs: 'EG2 Decaimiento', type: 'knob', min: 0, max: 127, defaultValue: 64 },
      { id: 'eg2Sustain', label: 'EG2 Sustain', labelEs: 'EG2 Sostenido', type: 'knob', min: 0, max: 127, defaultValue: 127 },
      { id: 'eg2Release', label: 'EG2 Release', labelEs: 'EG2 Liberación', type: 'knob', min: 0, max: 127, defaultValue: 20 },
    ],
  },
  lfoChorus: {
    id: 'lfoChorus',
    title: 'LFO / Chorus',
    titleEs: 'LFO / Coro',
    expanded: [
      { id: 'lfo1Wave', label: 'LFO1 Wave', labelEs: 'LFO1 Onda', type: 'select', choices: [{ value: 0, label: 'Saw' }, { value: 1, label: 'Square' }, { value: 2, label: 'Triangle' }, { value: 3, label: 'S&H' }] },
      { id: 'lfo1Freq', label: 'LFO1 Freq', labelEs: 'LFO1 Freq', type: 'knob', min: 0, max: 127, defaultValue: 30 },
      { id: 'modFxType', label: 'Mod FX Type', labelEs: 'Tipo Mod FX', type: 'select', choices: [{ value: 0, label: 'Chorus/Flanger' }, { value: 1, label: 'Ensemble' }, { value: 2, label: 'Phaser' }] },
      { id: 'modFxDepth', label: 'Mod FX Depth', labelEs: 'Profundidad Mod FX', type: 'knob', min: 0, max: 127, defaultValue: 64 },
    ],
  },
  arpTape: {
    id: 'arpTape',
    title: 'ARP / Tape',
    titleEs: 'ARP / Cinta',
    shared: [
      { id: 'arpOn', label: 'Arpeggiator', labelEs: 'Arpegiador', type: 'select', choices: [{ value: 0, label: 'OFF' }, { value: 1, label: 'ON' }] },
      { id: 'arpTempo', label: 'Tempo', labelEs: 'Tempo', type: 'knob', min: 20, max: 300, defaultValue: 120 },
      { id: 'arpResolution', label: 'Resolution', labelEs: 'Resolución', type: 'select', choices: [{ value: 0, label: '1/48' }, { value: 1, label: '1/32' }, { value: 2, label: '1/24' }, { value: 3, label: '1/16' }, { value: 4, label: '1/12' }, { value: 5, label: '1/8' }, { value: 6, label: '1/6' }, { value: 7, label: '1/4' }, { value: 8, label: '1/3' }, { value: 9, label: '1/2' }, { value: 10, label: '1/1' }] },
    ],
  },
};

export function createJunoBlockDrawer(opts = {}) {
  const drawer = createBlockDrawer({
    id: opts.id ?? 'juno-block-drawer',
    unitId: opts.unitId ?? 'juno_standalone',
    side: opts.side ?? 'right',
    bridge: opts.bridge ?? null,
    getLocale: opts.getLocale ?? (() => 'en'),
    getState: opts.getState ?? null,
    t: opts.t ?? null,
    labels: opts.labels ?? null,
    onParamChange: opts.onParamChange ?? null,
    onClose: opts.onClose ?? null,
  });

  const openBlock = (blockId, activeInstance) => {
    const spec = junoBlocks[blockId];
    if (!spec) throw new Error(`Unknown drawer block: ${blockId}`);
    drawer.openBlock(spec, { activeInstance: activeInstance ?? null });
  };

  return {
    openBlock,
    sync: drawer.sync,
    refresh: drawer.refresh,
    setLocale: drawer.setLocale,
    close: drawer.close,
    isOpen: drawer.isOpen,
    getCurrentBlock: drawer.getCurrentBlock,
    getDrawer: drawer.getDrawer,
    destroy: drawer.destroy,
  };
}
