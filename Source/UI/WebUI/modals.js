// modals.js — Fachada de modales.
// Templates HTML divididos en parts/modals-*.js (cargados antes). < 200 L.
const MODAL_SETTINGS_COMBINED = MODAL_SETTINGS + MODAL_SETTINGS2 + MODAL_SETTINGS3;
(function() {
    var settings = document.getElementById('modal-globalSettings');
    if (settings) settings.innerHTML = MODAL_SETTINGS_COMBINED;
    var browser = document.getElementById('modal-browser');
    if (browser) browser.innerHTML = MODAL_BROWSER;
    var smartImport = document.getElementById('modal-smartImport');
    if (smartImport) smartImport.innerHTML = MODAL_SMART_IMPORT;
})();
