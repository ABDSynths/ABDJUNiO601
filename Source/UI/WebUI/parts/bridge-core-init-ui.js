// parts/bridge-core-init-ui.js — initApp: configuración de UI (sliders, botones, etc.).
// Cargado antes de bridge-core.js (facade). < 200 L.
function initAppSetupUI() {
    try {
        setupSliders();
        setupButtons();
        setupBender();
        setupKeyboard();
        setupMenus();
        setupOctaveButtons();
        if (typeof setupLfoExtended === 'function') setupLfoExtended();
    } catch (e) {
        console.error('[JUNiO] Error during UI setup:', e);
    }
}
