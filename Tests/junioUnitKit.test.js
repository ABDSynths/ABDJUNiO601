// @vitest-environment jsdom
import { afterEach, describe, expect, it, vi } from 'vitest';
import { getUnitOverride } from '@abdsynths/shared/components/unit-kit';
import {
  JUNIO_THEME_PAIR,
  JUNIO_UNIT_ID,
  SevenSegmentDisplay,
  UnitBindingScope,
  mountJunioFader,
  mountJunioLedButton,
} from '../Source/UI/WebUI/junio-unitkit.js';

afterEach(() => {
  document.body.innerHTML = '';
});

describe('ABDJUNiO601 UnitKit integration', () => {
  it('registers junio_standalone override with junio skin and juno theme pair', () => {
    const ov = getUnitOverride(JUNIO_UNIT_ID);
    expect(JUNIO_UNIT_ID).toBe('junio_standalone');
    expect(ov?.skin).toBe('junio');
    expect(JUNIO_THEME_PAIR).toEqual({ dark: 'juno', light: 'juno-light' });
  });

  it('mounts vertical Junio fader, LED button, and SevenSegmentDisplay bound to bridge', () => {
    const host = document.createElement('div');
    document.body.appendChild(host);
    const scope = new UnitBindingScope();
    const setParam = vi.fn();

    const fader = mountJunioFader(
      host,
      scope,
      'vcf_freq',
      { label: 'VCF FREQ', min: 0, max: 127, intStep: true, defaultValue: 64 },
      { bridge: { setParam } },
    );
    expect(fader.cell.dataset.paramId).toBe('vcf_freq');
    expect(fader.cell.classList.contains('abd-kit-cell--fader')).toBe(true);
    scope.setParamVisual('vcf_freq', 99);
    expect(fader.valEl?.textContent).toBe('99');
    fader.control.options.onChange?.(1);
    expect(setParam).toHaveBeenCalledWith('vcf_freq', 127);

    const led = mountJunioLedButton(
      host,
      scope,
      'chorus_1',
      { label: 'CHORUS I', defaultValue: 0 },
      { bridge: { setParam } },
    );
    led.cell.querySelector('button')?.dispatchEvent(new Event('pointerdown', { bubbles: true, cancelable: true }));
    expect(setParam).toHaveBeenCalledWith('chorus_1', 1);

    const seg = new SevenSegmentDisplay(host, { digits: 3, value: '042' });
    expect(host.querySelector('.abd-seven-seg')?.textContent).toBe('042');
    seg.setValue('106');
    expect(host.querySelector('.abd-seven-seg')?.textContent).toBe('106');
    seg.destroy();
    scope.destroy();
  });
});
