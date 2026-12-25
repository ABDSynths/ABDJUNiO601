// parts/bridge-core-model-visibility.js — updateModelVisibility (extraído de initApp).
// Cargado antes de bridge-core.js (facade). < 200 L.
const MODEL = Object.freeze({ SUPER_SIX: 0, J106: 1, J60: 2, J6: 3 });
const normalizeModelId = (value) => {
    const n = Number(Array.isArray(value) ? value[0] : value);
    return Number.isFinite(n) ? n : MODEL.SUPER_SIX;
};
function getModelSpecLabel(model) {
    const labels = { [MODEL.SUPER_SIX]: 'SUPER SIX HYBRID', [MODEL.J106]: 'JUNO-106', [MODEL.J60]: 'JUNO-60', [MODEL.J6]: 'JUNO-6' };
    return labels[model] || labels[MODEL.SUPER_SIX];
}
function updateModelVisibility(model) {
    model = normalizeModelId(model);
    const isSuperSix = (model === MODEL.SUPER_SIX);
    const isJ106 = (model === MODEL.J106);
    const isJ60 = (model === MODEL.J60);
    const isJ6 = (model === MODEL.J6);
    const isClassic = isJ60 || isJ6;
    const specEl = document.getElementById('active-model-spec');
    if (specEl) specEl.innerText = getModelSpecLabel(model);
    const dcoLfoPwm = document.getElementById('dco-lfo-pwm');
    const dcoMix = document.getElementById('dco-mix');
    if (dcoLfoPwm) dcoLfoPwm.classList.remove('hidden');
    if (dcoMix) dcoMix.classList.remove('hidden');
    const pwmSwitch = document.querySelector('.sw-unit[data-param="pwmMode"]');
    if (pwmSwitch) {
        pwmSwitch.setAttribute('data-pwm-stops', String(pwmRules.stops));
        const envLabel = pwmSwitch.querySelector('.sw-lbl.env');
        if (envLabel) envLabel.classList.toggle('hidden', !pwmRules.envAllowed);
        const cachedPwmMode = unwrapInitValue(paramValuesCache['pwmMode']);
        const pwmMode = (cachedPwmMode !== undefined) ? ((!pwmRules.envAllowed && cachedPwmMode > 0.75) ? 0.5 : cachedPwmMode) : 0.0;
        if (cachedPwmMode !== undefined && pwmMode !== cachedPwmMode) {
            paramValuesCache['pwmMode'] = pwmMode;
            if (typeof juce !== 'undefined' && juce.setParameter) { juce.setParameter('pwmMode', pwmMode); }
        }
        if (typeof syncUI === 'function') { syncUI('pwmMode', pwmMode); }
    }
    const chorusSection = document.getElementById('chorus');
    if (chorusSection) chorusSection.classList.remove('hidden');
    const vcfPolarity = document.getElementById('vcf-polarity');
    if (vcfPolarity) {
        vcfPolarity.classList.toggle('hidden', isClassic);
        const vcfCenterGroup = vcfPolarity.closest('.ctrl-group.center');
        if (vcfCenterGroup) vcfCenterGroup.classList.toggle('hidden', isClassic);
    }
    const vcaMode = document.getElementById('vca-mode');
    if (vcaMode) vcaMode.classList.toggle('hidden', isClassic);
    const vcaControls = document.querySelector('#vca .controls');
    if (vcaControls) vcaControls.style.justifyContent = isClassic ? 'center' : '';
    const numVoicesRow = document.getElementById('setting-numVoices-row');
    if (numVoicesRow) numVoicesRow.classList.toggle('hidden', !isSuperSix);
    const dcoSection = document.getElementById('dco');
    if (dcoSection) { dcoSection.querySelectorAll('.separator').forEach(sep => { sep.classList.remove('hidden'); }); }
    const headerPanel = document.getElementById('header-panel');
    if (headerPanel) {
        if (isJ6) { headerPanel.style.gridTemplateColumns = '230px 1fr'; } else { headerPanel.style.gridTemplateColumns = ''; }
    }
    const envModule = document.getElementById('env');
    if (envModule) envModule.style.borderRight = '';
    if (!isSuperSix && paramValuesCache['numVoices'] !== 6.0) {
        paramValuesCache['numVoices'] = 6.0;
        if (typeof juce !== 'undefined' && juce.setCalibrationParam) { juce.setCalibrationParam('numVoices', 6.0); }
    }
    if (!isSuperSix) {
        let targetProfile = 2;
        if (isJ60) targetProfile = 1;
        else if (isJ6) targetProfile = 0;
        if (paramValuesCache['calibrationProfile'] !== targetProfile) {
            paramValuesCache['calibrationProfile'] = targetProfile;
            if (typeof juce !== 'undefined' && juce.setCalibrationParam) { juce.setCalibrationParam('calibrationProfile', targetProfile); }
        }
    }
    if (isSuperSix) {
        const targetProfile = 3;
        const curProfile = paramValuesCache['calibrationProfile'] !== undefined ? Math.round(paramValuesCache['calibrationProfile']) : -1;
        if (curProfile !== targetProfile) {
            paramValuesCache['calibrationProfile'] = targetProfile;
            if (typeof juce !== 'undefined' && juce.setCalibrationParam) { juce.setCalibrationParam('calibrationProfile', targetProfile); }
        }
        const routingDefaults = { "modelDCO": 1.0, "modelHPF": 1.0, "modelVCF": 1.0, "modelADSR": 1.0, "modelChorus": 1.0, "modelArp": 0.5, "modelPoly": 1.0, "modelPorta": 1.0, "modelUnison": 1.0 };
        for (const [paramId, newVal] of Object.entries(routingDefaults)) {
            const cacheVal = paramValuesCache[paramId];
            if (cacheVal === undefined) {
                paramValuesCache[paramId] = newVal;
                if (typeof juce !== 'undefined' && juce.setParameter) { juce.setParameter(paramId, newVal); }
            }
        }
    }
    {
        const profileForDelay = paramValuesCache['calibrationProfile'] !== undefined ? Math.round(paramValuesCache['calibrationProfile']) : -1;
        const canShowDelay = isSuperSix && profileForDelay === 3;
        const delayTab = document.getElementById('tab-btn-delay');
        if (delayTab) delayTab.classList.toggle('hidden', !canShowDelay);
        const tabNavL = document.getElementById('tab-nav-left');
        const tabNavR = document.getElementById('tab-nav-right');
        if (tabNavL) tabNavL.classList.toggle('hidden', !canShowDelay);
        if (tabNavR) tabNavR.classList.toggle('hidden', !canShowDelay);
    }
    const arpTab = document.getElementById('tab-btn-arp');
    if (arpTab) arpTab.classList.toggle('hidden', isJ106);
    const routingTab = document.getElementById('tab-routing');
    if (routingTab) routingTab.classList.toggle('hidden', !isSuperSix);
    const showAllLabel = document.getElementById('calibration-show-all-label');
    if (showAllLabel) { showAllLabel.innerText = isSuperSix ? 'SHOW ALL (SUPER SIX MODE)' : 'SHOW ALL PARAMS'; }
    const navRow = document.getElementById('nav-row');
    if (navRow) navRow.classList.toggle('hidden', false);
    const sysexZone = document.getElementById('sysex-zone');
    if (sysexZone) sysexZone.classList.toggle('hidden', isJ6);
    const patchGrid = document.getElementById('patch-grid-container');
    if (patchGrid) patchGrid.classList.toggle('hidden', isJ6);
    const sevenSegDisplay = document.getElementById('seven-segment-display');
    if (sevenSegDisplay) sevenSegDisplay.classList.toggle('hidden', isJ6);
    const zoneLabel = document.querySelector('#top-left-display .zone-label');
    if (zoneLabel) zoneLabel.classList.toggle('hidden', isJ6);
    const protectZone = document.getElementById('protect-zone');
    if (protectZone) protectZone.classList.toggle('hidden', isJ6);
    const utilPresetBtns = ['util-manual', 'util-write', 'util-save', 'util-verify', 'util-load'];
    utilPresetBtns.forEach(id => { const el = document.getElementById(id); if (el) el.classList.toggle('hidden', isJ6); });
}

function unwrapInitValue(value) {
    return Array.isArray(value) ? value[0] : value;
}
