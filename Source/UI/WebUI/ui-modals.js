/**
 * ABD JUNiO 601 - UI Modals & Settings
 * Modal dialogs, settings tabs, save modal, notifications, library path management.
 */

// --- GLOBAL SETTINGS & TABS ---
function lockFixedModelSelects() {
    // F10: en un build de modelo fijo (106/60/6) el modelo no se elige; los
    // selects de modals.js quedan de solo lectura. En el Super Six (0) si se
    // cambian en caliente y se dejan como estan.
    if (typeof getCompiledTargetModel !== 'function') return;
    if (getCompiledTargetModel() === 0) return;
    document.querySelectorAll('#modal-globalSettings select[data-param^="model"]').forEach(sel => {
        sel.disabled = true;
        sel.title = 'Fijado por el build';
    });
}

function showGlobalSettings(tabName) {
    const el = document.getElementById('modal-globalSettings');
    if (el) {
        lockFixedModelSelects();
        el.style.display = 'flex';
        if (tabName) switchTab(tabName);
    }
}

function hideGlobalSettings() {
    const el = document.getElementById('modal-globalSettings');
    if (el) el.style.display = 'none';
}

function showAbout() {
    const el = document.getElementById('modal-about');
    if (el) el.style.display = 'flex';
}

function hideAbout() {
    const el = document.getElementById('modal-about');
    if (el) el.style.display = 'none';
}

function showBrowser() {
    const el = document.getElementById('modal-browser');
    if (el && window.PresetBrowser) {
        el.style.display = 'flex';
        window.PresetBrowser.init();
    }
}

function hideBrowser() {
    const el = document.getElementById('modal-browser');
    if (el) el.style.display = 'none';
}

function switchTab(tabName) {
    // Reset hidden sections if going to calibration
    if (tabName === 'calibration') {
        document.querySelectorAll('.service-section').forEach(sec => {
            sec.style.display = 'block';
        });
        // Solicitar el estado real de las tablas personalizadas al bridge
        // cuando se abre el panel de calibración, para que los badges reflejen
        // el estado actual (hasCustom*) en lugar de permanecer en 'Default Factory Table'.
        requestCustomTableState();
    }

    // 1. Update Buttons
    document.querySelectorAll('.tab-btn').forEach(btn => {
        const isActive = btn.innerText.toLowerCase() === tabName.toLowerCase();
        btn.classList.toggle('active', isActive);
    });

    // 2. Update Content Sections
    document.querySelectorAll('.settings-content').forEach(section => {
        const sectionId = section.id;
        const isActive = sectionId === 'tab-' + tabName;
        section.classList.toggle('active', isActive);

        // Trigger ServiceMode refresh if entering general, calibration or diagnostics
        if (isActive && (tabName === 'general' || tabName === 'calibration' || tabName === 'diagnostics')) {
            if (window.ServiceMode && typeof window.ServiceMode.init === 'function') {
                window.ServiceMode.init();
            }
        }
    });

    updateLCD("MODE: " + tabName.toUpperCase(), true);
}

function updatePref(el) {
    const id = el.getAttribute('data-param');
    let val = parseFloat(el.value);

    // Route through ServiceMode if it's a calibration/pref parameter
    if (window.ServiceMode && window.ServiceMode.params && window.ServiceMode.params.some(p => p.id === id)) {
        window.ServiceMode.updateParam(id, val);
        return;
    }

    let normalized = val;

    if (window.juce && typeof window.juce.setParameter === 'function') {
        window.juce.setParameter(id, parseFloat(normalized));
    } else {
        callNative("setParameter", id, parseFloat(normalized));
    }
    syncUI(id, parseFloat(normalized));
}

// --- TUNING TABLE CLICK HANDLERS ---
function handleTuningClick(type) {
    console.log("handleTuningClick:", type);
    const info = document.getElementById('tuning-info');
    if (type === 'load') {
        if (info) info.innerText = "OPENING FILE SELECTOR...";
        juce.menuAction('handleLoadTuning');
    } else {
        juce.menuAction('handleResetTuning');
        if (info) info.innerText = "RESETTING...";
    }
}

function handleDacTableClick(type) {
    const info = document.getElementById('dac-table-info');
    if (type === 'import') {
        if (info) info.innerText = "OPENING FILE SELECTOR...";
        juce.serviceAction({ action: 'importDacTable' });
    } else if (type === 'export') {
        if (info) info.innerText = "SAVING...";
        juce.serviceAction({ action: 'exportDacTable' });
    }
}

function handleVcaTableClick(type) {
    const info = document.getElementById('vca-table-info');
    if (type === 'import') {
        if (info) info.innerText = "OPENING FILE SELECTOR...";
        juce.serviceAction({ action: 'importVcaTable' });
    } else if (type === 'export') {
        if (info) info.innerText = "SAVING...";
        juce.serviceAction({ action: 'exportVcaTable' });
    }
}

