// @vitest-environment jsdom
import { describe, it, expect, afterEach } from 'vitest';
import { i18n, t, getLocale, setLocale, getSupportedLocales } from '../Source/UI/WebUI/i18n/index.js';
import { createJunoThemeController } from '../Source/UI/WebUI/junoTheme.js';
import { createJunoNotices } from '../Source/UI/WebUI/junoNotices.js';
import { createJunoHistory } from '../Source/UI/WebUI/junoHistory.js';
import { createJunoSettingsModal } from '../Source/UI/WebUI/junoSettingsModal.js';
import { createJunoBlockDrawer } from '../Source/UI/WebUI/junoBlockDrawer.js';

afterEach(() => {
  if (typeof document !== 'undefined' && document.body) document.body.innerHTML = '';
});

describe('JUNiO 601 Phase 2 services', () => {
  it('i18n switches ES/EN', () => {
    const locales = getSupportedLocales();
    expect(locales).toContain('en');
    expect(locales).toContain('es');
    setLocale('en');
    expect(getLocale()).toBe('en');
    setLocale('es');
    expect(getLocale()).toBe('es');
    expect(typeof t('juno.title')).toBe('string');
  });

  it('theme exposes 11 light/dark families', () => {
    const theme = createJunoThemeController();
    expect(theme.THEME_FAMILIES.length).toBe(11);
    expect(theme.hasFullParity).toBe(true);
    expect(theme.getFamily()).toBe('juno');
    expect(typeof theme.getScheme()).toBe('string');
    theme.destroy();
  });

  it('notices push/dismiss', () => {
    const notices = createJunoNotices();
    notices.push({ severity: 'info', message: 'test notice' });
    expect(notices.list().length).toBeGreaterThan(0);
    const id = notices.list()[0].id;
    notices.dismiss(id);
    expect(notices.list().length).toBe(0);
    notices.destroy();
  });

  it('history undo/redo/compare', () => {
    const h = createJunoHistory();
    h.push({ a: 1 }, 'first');
    h.push({ a: 2 }, 'second');
    expect(h.getStatus().canUndo).toBe(true);
    const undone = h.undo();
    expect(undone.state.a).toBe(1);
    const redone = h.redo();
    expect(redone.state.a).toBe(2);
    h.captureCompareBaseline({ a: 9 });
    const toggled = h.toggleCompare({ a: 5 });
    expect(toggled.mode).toBe('B');
  });

  it('settingsModal open/destroy', () => {
    const m = createJunoSettingsModal();
    expect(typeof m.open).toBe('function');
    expect(typeof m.destroy).toBe('function');
    m.open();
    m.destroy();
  });

  it('blockDrawer LIFO/EN/EN/unknown rejection', () => {
    const d = createJunoBlockDrawer({ getLocale: () => 'en' });
    d.openBlock('dco');
    expect(d.isOpen()).toBe(true);
    expect(d.getCurrentBlock().id).toBe('dco');
    d.close();
    expect(d.isOpen()).toBe(false);
    expect(() => d.openBlock('nope')).toThrow();
    d.destroy();
  });
});
