// parts/bridge-core-init-theme.js — initApp: inicialización de tema y cintas.
// Cargado antes de bridge-core.js (facade). < 200 L.
function initAppSetupTheme() {
    window.__updateModelVisibility = updateModelVisibility;
    try {
        if (window.ServiceMode && typeof window.ServiceMode.refreshParams === 'function') {
            window.ServiceMode.refreshParams().then(() => {
                updateThemeAndSkins();
                updatePainterTapes();
            });
        } else {
            updateThemeAndSkins();
            updatePainterTapes();
        }
    } catch (e) {
        console.error('[JUNiO] Error during theme/skin init:', e);
    }
    try {
        if (typeof switchPerformanceTab === 'function') {
            switchPerformanceTab('voltune');
        }
    } catch (e) {
        console.error('[JUNiO] Error initializing performance tab:', e);
    }
    console.log(`[DEBUG] initApp complete. targetModel=${currentTargetModel} calibrationProfile=${paramValuesCache['calibrationProfile']}`);
    callNative("uiReady");
    try {
        Promise.resolve(callNative("getSynthState")).then((state) => {
            if (!state) return;
            if (Array.isArray(state)) state = state[0];
            if (!state || typeof state !== 'object') return;
            const pwmMode = unwrapInitValue(state.pwmMode);
            if (pwmMode !== undefined && typeof syncUI === 'function') {
                syncUI('pwmMode', pwmMode);
            }
        }).catch(() => {});
    } catch (e) {
        console.warn('[JUNiO] No se pudo leer el estado inicial de PWM MODE:', e);
    }
}
