// parts/bridge-core-globals.js — Globales, getBackend, JUNIO_PARAM_*, conversiones de parámetros.
// Cargado antes de bridge-core.js (facade). < 200 L.
let lastPresetName = "INITIAL PATCH";
let lcdTimer = null;
let promiseId = 0;
let octaveShift = 0;
let lastSysExHex = "";
let currentGroupGlobal = 0;
let currentBankGlobal = 1;
let currentPatchGlobal = 1;
let isWriteArmed = false;
let targetBank = 1;
let targetPatch = 1;
let memoryProtectActive = false;
let globalUserName = "ABD USER";
let currentProductName = "ABD JUNiO 601";
let currentTargetModel = 0;
let paramValuesCache = {};
let pwmRules = { stops: 3, envAllowed: true, inverted: true, defaultMode: 0 };
let delaySyncBPM = 120;
const K_SYNC_DIV_NAMES = ['1/1','1/2','1/4','1/4T','1/8','1/8T','1/16','1/16T','1/32'];
let sysexMirror = new Array(23).fill(0);
sysexMirror[0] = 0xF0; sysexMirror[1] = 0x41; sysexMirror[2] = 0x30;
sysexMirror[22] = 0xF7;
const eventListenersInternal = {};
window.onJuceEvent = (name, data) => {
    console.log(`[JS Bridge] Received Event: ${name}`, data);
    if (eventListenersInternal[name]) {
        eventListenersInternal[name].forEach(cb => cb(data));
    }
};
function getBackend() {
    if (window.__JUCE__ && window.__JUCE__.backend) return window.__JUCE__.backend;
    if (window.juce && typeof window.juce.addEventListener === 'function') return window.juce;
    if (window.__juce__) return window.__juce__;
    return window.juceBackend || null;
}
const JUNIO_PARAM_ALIASES = Object.freeze({
    subOscLevel: 'subOsc',
    hpfCutoff: 'hpfFreq',
    pwmAmount: 'pwm',
    noiseLevel: 'noise',
    masterVol: 'masterVolume'
});
const JUNIO_PARAM_RANGES = Object.freeze({
    dcoRange: [0, 2, true], pwmMode: [0, 2, true], hpfFreq: [0, 3, true],
    polyMode: [1, 3, true], bender: [-1, 1, false], tune: [-50, 50, false],
    midiChannel: [1, 16, true], benderRange: [1, 12, true], numVoices: [1, 16, true],
    chorusHiss: [0, 2, false], midiFunction: [0, 2, true],
    modelDCO: [0, 2, true], modelHPF: [0, 2, true], modelVCF: [0, 2, true],
    modelADSR: [0, 2, true], modelChorus: [0, 2, true], modelArp: [0, 2, true],
    modelPoly: [0, 2, true], modelPorta: [0, 2, true], modelUnison: [0, 2, true],
    arpMode: [0, 2, true], arpRange: [0, 2, true], arpDivision: [0, 8, true],
    delaySetting: [0, 11, true], delaySyncDivision: [0, 8, true], delayReverbType: [0, 2, true]
});
function canonicalParamId(id) {
    return JUNIO_PARAM_ALIASES[id] || id;
}
function normToPlainParamValue(id, normVal) {
    const cid = canonicalParamId(id);
    const v = Number(normVal);
    if (!Number.isFinite(v)) return 0;
    const spec = JUNIO_PARAM_RANGES[cid];
    if (!spec) return Math.max(0, Math.min(1, v));
    const [min, max, isDiscrete] = spec;
    const n = Math.max(0, Math.min(1, v));
    const plain = min + n * (max - min);
    return isDiscrete ? Math.round(plain) : plain;
}
function plainToNormParamValue(id, plainVal) {
    const cid = canonicalParamId(id);
    const v = Number(plainVal);
    if (!Number.isFinite(v)) return 0;
    const spec = JUNIO_PARAM_RANGES[cid];
    if (!spec) return Math.max(0, Math.min(1, v));
    const [min, max] = spec;
    if (max <= min) return 0;
    return Math.max(0, Math.min(1, (v - min) / (max - min)));
}
window.addEventListener('error', (ev) => {
    window.__ABD_BRIDGE__?.log?.(`[JS Error] ${ev.message} at ${ev.filename}:${ev.lineno}`);
});
window.addEventListener('unhandledrejection', (ev) => {
    const msg = ev.reason && ev.reason.message ? ev.reason.message : String(ev.reason);
    window.__ABD_BRIDGE__?.log?.(`[JS UnhandledRejection] ${msg}`);
});
