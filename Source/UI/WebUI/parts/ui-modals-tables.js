// parts/ui-modals-tables.js — Handlers de tablas de calibración (tuneo, DAC, VCA, LFO, Sub).
// Cargado antes de ui-modals.js (facade). < 200 L.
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

const CUSTOM_TABLE_INFO = {
    dacHz:    { elementId: 'dac-table-info',       label: 'DAC Hz',        values: 4096, clearAction: 'clearCustomDacTable' },
    vcaGain:  { elementId: 'vca-table-info',       label: 'VCA gain',      values: 256,  clearAction: 'clearCustomVcaTable' },
    lfoSpeed: { elementId: 'lfo-speed-table-info', label: 'LFO speed',     values: 128,  clearAction: 'clearCustomLfoSpeedTable' },
    lfoRamp:  { elementId: 'lfo-ramp-table-info',  label: 'LFO ramp',      values: 8,    clearAction: 'clearCustomLfoRampTable' },
    subLevel: { elementId: 'sub-level-table-info', label: 'Sub-osc level', values: 11,   clearAction: 'clearCustomSubLevelTable' }
};

function listenTableImport(eventName, key) {
    const table = CUSTOM_TABLE_INFO[key];
    listenEvent(eventName, (ok) => {
        const el = document.getElementById(table.elementId);
        if (el) {
            el.innerText = ok ? ('Custom Table Loaded (' + table.values + ' values)')
                              : 'IMPORT FAILED - Check CSV format';
        }
        showNotification(ok ? (table.label + ' table imported.')
                            : (table.label + ' table import failed - check the CSV format.'),
                         ok ? 'success' : 'error');
    });
}

listenTableImport('onDacTableImport', 'dacHz');
listenTableImport('onVcaTableImport', 'vcaGain');
listenTableImport('onLfoSpeedTableImport', 'lfoSpeed');
listenTableImport('onLfoRampTableImport', 'lfoRamp');
listenTableImport('onSubLevelTableImport', 'subLevel');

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