function handleLfoSpeedTableClick(type) {
    const info = document.getElementById('lfo-speed-table-info');
    if (type === 'import') {
        if (info) info.innerText = "OPENING FILE SELECTOR...";
        juce.serviceAction({ action: 'importLfoSpeedTable' });
    } else if (type === 'export') {
        if (info) info.innerText = "SAVING...";
        juce.serviceAction({ action: 'exportLfoSpeedTable' });
    }
}

function handleLfoRampTableClick(type) {
    const info = document.getElementById('lfo-ramp-table-info');
    if (type === 'import') {
        if (info) info.innerText = "OPENING FILE SELECTOR...";
        juce.serviceAction({ action: 'importLfoRampTable' });
    } else if (type === 'export') {
        if (info) info.innerText = "SAVING...";
        juce.serviceAction({ action: 'exportLfoRampTable' });
    }
}

function handleSubLevelTableClick(type) {
    const info = document.getElementById('sub-level-table-info');
    if (type === 'import') {
        if (info) info.innerText = "OPENING FILE SELECTOR...";
        juce.serviceAction({ action: 'importSubLevelTable' });
    } else if (type === 'export') {
        if (info) info.innerText = "SAVING...";
        juce.serviceAction({ action: 'exportSubLevelTable' });
    }
}

// clearCustomTable(key) vive en el bloque CUSTOM TABLE STATUS de mas abajo: los
// botones CLEAR de modals.js lo llaman directo, sin pasar por los handlers de
// import/export.

// --- TABLE IMPORT LISTENERS ---
// El perfil completo responde con `onCalibrationImport` (codigo, tabla e
// indice) y cada tabla con `on*TableImport` (bool). Las dos respuestas dejan
// ademas un toast: un CSV rechazado no puede quedarse solo en el log.
function describeCalibrationImportFailure(data) {
    let text = 'Calibration import failed';
    if (data.code) text += ' (' + data.code + ')';
    if (data.table) text += ' [' + data.table + (data.index >= 0 ? '[' + data.index + ']' : '') + ']';
    if (data.message) text += ': ' + data.message;
    return text;
}

listenEvent('onCalibrationImport', (payload) => {
    const ok = !!(payload && payload.ok);
    showNotification(ok ? 'Calibration profile imported.'
                        : describeCalibrationImportFailure(payload || {}),
                     ok ? 'success' : 'error');
});

listenEvent('onTuningLoaded', (data) => {
    const info = document.getElementById('tuning-info');
    if (!info) return;
    if (data === 'reset' || (typeof data === 'string' && data === 'reset')) {
        info.innerText = 'Standard Tuning';
    } else if (data && typeof data === 'object') {
        info.innerText = data.ok ? ('Loaded: ' + data.name) : 'ERROR loading .scl';
    }
});

function listenTableImport(eventName, label, expectedValues, infoElementId) {
    listenEvent(eventName, (ok) => {
        const info = document.getElementById(infoElementId);
        if (info) {
            info.innerText = ok ? ('Custom Table Loaded (' + expectedValues + ' values)')
                                : 'IMPORT FAILED - Check CSV format';
        }
        showNotification(ok ? (label + ' table imported.')
                            : (label + ' table import failed - check the CSV format.'),
                         ok ? 'success' : 'error');
    });
}

listenTableImport('onDacTableImport', 'DAC Hz', 4096, 'dac-table-info');
listenTableImport('onVcaTableImport', 'VCA gain', 256, 'vca-table-info');
listenTableImport('onLfoSpeedTableImport', 'LFO speed', 128, 'lfo-speed-table-info');
listenTableImport('onLfoRampTableImport', 'LFO ramp', 8, 'lfo-ramp-table-info');
listenTableImport('onSubLevelTableImport', 'Sub-osc level', 11, 'sub-level-table-info');

// --- CUSTOM TABLE STATUS + CLEAR ---
// Las acciones clearCustom*Table del bridge ya existian (y estan probadas en
// CalibrationTablesTests) pero no tenian productor en la WebUI: importar un CSV
// no tenia vuelta a la tabla de fabrica sin editar el JSON a mano. Aqui se
// cablean con un boton por tabla y un badge de estado REAL: `hasCustom*` lo
// manda el bridge, porque una tabla importada sobrevive a reiniciar y la
// etiqueta fija de fabrica mentiria.
const CUSTOM_TABLE_INFO = {
    dacHz:    { elementId: 'dac-table-info',       label: 'DAC Hz',        values: 4096, clearAction: 'clearCustomDacTable' },
    vcaGain:  { elementId: 'vca-table-info',       label: 'VCA gain',      values: 256,  clearAction: 'clearCustomVcaTable' },
    lfoSpeed: { elementId: 'lfo-speed-table-info', label: 'LFO speed',     values: 128,  clearAction: 'clearCustomLfoSpeedTable' },
    lfoRamp:  { elementId: 'lfo-ramp-table-info',  label: 'LFO ramp',      values: 8,    clearAction: 'clearCustomLfoRampTable' },
    subLevel: { elementId: 'sub-level-table-info', label: 'Sub-osc level', values: 11,   clearAction: 'clearCustomSubLevelTable' }
};

