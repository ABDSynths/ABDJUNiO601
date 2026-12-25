// WebUI/src/app/i18n/en.js — Diccionario propio de JUNiO 601 mezclado sobre SHARED_EN.
// < 60 L.
import { SHARED_EN, deepMergeLocales } from '@abdsynths/shared/i18n';

const junoEn = {
  'juno.title': 'JUNiO 601',
  'juno.dco': 'DCO',
  'juno.hpfVcf': 'HPF / VCF',
  'juno.vcaEnv': 'VCA ENV',
  'juno.lfoChorus': 'LFO / Chorus',
  'juno.arpTape': 'ARP / Tape',
  'juno.basic': 'Basic',
  'juno.expanded': 'Expanded',
  'juno.shared': 'Shared',
  'juno.empty': 'No parameters.',
};

export const en = deepMergeLocales(SHARED_EN, junoEn);
