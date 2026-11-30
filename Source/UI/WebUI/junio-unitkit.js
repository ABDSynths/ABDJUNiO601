/**
 * ABDJUNiO601 — Source/UI/WebUI/junio-unitkit.js
 * Canonical ESM UnitKit entry point (skin: 'junio', juno/juno-light themes, vertical faders & LEDs).
 */

import '@abdsynths/shared/styles/tokens.css';
import '@abdsynths/shared/styles/themes/juno.css';
import '@abdsynths/shared/styles/components/skins-junio.css';
import '@abdsynths/shared/styles/components/unit-kit.css';

import {
  UnitBindingScope,
  createKitCard,
  mountKitFader,
  mountKitHardwareSwitch,
  mountKitSpecCell,
  registerUnitOverride,
} from '@abdsynths/shared/components/unit-kit';
import { EffectLEDButton, SevenSegmentDisplay } from '@abdsynths/shared/components';

export const JUNIO_UNIT_ID = 'junio_standalone';
export const JUNIO_THEME_PAIR = Object.freeze({ dark: 'juno', light: 'juno-light' });

registerUnitOverride(JUNIO_UNIT_ID, {
  skin: 'junio',
  showKnobValue: true,
  faderSizes: { sm: 88, md: 120, lg: 156 },
});

export function createJunioBridge(bridgeOverride = null) {
  return {
    setParam(key, val) {
      if (typeof bridgeOverride?.setParam === 'function') {
        bridgeOverride.setParam(key, val);
      } else if (typeof window !== 'undefined' && typeof window.sendParameterToBackend === 'function') {
        window.sendParameterToBackend(key, val);
      }
    },
    beginGesture() {},
    endGesture() {},
  };
}

export function mountJunioFader(host, scope, paramId, spec = {}, options = {}) {
  const { bridge: bridgeOverride, ...restOpts } = options;
  return mountKitFader(
    host,
    scope,
    createJunioBridge(bridgeOverride),
    { ...spec, id: paramId, orientation: 'vertical' },
    { unitId: JUNIO_UNIT_ID, orientation: 'vertical', ...restOpts },
  );
}

export function mountJunioLedButton(host, scope, paramId, spec = {}, options = {}) {
  const { bridge: bridgeOverride, ...restOpts } = options;
  return mountKitHardwareSwitch(
    host,
    scope,
    createJunioBridge(bridgeOverride),
    { ...spec, id: paramId, kind: 'led-button' },
    { unitId: JUNIO_UNIT_ID, variant: 'led-button', ...restOpts },
  );
}

export { EffectLEDButton, SevenSegmentDisplay, createKitCard, UnitBindingScope, mountKitSpecCell };

if (typeof window !== 'undefined') {
  window.ABDJunoUnitKit = {
    unitId: JUNIO_UNIT_ID,
    themePair: JUNIO_THEME_PAIR,
    mountJunioFader,
    mountJunioLedButton,
    mountKitSpecCell,
    createKitCard,
    UnitBindingScope,
    EffectLEDButton,
    SevenSegmentDisplay,
  };
}
