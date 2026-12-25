// WebUI/src/app/i18n/index.js — Capa i18n de JUNiO 601 sobre SHARED_EN / SHARED_ES.
// < 60 L.
import { createSynthI18n } from '@abdsynths/shared/i18n';
import { en } from './en.js';
import { es } from './es.js';

export const i18n = createSynthI18n({
  locales: { en, es },
  defaultLocale: 'es',
  storageKey: 'abdsynths.locale',
});

export const t = (key, params) => i18n.t(key, params);
export const getLocale = () => i18n.getLocale();
export const setLocale = (locale) => i18n.setLocale(locale);
export const getSupportedLocales = () => i18n.getSupportedLocales();
export const applyI18n = (root) => i18n.applyI18n(root);

export default { i18n, t, getLocale, setLocale, getSupportedLocales, applyI18n, en, es };
