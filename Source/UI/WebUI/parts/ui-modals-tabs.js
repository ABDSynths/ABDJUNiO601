// parts/ui-modals-tabs.js — Gestión de pestañas de configuración global y módulos de tuneo.
// Cargado antes de ui-modals.js (facade). < 200 L.
function lockFixedModelSelects() {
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
    if (typeof window.openAboutDialog === 'function') {
        window.openAboutDialog();
    }
}

function hideAbout() {
    if (typeof window.hideAbout === 'function' && window.hideAbout !== hideAbout) {
        window.hideAbout();
    }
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
    if (tabName === 'calibration') {
        document.querySelectorAll('.service-section').forEach(sec => {
            sec.style.display = 'block';
        });
        requestCustomTableState();
    }

    document.querySelectorAll('.tab-btn').forEach(btn => {
        const isActive = btn.innerText.toLowerCase() === tabName.toLowerCase();
        btn.classList.toggle('active', isActive);
    });

    document.querySelectorAll('.settings-content').forEach(section => {
        const sectionId = section.id;
        const isActive = sectionId === 'tab-' + tabName;
        section.classList.toggle('active', isActive);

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
