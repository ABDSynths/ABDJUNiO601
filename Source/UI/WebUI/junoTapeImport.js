/**
 * ABDJUNiO601 — Source/UI/WebUI/junoTapeImport.js
 * Wires UI Tape (.WAV) picker & drag-drop to Native C++20 or WASM JunoTapeDecoder.
 * Strictly < 185 lines. 0 #hex/rgb/hsl literals.
 */

let fileInputEl = null;
let wasmModulePromise = null;
let lastWasmTapeReport = null;
let initialized = false;

function ensureNamesCountSpan() {
  const sec = document.getElementById('si-preset-names-section');
  const hdr = sec?.querySelector('.si-section-header');
  if (hdr && !document.getElementById('si-names-count')) {
    const span = document.createElement('span');
    span.id = 'si-names-count';
    span.className = 'junio-si-names-count';
    hdr.appendChild(span);
  }
}

function resetSmartImportModal(fileName) {
  ensureNamesCountSpan();
  const modal = document.getElementById('modal-smartImport');
  if (modal) modal.style.display = 'flex';
  const results = document.getElementById('si-results-section');
  if (results) results.style.display = 'none';
  const btn = document.getElementById('btn-si-import');
  if (btn) { btn.disabled = true; btn.textContent = 'ANALYZING...'; }
  const fnEl = document.getElementById('si-fileName');
  if (fnEl) fnEl.textContent = fileName || '';
  const log = document.getElementById('si-progress-log');
  if (log) log.replaceChildren();
  window.onJuceEvent?.('onSmartImportProgress', `=== FSK TAPE ANALYSIS: ${fileName} ===`);
}

function bytesToBase64(bytes) {
  let bin = '';
  const chunk = 0x8000;
  for (let i = 0; i < bytes.length; i += chunk) {
    bin += String.fromCharCode(...bytes.subarray(i, i + chunk));
  }
  return btoa(bin);
}

async function getWasmDecoderModule() {
  if (!wasmModulePromise) {
    const wasmUrl = new URL('./wasm/abdjunio601_wasm.js', window.location.href).href;
    const loader = new Function('u', 'return import(u)');
    wasmModulePromise = loader(wasmUrl).then((m) => m.default());
  }
  return wasmModulePromise;
}

function dcbBytesToPatchParams(bytes, isJuno60) {
  const sw1 = bytes[16] ?? 0;
  const sw2 = bytes[17] ?? 0;
  const dcoRange = (sw1 & 0x01) ? 0.0 : ((sw1 & 0x02) ? 0.5 : 1.0);
  const hpfFreq = (3 - ((sw2 >> 3) & 0x03)) / 3.0;
  return {
    lfoRate: (bytes[0] ?? 0) / 127, lfoDelay: (bytes[1] ?? 0) / 127, lfoToDCO: (bytes[2] ?? 0) / 127,
    pwm: isJuno60 && !(sw1 & 0x40) ? 0 : (bytes[3] ?? 0) / 127,
    noise: (bytes[4] ?? 0) / 127, vcfFreq: (bytes[5] ?? 0) / 127, resonance: (bytes[6] ?? 0) / 127,
    envAmount: (bytes[7] ?? 0) / 127, lfoToVCF: (bytes[8] ?? 0) / 127, kybdTracking: (bytes[9] ?? 0) / 127,
    vcaLevel: (bytes[10] ?? 0) / 127, attack: (bytes[11] ?? 0) / 127, decay: (bytes[12] ?? 0) / 127,
    sustain: (bytes[13] ?? 0) / 127, release: (bytes[14] ?? 0) / 127,
    subOsc: isJuno60 && !(sw1 & 0x20) ? 0 : (bytes[15] ?? 0) / 127,
    dcoRange, hpfFreq,
    pulseOn: (sw1 & (isJuno60 ? 0x10 : 0x08)) ? 1 : 0,
    sawOn: (sw1 & (isJuno60 ? 0x08 : 0x10)) ? 1 : 0,
    chorus1: !isJuno60 && !(sw1 & 0x20) && (sw1 & 0x40) ? 1 : 0,
    chorus2: !isJuno60 && !(sw1 & 0x20) && !(sw1 & 0x40) ? 1 : 0,
    pwmMode: (isJuno60 ? (sw1 & 0x80) : (sw2 & 0x01)) ? 0.5 : 0,
    vcfPolarity: (sw2 & 0x02) ? 1 : 0,
    vcaMode: (sw2 & (isJuno60 ? 0x01 : 0x04)) ? 1 : 0,
    masterVolume: 1.0,
  };
}

