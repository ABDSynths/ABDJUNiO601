// parts/service-mode-actions.js — ServiceMode: updateParam, reset, changeCircuitModel, voice test, etc.
// Cargado antes de service.js (facade). < 200 L.
ServiceMode.updateParam = function(id, value) {
    const val = parseFloat(value);
    const p = this.params.find(x => x.id === id);
    const display = document.getElementById(`val-${id}`);
    if (p && display) {
        if (SERVICE_CHOICE_LABELS[id]) {
            display.innerText = SERVICE_CHOICE_LABELS[id][Math.round(val)] || val.toString();
        } else {
            display.innerText = val.toFixed(2) + (p.unit || '');
        }
    }
    const prevProfile = (id === 'calibrationProfile') ? (paramValuesCache['calibrationProfile'] !== undefined ? Math.round(paramValuesCache['calibrationProfile']) : 2) : null;
    if (p) p.currentValue = val;
    paramValuesCache[id] = val;
    if (id === 'skinType') {
        applySkinTheme(val);
        if (typeof updateThemeAndSkins === 'function') updateThemeAndSkins();
    }
    if (id === 'calibrationProfile') {
        const newProfile = Math.round(val);
        if (newProfile === 3) {
            this.softUpdateModelsAndSkin(prevProfile, newProfile);
        } else {
            this.hardResetToProfileDirect(newProfile);
        }
        const resetBtn = document.getElementById('reset-btn-calibrationProfile');
        if (resetBtn) {
            resetBtn.style.display = (newProfile === 3) ? '' : 'none';
        }
    }
    juce.setCalibrationParam(id, val);
};

ServiceMode.softUpdateModelsAndSkin = function(prevProfile, newProfile) {
    const prevDefaults = PROFILE_MODEL_DEFAULTS[prevProfile] || PROFILE_MODEL_DEFAULTS[2];
    const newDefaults = PROFILE_MODEL_DEFAULTS[newProfile] || PROFILE_MODEL_DEFAULTS[2];
    for (const [paramId, newVal] of Object.entries(newDefaults)) {
        const currentVal = paramValuesCache[paramId] !== undefined ? parseFloat(paramValuesCache[paramId]) : prevDefaults[paramId];
        const prevDefaultVal = prevDefaults[paramId];
        if (Math.abs(currentVal - prevDefaultVal) < 0.05) {
            paramValuesCache[paramId] = newVal;
            juce.setParameter(paramId, newVal);
            const selectEl = document.querySelector(`select[data-param="${paramId}"]`);
            if (selectEl) selectEl.value = newVal;
        }
    }
    let newSkinDefault = 0;
    if (newProfile === 0) newSkinDefault = 2;
    else if (newProfile === 1) newSkinDefault = 1;
    else if (newProfile === 2) {
        const currSkin = paramValuesCache['skinType'] !== undefined ? Math.round(paramValuesCache['skinType']) : 3;
        newSkinDefault = (currSkin === 3 || currSkin === 4) ? currSkin : 3;
    } else {
        newSkinDefault = 0;
    }
    const prevSkinDefault = prevProfile === 0 ? 2 : (prevProfile === 1 ? 1 : (prevProfile === 2 ? 3 : 0));
    const currentSkin = paramValuesCache['skinType'] !== undefined ? Math.round(paramValuesCache['skinType']) : prevSkinDefault;
    if (currentSkin === prevSkinDefault) {
        this.updateParam('skinType', newSkinDefault);
    }
    if (typeof updatePainterTapes === 'function') updatePainterTapes();
    if (typeof updateThemeAndSkins === 'function') updateThemeAndSkins();
    deactivatePerformanceTabs();
    this.renderCategory("GENERAL", "general-params-list");
};

