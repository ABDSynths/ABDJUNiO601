// ui-modals.js — Fachada de UI Modals & Settings.
// Solo el inicializador DOMContentLoaded; la lógica vive en parts/*.js (cargados antes).
document.addEventListener('DOMContentLoaded', () => {
    initUserSettingsSync();
    initLibraryPath();
});
