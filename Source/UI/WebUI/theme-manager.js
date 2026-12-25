// theme-manager.js — Fachada de Theme & Skin Manager.
// Las funciones viven en parts/theme-*.js (cargadas antes). < 200 L.
if (document.readyState === 'loading') {
    document.addEventListener('DOMContentLoaded', initDelayControls);
} else {
    initDelayControls();
}
