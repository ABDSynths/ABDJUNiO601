// parts/theme-delay-controls.js — initDelayControls, updateSyncIndicator, kPreset* arrays.
// Cargado antes de theme-manager.js (facade). < 200 L.
function initDelayControls() {
    const knobBody = document.getElementById('preset-knob-pointer') || document.getElementById('delay-preset-knob') || document.querySelector('.preset-knob-body');
    if (knobBody) {
        knobBody.addEventListener('click', function(e) {
            const pointer = document.getElementById('preset-knob-pointer');
            if (!pointer) return;
            const currentIdx = parseInt(pointer.getAttribute('data-idx') || '11');
            const dir = e.shiftKey ? -1 : 1;
            const nextIdx = ((currentIdx + dir) + 12) % 12;
            setPresetKnobPosition(nextIdx);
            callNative('setParameter', 'delaySetting', nextIdx / 11.0);
        });
        knobBody.addEventListener('contextmenu', function(e) {
            e.preventDefault();
            const pointer = document.getElementById('preset-knob-pointer');
            if (!pointer) return;
            const currentIdx = parseInt(pointer.getAttribute('data-idx') || '11');
            const nextIdx = ((currentIdx - 1) + 12) % 12;
            setPresetKnobPosition(nextIdx);
            callNative('setParameter', 'delaySetting', nextIdx / 11.0);
        });
    }
    setPresetKnobPosition(11);
    updateHeadHighlights(11);
    callNative('setParameter', 'delayEnabled', 1.0);
    document.querySelectorAll('.div-lbl').forEach(lbl => {
        lbl.addEventListener('click', function(e) {
            const divIdx = parseInt(this.getAttribute('data-div'));
            if (isNaN(divIdx)) return;
            document.querySelectorAll('.div-lbl').forEach(l => l.classList.remove('active'));
            this.classList.add('active');
            callNative('setParameter', 'delaySyncDivision', divIdx / 8.0);
            if (typeof updateLCD === 'function') {
                updateLCD('SYNC DIV: ' + K_SYNC_DIV_NAMES[divIdx], true);
            }
            const syncEl = document.getElementById('svg-sync-indicator');
            if (syncEl) syncEl.textContent = K_SYNC_DIV_NAMES[divIdx];
        });
    });
}

function updateSyncIndicator(enabled, divisionIdx) {
    const syncEl = document.getElementById('svg-sync-indicator');
    if (!syncEl) return;
    if (enabled && divisionIdx >= 0 && divisionIdx < K_SYNC_DIV_NAMES.length) {
        syncEl.textContent = K_SYNC_DIV_NAMES[divisionIdx];
        syncEl.classList.remove('svg-sync-hidden');
        syncEl.classList.add('svg-sync-visible');
    } else {
        syncEl.textContent = '';
        syncEl.classList.remove('svg-sync-visible');
        syncEl.classList.add('svg-sync-hidden');
    }
    const bpmEl = document.getElementById('svg-bpm-indicator');
    if (bpmEl) {
        if (enabled) {
            const bpm = typeof delaySyncBPM !== 'undefined' ? delaySyncBPM : 120;
            bpmEl.textContent = bpm + ' BPM';
            bpmEl.classList.remove('svg-bpm-hidden');
            bpmEl.classList.add('svg-bpm-visible');
        } else {
            bpmEl.textContent = '';
            bpmEl.classList.remove('svg-bpm-visible');
            bpmEl.classList.add('svg-bpm-hidden');
        }
    }
    if (typeof startPeakLedAnimation === 'function') {
        startPeakLedAnimation(delayEffectActive);
    }
}

const kPresetHeads = [
    [1,0,0],[0,1,0],[0,0,1],[1,1,0],[1,0,0],[0,1,0],[0,0,1],[1,1,0],[1,0,1],[0,1,1],[1,1,1],[0,0,0]
];
const kPresetSyncEnabled = [false,false,false,true,true,true,true,false,false,false,true,false];
const kPresetSyncDivision = [2,2,2,4,4,5,6,2,2,2,4,2];
const kPresetRepeatRate = [0.30,0.40,0.50,0.35,0.40,0.45,0.50,0.30,0.40,0.50,0.35,0.50];
const kPresetIntensity = [0.40,0.45,0.45,0.35,0.35,0.40,0.30,0.40,0.45,0.45,0.35,0.50];

function updateHeadHighlights(idx) {
    idx = ((idx % 12) + 12) % 12;
    const heads = kPresetHeads[idx];
    if (!heads) return;
    for (let h = 0; h < 3; ++h) {
        const headEl = document.getElementById('head-h' + (h + 1));
        if (!headEl) continue;
        headEl.classList.toggle('head-active', heads[h] === 1);
    }
}

function setPresetKnobPosition(idx) {
    idx = ((idx % 12) + 12) % 12;
    const pointer = document.getElementById('preset-knob-pointer');
    if (!pointer) return;
    const size = pointer.getBoundingClientRect().width || 100;
    const yOffset = -(idx * size);
    pointer.style.backgroundPositionY = yOffset + 'px';
    pointer.style.transform = 'none';
    pointer.setAttribute('data-idx', idx);
    const names = [
        'ECHO 1 (H1)','ECHO 2 (H2)','ECHO 3 (H3)','ECHO 1+2','ECHO 1+3','ECHO 2+3',
        'ECHO 1+2+3','ECHO+REV (H1)','ECHO+REV (H2)','ECHO+REV (H3)','ECHO+REV (H1+H2)','REV ONLY'
    ];
    if (typeof updateLCD === 'function') {
        updateLCD('DELAY: ' + names[idx], true);
    }
    updateHeadHighlights(idx);
    if (kPresetRepeatRate[idx] !== undefined) {
        callNative('setParameter', 'delayRepeatRate', kPresetRepeatRate[idx]);
    }
    if (kPresetIntensity[idx] !== undefined) {
        callNative('setParameter', 'delayIntensity', kPresetIntensity[idx]);
    }
    if (kPresetSyncEnabled[idx] !== undefined) {
        callNative('setParameter', 'delaySyncEnabled', kPresetSyncEnabled[idx] ? 1.0 : 0.0);
    }
    if (kPresetSyncDivision[idx] !== undefined) {
        callNative('setParameter', 'delaySyncDivision', kPresetSyncDivision[idx] / 8.0);
    }
    if (typeof updateSyncIndicator === 'function') {
        const isSync = kPresetSyncEnabled[idx] !== undefined ? kPresetSyncEnabled[idx] : false;
        const divIdx = kPresetSyncDivision[idx] !== undefined ? kPresetSyncDivision[idx] : 2;
        updateSyncIndicator(isSync, divIdx);
    }
    if (kPresetSyncEnabled[idx]) {
        const divIdx = kPresetSyncDivision[idx] !== undefined ? kPresetSyncDivision[idx] : 2;
        const bpm = typeof delaySyncBPM !== 'undefined' ? delaySyncBPM : 120;
        if (typeof updateLCD === 'function') {
            updateLCD('SYNC: ' + K_SYNC_DIV_NAMES[divIdx] + ' @ ' + bpm + ' BPM', true);
        }
    }
}