function setCustomTableBadge(key, active) {
    const info = CUSTOM_TABLE_INFO[key];
    if (!info) return;
    const el = document.getElementById(info.elementId);
    if (!el) return;
    el.innerText = active ? ('Custom Table Active (' + info.values + ' values)')
                          : ('Default Factory Table (' + info.values + ' values)');
    el.style.color = active ? 'var(--juno-orange)' : '#888';
}

function clearCustomTable(key) {
    const info = CUSTOM_TABLE_INFO[key];
    if (!info || !window.juce || typeof juce.serviceAction !== 'function') return;
    if (!confirm('Clear the custom ' + info.label + ' table and use the factory table?')) return;
    const el = document.getElementById(info.elementId);
    if (el) el.innerText = 'CLEARING...';
    juce.serviceAction({ action: info.clearAction });
}

function requestCustomTableState() {
    if (!window.juce || typeof juce.serviceAction !== 'function') return;
    juce.serviceAction({ action: 'calibrationTableState' });
}

listenEvent('onCustomTableState', (payload) => {
    if (!payload) return;
    Object.keys(CUSTOM_TABLE_INFO).forEach(key => setCustomTableBadge(key, !!payload[key]));
});

listenEvent('onCustomTableCleared', (payload) => {
    const key = payload && payload.table;
    const info = CUSTOM_TABLE_INFO[key];
    setCustomTableBadge(key, false);
    showNotification((info ? info.label : key) + ' table cleared - factory table active.', 'success');
});

// --- SAVE MODAL ---
let pendingSaveSlot = -1;

function showSaveModal(bank, patch) {
    const slot = (bank - 1) * 8 + (patch - 1);
    pendingSaveSlot = slot;

    document.getElementById('save-target-display').innerText = `BANK ${bank} - PATCH ${patch}`;

    // Suggest name: "NEW " + lastPresetName
    const nameInput = document.getElementById('save-patch-name');
    nameInput.value = "NEW " + lastPresetName.substring(0, 12);

    // Set author from global settings
    document.getElementById('save-patch-author').value = globalUserName;

    document.getElementById('modal-savePatch').classList.add('active');
    nameInput.focus();
    nameInput.select();
}

function hideSaveModal() {
    document.getElementById('modal-savePatch').classList.remove('active');
    isWriteArmed = false;
    updateLCD(lastPresetName.toUpperCase().substring(0, 16));
}

function commitInternalSave() {
    const name = document.getElementById('save-patch-name').value || "NEW PATCH";
    const author = document.getElementById('save-patch-author').value || globalUserName;

    if (pendingSaveSlot >= 0) {
        callNative("menuAction", "writeToInternalSlot", pendingSaveSlot, name, author);

        // Visual feedback
        updateLCD("WRITTEN TO RAM");
        setTimeout(() => {
            updateLCD(name.toUpperCase().substring(0, 16));
            isWriteArmed = false;
        }, 1500);
    }

    document.getElementById('modal-savePatch').classList.remove('active');
}

// --- SETTINGS SYNC ---
function initUserSettingsSync() {
    // Fetch initial user name
    callNative("menuAction", "getUserName").then(name => {
        if (name) {
            globalUserName = name;
            const input = document.getElementById('setting-userName');
            if (input) input.value = name;
        }
    });

    const userNameInput = document.getElementById('setting-userName');
    if (userNameInput) {
        userNameInput.addEventListener('change', (e) => {
            globalUserName = e.target.value;
            callNative("menuAction", "setUserName", globalUserName);
        });
    }
}

// --- CALIBRATION RECOVERY BANNER ---
// `modals.js` pinta el banner y su boton; aqui se decide cuando se ve y que
// hace el boton (el bridge responde con onCalibrationRecoveredProfile).
function renderCalibrationRecoveryBanner(pending) {
    const banner = document.getElementById('calibration-recovery-banner');
    if (banner) banner.style.display = pending ? 'flex' : 'none';
}

function acceptRecoveredProfileFromUI() {
    if (!window.juce || typeof juce.serviceAction !== 'function') return;
    juce.serviceAction({ action: 'acceptRecoveredProfile' });
}

