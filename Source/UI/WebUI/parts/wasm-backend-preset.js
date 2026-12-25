// parts/wasm-backend-preset.js — applyPresetParameters, setModel, loadPreset family.
// Cargado antes de wasm-backend.js (facade). < 200 L.
function applyPresetParameters(paramObj) {
    const normalized = { ...paramObj };
    if (normalized.pwmMode !== undefined) {
        normalized.pwmMode = clampPwmModeForModel(normalized.pwmMode);
    }
    Object.assign(state.parameterCache, normalized);
    if (state.workletNode) {
        state.workletNode.port.postMessage({ type: 'set_params', params: state.parameterCache });
    }
    if (typeof window.onJuceEvent === 'function') {
        window.onJuceEvent('parameterSetUpdate', normalized);
    }
    sendSysExDump();
}

function setModel(modelId) {
    state.currentModel = modelId;
    if (state.workletNode) {
        state.workletNode.port.postMessage({ type: 'set_model', model: modelId });
    }
    if (typeof window.onJuceEvent === 'function') {
        window.onJuceEvent('onProductNameUpdate', { name: 'ABD JUNiO', targetModel: modelId });
    }
}

function loadPreset(idx) {
    state.currentPresetIndex = idx;
    state.currentLibIndex = Math.floor(idx / 64) % 26;
    const rem = idx % 64;
    state.currentBank = Math.floor(rem / 8) + 1;
    state.currentPatch = (rem % 8) + 1;

    const lib = allLibraries[state.currentLibIndex];
    const patchObj = (lib && lib.patches) ? lib.patches[rem] : null;
    const patchName = patchObj ? patchObj.name : `PATCH ${idx + 1}`;

    if (typeof window.onJuceEvent === 'function') {
        window.onJuceEvent('onBankPatchUpdate', { group: state.currentLibIndex, bank: state.currentBank, patch: state.currentPatch });
        window.onJuceEvent('onLCDUpdate', 'P: ' + (idx + 1) + ' ' + patchName);
    }

    if (patchObj && patchObj.data) {
        applyPresetParameters(patchObj.data);
    } else {
        sendSysExDump();
    }
}

function loadLibraryPreset(libIdx, prstIdx) {
    window.juceBackend.loadPreset(libIdx * 64 + prstIdx);
}

function selectLibrary(idx) {
    state.currentLibIndex = idx % 26;
    window.juceBackend.loadPreset(state.currentLibIndex * 64);
}