ServiceMode.hardResetToProfileDirect = async function(val) {
    await juce.serviceAction({ action: 'hardResetToProfile', profile: val });
    await this.refreshParams();
    const newDefaults = PROFILE_MODEL_DEFAULTS[val];
    for (const [paramId, newVal] of Object.entries(newDefaults)) {
        paramValuesCache[paramId] = newVal;
        juce.setParameter(paramId, newVal);
        const selectEl = document.querySelector(`select[data-param="${paramId}"]`);
        if (selectEl) selectEl.value = newVal;
    }
    let targetSkin = 0;
    if (val === 0) targetSkin = 2;
    else if (val === 1) targetSkin = 1;
    else if (val === 2) {
        const currSkin = paramValuesCache['skinType'] !== undefined ? Math.round(paramValuesCache['skinType']) : 3;
        targetSkin = (currSkin === 3 || currSkin === 4) ? currSkin : 3;
    } else {
        targetSkin = 0;
    }
    this.params.forEach(p => { if (p.id === 'skinType') p.currentValue = targetSkin; });
    paramValuesCache['skinType'] = targetSkin;
    applySkinTheme(targetSkin);
    if (typeof updatePainterTapes === 'function') updatePainterTapes();
    if (typeof updateThemeAndSkins === 'function') updateThemeAndSkins();
    deactivatePerformanceTabs();
    this.renderCategory("GENERAL", "general-params-list");
    if (val !== 3) {
        const activeTab = document.querySelector('.tab-btn.active');
        if (activeTab && activeTab.innerText.toLowerCase() === 'routing') {
            if (typeof switchTab === 'function') switchTab('general');
        }
    }
};

ServiceMode.fullResetToProfile = async function() {
    const val = paramValuesCache['calibrationProfile'] !== undefined ? Math.round(paramValuesCache['calibrationProfile']) : 2;
    const profileName = val === 0 ? 'JUNO-6' : (val === 1 ? 'JUNO-60' : (val === 2 ? 'JUNO-106' : 'SUPER SIX'));
    if (confirm(`FORCE FULL RESET TO ${profileName} MODEL?\nThis will overwrite all manual settings, skin, routing, and calibrations to their exact factory defaults.`)) {
        await this.hardResetToProfileDirect(val);
        alert("FULL PROFILE RESET COMPLETED");
    }
};

ServiceMode.changeCircuitModel = function(paramId, value) {
    const val = parseFloat(value);
    paramValuesCache[paramId] = val;
    juce.setParameter(paramId, val);
    const displayVal = document.getElementById(`val-${paramId}`);
    if (displayVal) displayVal.innerText = CIRCUIT_MODEL_LABELS[paramId][val] || val.toString();
    const selectEl = document.querySelector(`select[data-param="${paramId}"]`);
    if (selectEl) selectEl.value = val;
    if (typeof updatePainterTapes === 'function') updatePainterTapes();
    this.renderParams();
};

ServiceMode.toggleVoiceTest = function(index) {
    const btns = document.querySelectorAll('.voice-test-btn');
    if (this.activeVoice === index) {
        this.activeVoice = -1;
        juce.serviceAction({ action: 'stopVoiceTest' });
        btns.forEach(b => b.classList.remove('active'));
    } else {
        this.activeVoice = index;
        juce.serviceAction({ action: 'testVoice', voice: index });
        btns.forEach(b => b.classList.remove('active'));
        const activeBtn = document.getElementById(`btn-voice-${index}`);
        if (activeBtn) activeBtn.classList.add('active');
    }
};

ServiceMode.startSweep = function() { juce.serviceAction({ action: 'sweepVCF' }); };
ServiceMode.startAutoTune = function() {
    if (confirm("START AUTOMATED VCF TUNING?\nThis requires Voice 1 solo and a reference tone. The process will take ~3 seconds.")) {
        juce.serviceAction({ action: 'autoTuneVCF' });
    }
};
ServiceMode.playTestScale = function() { juce.serviceAction({ action: 'playTestScale' }); };
ServiceMode.toggleRecord = function() { juce.serviceAction({ action: 'toggleRecord' }); };
ServiceMode.exportCalibration = function() { juce.serviceAction({ action: 'exportCalibration' }); };
ServiceMode.importCalibration = function() { juce.serviceAction({ action: 'importCalibration' }); };
ServiceMode.resetCalibration = async function() {
    if (confirm("Restore ALL calibration parameters to factory defaults?")) {
        await juce.serviceAction({ action: 'resetToFactory' });
        await this.refreshParams();
    }
};
ServiceMode.resetParam = async function(id) {
    await juce.serviceAction({ action: 'resetParam', id: id });
    await this.refreshParams();
};
ServiceMode.resetCategory = async function(cat) {
    if (confirm(`Reset all parameters in ${cat} to defaults?`)) {
        await juce.serviceAction({ action: 'resetCategory', category: cat });
        await this.refreshParams();
    }
};