listenEvent('onCalibrationRecoveryStatus', (payload) => {
    const pending = !!(payload && payload.pending);
    renderCalibrationRecoveryBanner(pending);
    if (pending) {
        showNotification('Calibration profile unreadable: saving is paused. Accept it in CALIBRATION.', 'error');
    }
});

listenEvent('onCalibrationRecoveredProfile', (payload) => {
    const ok = !!(payload && payload.ok);
    renderCalibrationRecoveryBanner(!!(payload && payload.pending));
    showNotification(ok ? 'Recovered calibration profile saved.'
                        : 'Could not save the recovered calibration profile.',
                     ok ? 'success' : 'error');
});

// --- GLOBAL NOTIFICATIONS ---
function showNotification(message, type = 'success') {
    const toast = document.getElementById('notification-toast');
    const msg = document.getElementById('notification-message');
    if (!toast || !msg) return;

    msg.innerText = message;
    toast.className = `notification-toast active ${type}`;

    // Sin cancelar el temporizador anterior, un aviso de exito podia borrar
    // el de error que se acababa de mostrar.
    clearTimeout(window.__notificationTimer);
    window.__notificationTimer = setTimeout(() => {
        toast.className = 'notification-toast';
    }, 4000);
}

// --- LIBRARY PATH ---
function browseLibraryPath() {
    const currentPath = document.getElementById('setting-libraryPath')?.value || '';
    juce.chooseDirectory(currentPath || undefined).then(path => {
        if (path) {
            document.getElementById('setting-libraryPath').value = path;
            juce.setLibraryPath(path);
            updateLCD('LIBRARY PATH SET', true);
        }
    }).catch(() => {});
}

function initLibraryPath() {
    juce.getLibraryPath().then(path => {
        const input = document.getElementById('setting-libraryPath');
        if (input && path) input.value = path;
    }).catch(() => {});
}

// Initialize settings sync and library path on DOM ready
document.addEventListener('DOMContentLoaded', () => {
    initUserSettingsSync();
    initLibraryPath();
});

// --- REPAIR EASTER EGG SEQUENCE ---
let repairSequenceRunning = false;
function startRepairSequence() {
    if (repairSequenceRunning) return;
    repairSequenceRunning = true;

    // 1. Close About modal
    hideAbout();

    const app = document.getElementById('synth-app');
    const overlay = document.getElementById('repair-bg-overlay');
    const slide1 = document.getElementById('repair-bg-1');
    const slide2 = document.getElementById('repair-bg-2');
    const slide3 = document.getElementById('repair-bg-3');

    if (!app || !overlay || !slide1 || !slide2 || !slide3) {
        console.error("Repair overlay or app elements not found!");
        repairSequenceRunning = false;
        return;
    }

    // Disable all pointer events on the app to prevent control interaction
    app.style.pointerEvents = 'none';

    // Reset classes and slides
    app.classList.remove('repair-stage-0', 'repair-stage-1', 'repair-stage-2');
    slide1.classList.remove('visible');
    slide2.classList.remove('visible');
    slide3.classList.remove('visible');

    // T = 0s: Fade out chassis panels, show interior.jpg (Slide 1)
    app.classList.add('repair-stage-0');
    overlay.classList.add('active');
    slide1.classList.add('visible');

    // T = 2.5s: Fade out handles, LEDs, screens, keyboard, right buttons, show interior_2.jpg (Slide 2)
    setTimeout(() => {
        app.classList.add('repair-stage-1');
        slide1.classList.remove('visible');
        slide2.classList.add('visible');
    }, 2500);

    // T = 5.0s: Fade out sidebar buttons, show interior_3.jpg (Slide 3)
    setTimeout(() => {
        app.classList.add('repair-stage-2');
        slide2.classList.remove('visible');
        slide3.classList.add('visible');
    }, 5000);

    // T = 8.5s (Wait 3.5 seconds): Re-assemble sidebar buttons, show interior_2.jpg (Slide 2)
    setTimeout(() => {
        app.classList.remove('repair-stage-2');
        slide3.classList.remove('visible');
        slide2.classList.add('visible');
    }, 8500);

    // T = 11.0s: Re-assemble handles, LEDs, screens, keyboard, right buttons, show interior.jpg (Slide 1)
    setTimeout(() => {
        app.classList.remove('repair-stage-1');
        slide2.classList.remove('visible');
        slide1.classList.add('visible');
    }, 11000);

    // T = 13.5s: Re-assemble chassis panels, restore theme background, fade out overlay
    setTimeout(() => {
        app.classList.remove('repair-stage-0');
        slide1.classList.remove('visible');
        overlay.classList.remove('active');

        // T = 14.7s: Restore pointer events after everything has faded back in
        setTimeout(() => {
            app.style.pointerEvents = 'auto';
            repairSequenceRunning = false;
        }, 1200);

    }, 13500);
}
