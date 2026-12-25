/**
 * ABDJUNiO601 — Source/UI/WebUI/junio-re201-host.js
 * Compact FX launcher in #panel-delay opening shared FxFaceplateModal (RE-201).
 * Strictly < 150 lines. 0 #hex/rgb literals.
 */

import '@abdsynths/shared/styles/components/modal-dialog.css';
import '@abdsynths/shared/styles/components/unit-kit.css';
import '@abdsynths/shared/styles/components/unit-kit-controls.css';
import '@abdsynths/shared/styles/components/skins-junio.css';
import '@abdsynths/shared/styles/components/widgets/junio-re201.css';
import '@abdsynths/shared/styles/components/fx-faceplates.css';
import './junio-re201-host.css';
import { FxFaceplateModal, getFxDescriptor } from '@abdsynths/shared/components/fx-faceplates';
import { RE201_MODES } from '@abdsynths/shared/components/FxFaceplates/faceplates/re201Config.js';
import { createJuno601Re201Bridge, toRe201Key } from '@abdsynths/shared/components/synth-engines';
import { UnitBindingScope, mountKitHardwareSwitch } from '@abdsynths/shared/components/unit-kit';

const toNorm = (k, v) => (k === 'delaySetting' ? Math.max(0, Math.min(11, Math.round(v))) / 11
  : k === 'delaySyncDivision' ? Math.max(0, Math.min(8, Math.round(v))) / 8
    : k === 'delayReverbType' ? Math.max(0, Math.min(2, Math.round(v))) / 2 : v);

const fromNorm = (k, v) => (k === 'delaySetting' ? Math.round(v * 11)
  : k === 'delaySyncDivision' ? Math.round(v * 8)
    : k === 'delayReverbType' ? Math.round(v * 2) : v);

function createStandaloneBridge(onLocalUpdate) {
  const send = (key, norm) => {
    if (window.paramValuesCache) window.paramValuesCache[key] = norm;
    if (typeof window.callNative === 'function') window.callNative('setParameter', key, norm);
    else if (typeof window.sendParameterToBackend === 'function') window.sendParameterToBackend(key, norm);
    onLocalUpdate?.(key, norm);
  };
  return {
    getParam(key) {
      const raw = (window.paramValuesCache || {})[key];
      return raw === undefined ? undefined : fromNorm(key, raw);
    },
    setParam(key, value) { send(key, toNorm(key, value)); },
    getState() {
      const out = {};
      for (const [k, v] of Object.entries(window.paramValuesCache || {})) {
        if (k.startsWith('delay')) out[k] = fromNorm(k, v);
      }
      if (typeof window.delaySyncBPM === 'number') out.bpm = window.delaySyncBPM;
      return out;
    },
    isBypassed() { return ((window.paramValuesCache || {}).delayEnabled ?? 1) <= 0.5; },
    setBypass(bypass) { send('delayEnabled', bypass ? 0 : 1); },
    getPresetIndex() { return fromNorm('delaySetting', (window.paramValuesCache || {}).delaySetting ?? 1); },
    loadPreset(idx) { send('delaySetting', toNorm('delaySetting', idx)); },
    beginGesture() {},
    endGesture() {},
  };
}

export function mountJunioRe201Host() {
  const mount = document.getElementById('junio-re201-mount');
  if (!mount || mount.dataset.mounted === '1') return null;
  mount.dataset.mounted = '1';

  const fxScope = new UnitBindingScope();
  let modeLabelEl = null;
  const updateModeLabel = () => {
    if (!modeLabelEl) return;
    const idx = fromNorm('delaySetting', (window.paramValuesCache || {}).delaySetting ?? 1);
    modeLabelEl.textContent = RE201_MODES[idx]?.label || '12: REVERB ONLY';
  };

  const rawBridge = createStandaloneBridge((k, norm) => {
    if (k === 'delayEnabled' || k === 'delayEchoCancel') fxScope.setParamVisual(k, norm);
    if (k === 'delaySetting') updateModeLabel();
  });

  const reBridge = {
    ...createJuno601Re201Bridge(rawBridge),
    getDescriptor: () => ({ ...getFxDescriptor('space_echo'), algoId: 'space_echo' }),
    isBypassed: () => rawBridge.isBypassed(),
    setBypass: (b) => rawBridge.setBypass(b),
    getPresetIndex: () => rawBridge.getPresetIndex(),
    loadPreset: (i) => rawBridge.loadPreset(i),
    getSampleRate: () => 48000,
  };

  const summary = document.createElement('div');
  summary.className = 'junio-fx-summary';
  summary.innerHTML = `<div class="junio-fx-title-row"><span class="junio-fx-title">SPACE ECHO</span><span class="junio-fx-badge">RE-201</span></div><div class="junio-fx-mode-label" id="junio-fx-mode-lbl"></div>`;
  modeLabelEl = summary.querySelector('#junio-fx-mode-lbl');

  const bar = document.createElement('div');
  bar.className = 'junio-re201-powerbar';
  const powerWrap = document.createElement('div');
  const cancelWrap = document.createElement('div');
  bar.append(powerWrap, cancelWrap);

  const openBtn = document.createElement('button');
  openBtn.type = 'button';
  openBtn.className = 'junio-fx-open-btn';
  openBtn.id = 'btn-open-junio-fx';
  openBtn.textContent = 'OPEN FX RACK';
  mount.append(summary, bar, openBtn);

  mountKitHardwareSwitch(powerWrap, fxScope, rawBridge, {
    key: 'delayEnabled', label: 'POWER', defaultValue: 1, kind: 'led-button',
  }, { unitId: 'junio_standalone', onParamInput: (k, v) => rawBridge.setParam(k, v) });

  mountKitHardwareSwitch(cancelWrap, fxScope, rawBridge, {
    key: 'delayEchoCancel', label: 'NO ECHO', defaultValue: 0, kind: 'led-button',
  }, { unitId: 'junio_standalone', onParamInput: (k, v) => rawBridge.setParam(k, v) });

  const fxModal = new FxFaceplateModal({
    unitId: 'junio_standalone',
    skin: 'junio',
    getSampleRate: () => 48000,
  });
  openBtn.addEventListener('click', () => fxModal.open(0, 'space_echo', 'RE-201 Space Echo', reBridge));
  updateModeLabel();

  const api = {
    fxModal,
    openFxModal: () => fxModal.open(0, 'space_echo', 'RE-201 Space Echo', reBridge),
    syncParam(id, normVal) {
      const val = fromNorm(id, normVal);
      if (id === 'delayEnabled' || id === 'delayEchoCancel') fxScope.setParamVisual(id, val);
      if (id === 'delaySetting') updateModeLabel();
      const reKey = toRe201Key(id);
      if (reKey && fxModal.isOpen()) fxModal.activeInstance?.setParamVisual?.(reKey, reKey === 'revType' ? val / 2 : val);
    },
  };
  window.ABDJunoRe201Host = api;
  return api;
}

if (typeof document !== 'undefined') {
  if (document.readyState === 'loading') document.addEventListener('DOMContentLoaded', mountJunioRe201Host);
  else mountJunioRe201Host();
}
