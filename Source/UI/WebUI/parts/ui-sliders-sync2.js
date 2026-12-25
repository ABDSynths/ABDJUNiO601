// parts/ui-sliders-sync2.js — syncUI parte 2: delay-specific updates.
// Cargado antes de ui-sliders.js (facade). < 200 L.
function syncUIDelayPart(id, val) {
// DELAY panel: sync h-slider handles & shared Re201Faceplate when parameters change
if (id.startsWith('delay')) {
    if (window.ABDJunoRe201Host && typeof window.ABDJunoRe201Host.syncParam === 'function') {
        window.ABDJunoRe201Host.syncParam(id, val);
    }
    const hUnit = document.querySelector(`.h-slider-unit[data-param="${id}"]`);
    if (hUnit) {
        const input = hUnit.querySelector('.h-slider-input');
        const handle = hUnit.querySelector('.h-slider-handle');
        if (input) {
            input.value = val;
            if (handle) {
                const pct = parseFloat(val) * 100;
                handle.style.left = Math.max(0, Math.min(pct, 88)) + 'px';
            }
        }
    }
    if (id === 'delaySetting') {
        const settingIdx = Math.round(val * 11);
        if (typeof setPresetKnobPosition === 'function') {
            setPresetKnobPosition(settingIdx);
        }
    }
    if (id === 'delaySyncEnabled') {
        ['delay-div-selector', 'delay-div-selector-tone', 'delay-div-selector-main'].forEach(selId => {
            const divSelector = document.getElementById(selId);
            if (divSelector) {
                divSelector.classList.toggle('hidden', val <= 0.5);
            }
        });
        const mainToggle = document.querySelector('.delay-sync-toggle-main');
        if (mainToggle) {
            mainToggle.style.backgroundPositionY = (val > 0.5) ? '0px' : '-56px';
            mainToggle.setAttribute('data-state', val > 0.5 ? "1" : "0");
            const led = mainToggle.querySelector('.switch-led');
            if (led) led.classList.toggle('active', val > 0.5);
        }
        const divVal = paramValuesCache['delaySyncDivision'] !== undefined ? paramValuesCache['delaySyncDivision'] : 0.25;
        const divIdx = Math.round(divVal * 8);
        if (typeof updateSyncIndicator === 'function') {
            updateSyncIndicator(val > 0.5, divIdx);
        }
        if (val > 0.5) {
            const bpm = typeof delaySyncBPM !== 'undefined' ? delaySyncBPM : 120;
            if (typeof updateLCD === 'function') {
                updateLCD('SYNC: ' + K_SYNC_DIV_NAMES[divIdx] + ' @ ' + bpm + ' BPM', true);
            }
        }
    }
    if (id === 'delayEnabled') {
        const toggle = document.querySelector('.delay-echo-cancel-toggle-main');
        if (toggle) {
            toggle.style.backgroundPositionY = (val > 0.5) ? '0px' : '-56px';
            toggle.setAttribute('data-state', val > 0.5 ? "1" : "0");
            const led = toggle.querySelector('.switch-led');
            if (led) led.classList.toggle('active', val > 0.5);
        }
        const panel = document.getElementById('panel-delay');
        const isEffectActive = val > 0.5;
        if (panel) {
            panel.classList.toggle('delay-stopped', !isEffectActive);
            panel.classList.toggle('delay-running', isEffectActive);
        }
        delayEffectActive = isEffectActive;
        if (typeof startPeakLedAnimation === 'function') {
            startPeakLedAnimation(isEffectActive);
        }
        if (!isEffectActive) {
            document.querySelectorAll('.delay-subpage').forEach(sp => { sp.classList.add('hidden'); });
            document.querySelectorAll('.delay-subpage-btn').forEach(btn => { btn.classList.remove('active'); });
            const svg = document.getElementById('tape-echo-visual');
            if (svg) svg.style.display = '';
            const below = document.getElementById('delay-controls-below');
            if (below) below.classList.add('hidden');
        }
    }
    if (id === 'delaySyncDivision') {
        const divIdx = Math.round(val * 8);
        document.querySelectorAll('.div-lbl').forEach(lbl => {
            const idx = parseInt(lbl.getAttribute('data-div'));
            lbl.classList.toggle('active', idx === divIdx);
        });
        const syncEnabled = paramValuesCache['delaySyncEnabled'] !== undefined ? paramValuesCache['delaySyncEnabled'] > 0.5 : false;
        if (typeof updateSyncIndicator === 'function') {
            updateSyncIndicator(syncEnabled, divIdx);
        }
        if (syncEnabled) {
            const bpm = typeof delaySyncBPM !== 'undefined' ? delaySyncBPM : 120;
            if (typeof updateLCD === 'function') {
                updateLCD('SYNC: ' + K_SYNC_DIV_NAMES[divIdx] + ' @ ' + bpm + ' BPM', true);
            }
        }
    }
    if (id === 'delayEnabled') {
        // delayEnabled is no longer used to control the ON/OFF of the delay panel.
        // The ECHO CANCEL switch (delayEchoCancel) controls whether the effect is active or bypassed.
        // This handler is kept for backward compatibility but has no effect on the panel state.
    }
}

if (id === 'calibrationProfile' || id === 'skinType') updateThemeAndSkins();
if (id.startsWith('model') || id === 'polyMode') updatePainterTapes();
if (id.startsWith('lfo')) updateLfoExtendedState();
}
