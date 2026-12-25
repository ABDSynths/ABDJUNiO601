// parts/service-detect.js — Detección de modo WASM y modelo compilado.
// Cargado antes de service.js (facade). < 200 L.
function isWasmStandaloneMode() {
    const backend = getBackend();
    if (!window.__JUCE__ && !window.juce && !window.__juce__) {
        if (backend && backend.getCalibrationParams && backend.serviceAction) {
            const gc = backend.getCalibrationParams;
            const sa = backend.serviceAction;
            if (gc && gc.toString().includes('Promise.resolve([])') && sa && sa.toString().includes('function () => {}')) {
                return true;
            }
        }
    }
    return false;
}

function getCompiledTargetModel() {
    const backend = getBackend();
    const initData = window.__JUCE__ ? window.__JUCE__.initialisationData :
                    (backend ? (backend.initialisationData || (typeof backend.getInitialisationData === 'function' ? backend.getInitialisationData() : null)) : null);
    if (initData && initData.targetModel !== undefined) {
        return parseInt(initData.targetModel);
    }
    return 0;
}
