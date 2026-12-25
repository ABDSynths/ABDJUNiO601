// WebUI/src/app/i18n/es.js — Diccionario propio de JUNiO 601 mezclado sobre SHARED_ES.
// < 60 L.
import { SHARED_ES, deepMergeLocales } from '@abdsynths/shared/i18n';

const junoEs = {
  'juno.title': 'JUNiO 601',
  'juno.dco': 'DCO',
  'juno.hpfVcf': 'HPF / VCF',
  'juno.vcaEnv': 'VCA ENV',
  'juno.lfoChorus': 'LFO / Coro',
  'juno.arpTape': 'ARP / Cinta',
  'juno.basic': 'Básico',
  'juno.expanded': 'Expandido',
  'juno.shared': 'Compartido',
  'juno.empty': 'Sin parámetros.',
};

export const es = deepMergeLocales(SHARED_ES, junoEs);