function installWasmConfirmHandler() {
  if (!window.juceBackend) return;
  window.juceBackend.confirmTapeImport = async (decoderIdx = 0) => {
    const report = lastWasmTapeReport;
    const cand = report?.decoderResults?.[decoderIdx] || report?.decoderResults?.[0];
    if (!report?.success || !cand?.patches?.length) {
      return { success: false, message: 'No decoded tape patches available.' };
    }
    const libs = window.allLibraries;
    if (!Array.isArray(libs) || !libs.length) {
      return { success: false, message: 'Bank library list not ready.' };
    }
    const targetIdx = libs.findIndex((l, i) => i >= 2 && /User Bank/i.test(l.name) && l.patches?.[0]?.name?.includes('INIT PATCH'));
    const libIdx = targetIdx >= 0 ? targetIdx : Math.min(2, libs.length - 1);
    const letter = String.fromCharCode(65 + libIdx);
    const stem = String(report.fileName || 'Tape').replace(/\.[^.]+$/, '');
    libs[libIdx].name = `${letter} - Tape (${stem})`;
    cand.patches.slice(0, 64).forEach((bytes, idx) => {
      const b = Math.floor(idx / 8) + 1;
      const pt = (idx % 8) + 1;
      const params = dcbBytesToPatchParams(bytes, Boolean(cand.isJuno60));
      libs[libIdx].patches[idx] = {
        name: `${letter}-${b}${pt} TAPE ${b}${pt}`,
        category: 'Tape Import',
        author: 'Cassette FSK',
        tags: cand.isJuno60 ? 'Juno-60' : 'Juno-106',
        favorite: false,
        data: params,
      };
    });
    window.juceBackend.loadPreset(libIdx * 64);
    window.PresetBrowser?.refresh?.();
    const res = { success: true, message: `Imported ${Math.min(64, cand.patches.length)} patches into ${libs[libIdx].name}.` };
    window.onJuceEvent?.('onImportResult', res);
    return res;
  };
}

export async function analyzeJunoTapeFile(file) {
  if (!file) return;
  resetSmartImportModal(file.name);
  try {
    const bytes = new Uint8Array(await file.arrayBuffer());
    const isNative = Boolean(window.__ABD_BRIDGE__?.isNative || window.__JUCE__?.backend);
    if (isNative && typeof window.callNative === 'function') {
      window.onJuceEvent?.('onSmartImportProgress', 'Sending WAV buffer to C++20 JunoTapeDecoder...');
      await window.callNative('analyzeTapeWavBase64', file.name, bytesToBase64(bytes));
      return;
    }

    window.onJuceEvent?.('onSmartImportProgress', 'Running C++20 WASM JunoTapeDecoder (340/1200 baud)...');
    const mod = await getWasmDecoderModule();
    const ptr = mod._malloc(bytes.length);
    mod.HEAPU8.set(bytes, ptr);
    let report = null;
    try {
      const jsonPtr = mod._wasm_decode_tape_wav(ptr, bytes.length);
      report = JSON.parse(mod.UTF8ToString(jsonPtr));
    } finally {
      mod._free(ptr);
    }
    report.fileName = file.name;
    lastWasmTapeReport = report;
    installWasmConfirmHandler();
    window.onJuceEvent?.('onSmartImportResult', report);
  } catch (err) {
    window.onJuceEvent?.('onSmartImportProgress', `ERROR: ${err?.message || 'Tape decode failed'}`);
  }
}

export function openJunoTapeImportPicker() {
  initJunoTapeImport();
  if (fileInputEl) {
    fileInputEl.value = '';
    fileInputEl.click();
  }
}

export function initJunoTapeImport() {
  if (initialized || typeof document === 'undefined') return;
  initialized = true;
  ensureNamesCountSpan();
  fileInputEl = document.createElement('input');
  fileInputEl.type = 'file';
  fileInputEl.accept = '.wav,audio/wav';
  fileInputEl.hidden = true;
  fileInputEl.addEventListener('change', (ev) => {
    const file = ev.target?.files?.[0];
    if (file) void analyzeJunoTapeFile(file);
  });
  document.body?.appendChild(fileInputEl);
  window.listenEvent?.('onRequestTapeFilePicker', () => openJunoTapeImportPicker());
  window.addEventListener('dragover', (ev) => {
    if (ev.dataTransfer?.types?.includes('Files')) ev.preventDefault();
  });
  window.addEventListener('drop', (ev) => {
    const file = Array.from(ev.dataTransfer?.files || []).find((f) => /\.wav$/i.test(f.name));
    if (file) { ev.preventDefault(); void analyzeJunoTapeFile(file); }
  });
}
