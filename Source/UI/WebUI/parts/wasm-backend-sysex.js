// parts/wasm-backend-sysex.js — SysEx mirror y funciones de envío.
// Cargado antes de wasm-backend.js (facade). < 200 L.
const wasmSysexMirror = new Array(23).fill(0);
wasmSysexMirror[0] = 0xF0; wasmSysexMirror[1] = 0x41; wasmSysexMirror[2] = 0x30;
wasmSysexMirror[3] = 0x00; wasmSysexMirror[22] = 0xF7;

const paramToSysexByte = {
    'lfoRate': 4, 'lfoDelay': 5, 'dcoRange': 6, 'pwmAmount': 7, 'pwmMode': 8,
    'lfoToDCO': 9, 'vcfFreq': 10, 'resonance': 11, 'envAmount': 12,
    'vcfPolarity': 13, 'lfoToVCF': 14, 'kybdTracking': 15, 'vcaLevel': 16,
    'attack': 17, 'decay': 18, 'sustain': 19, 'release': 20, 'chorus1': 21
};

function sendSysExDump() {
    Object.keys(paramToSysexByte).forEach(pId => {
        const bIdx = paramToSysexByte[pId];
        const val = state.parameterCache[pId] !== undefined ? state.parameterCache[pId] : 0;
        wasmSysexMirror[bIdx] = Math.floor(val * 127);
    });
    const hexStr = wasmSysexMirror.map(b => b.toString(16).toUpperCase().padStart(2, '0')).join(' ');
    if (typeof window.onJuceEvent === 'function') {
        window.onJuceEvent('onSysExUpdate', hexStr);
    }
}

function emitSysExParamChange(id, val) {
    const byteIdx = paramToSysexByte[id];
    const intVal = Math.floor(Math.max(0, Math.min(1, val)) * 127);
    if (byteIdx !== undefined) {
        wasmSysexMirror[byteIdx] = intVal;
        const pIdHex = (byteIdx - 4).toString(16).toUpperCase().padStart(2, '0');
        const pValHex = intVal.toString(16).toUpperCase().padStart(2, '0');
        const singleHex = `F0 41 32 00 ${pIdHex} ${pValHex} F7`;
        if (typeof window.onJuceEvent === 'function') {
            window.onJuceEvent('onSysExUpdate', singleHex);
        }
    } else {
        sendSysExDump();
    }
}
