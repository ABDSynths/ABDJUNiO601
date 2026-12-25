// WebUI/src/app/junoTheme.js — Controlador de tema JUNiO 601.
// < 80 L.
import { createThemeManager, THEME_FAMILIES } from '@abdsynths/shared/components';

export function createJunoThemeController(opts = {}) {
  const themeManager = createThemeManager({
    doc: typeof document !== 'undefined' ? document : undefined,
    defaultFamily: 'juno',
    familyStorageKey: 'abdsynths.themeFamily',
    schemeStorageKey: 'abdsynths.colorMode',
    ...opts,
  });

  return {
    themeManager,
    getFamily: () => themeManager.getFamily(),
    getFamilyMeta: () => themeManager.getFamilyMeta(),
    getScheme: () => themeManager.getRenderedScheme(),
    setScheme: (target) => themeManager.setScheme(target),
    toggleScheme: () => themeManager.toggleScheme(),
    setFamily: (keyOrId) => themeManager.setFamily(keyOrId),
    onChange: (cb) => themeManager.onChange(cb),
    apply: () => themeManager.apply(),
    destroy: () => themeManager.destroy(),
    THEME_FAMILIES,
    hasFullParity: THEME_FAMILIES.length === 11,
  };
}
