// parts/ui-sliders-lfo.js — setupLfoExtended y updateLfoExtendedState.
// Cargado antes de ui-sliders.js (facade). < 200 L.
function setupLfoExtended() {
    const btnMode = document.getElementById('btn-lfo-mode');
    const popover = document.getElementById('lfo-ext-popover');
    const btnClose = document.getElementById('btn-lfo-ext-close');
    const btnSyncOff = document.getElementById('btn-lfo-sync-off');
    const btnSyncOn = document.getElementById('btn-lfo-sync-on');
    const selectDiv = document.getElementById('select-lfo-division');
    const selectWave = document.getElementById('select-lfo-waveform');
    const btnReset = document.getElementById('btn-lfo-reset-vintage');
    const keySyncBtns = [
        document.getElementById('btn-lfo-keysync-voice'),
        document.getElementById('btn-lfo-keysync-beat'),
        document.getElementById('btn-lfo-keysync-free')
    ];
    const btnPolarBi = document.getElementById('btn-lfo-polar-bi');
    const btnPolarUni = document.getElementById('btn-lfo-polar-uni');
    if (!btnMode || !popover) return;
    if (btnMode.dataset.bound === 'true') return;
    btnMode.dataset.bound = 'true';
    const setPopoverOpen = (open) => {
        popover.classList.toggle('hidden', !open);
        const mod = popover.closest('.module');
        const row = popover.closest('.synth-row, .module-row, .panel-row');
        if (mod) mod.classList.toggle('lfo-ext-open', open);
        if (row) row.classList.toggle('lfo-ext-open', open);
    };
    btnMode.addEventListener('click', (e) => {
        e.stopPropagation();
        setPopoverOpen(popover.classList.contains('hidden'));
    });
    if (btnClose) {
        btnClose.addEventListener('click', (e) => {
            e.stopPropagation();
            setPopoverOpen(false);
        });
    }
    document.addEventListener('pointerdown', (e) => {
        if (!popover.classList.contains('hidden') && !popover.contains(e.target) && !btnMode.contains(e.target)) {
            setPopoverOpen(false);
        }
    });
    const setLfoParam = (paramId, val) => {
        paramValuesCache[paramId] = val;
        if (typeof juce !== 'undefined' && juce.setCalibrationParam) {
            juce.setCalibrationParam(paramId, val);
        }
        updateLfoExtendedState();
    };
    if (btnSyncOff) {
        btnSyncOff.addEventListener('click', (e) => {
            e.stopPropagation();
            setLfoParam('lfoTempoSync', 0.0);
            if (typeof updateLCD === 'function') updateLCD("LFO SYNC: OFF", true);
        });
    }
    if (btnSyncOn) {
        btnSyncOn.addEventListener('click', (e) => {
            e.stopPropagation();
            setLfoParam('lfoTempoSync', 1.0);
            const divTxt = selectDiv ? selectDiv.options[selectDiv.selectedIndex].text : "1/4";
            if (typeof updateLCD === 'function') updateLCD("LFO SYNC: " + divTxt, true);
        });
    }
    if (selectDiv) {
        selectDiv.addEventListener('change', (e) => {
            e.stopPropagation();
            const val = parseFloat(selectDiv.value);
            setLfoParam('lfoSyncDivision', val);
            if (typeof updateLCD === 'function') updateLCD("LFO DIV: " + selectDiv.options[selectDiv.selectedIndex].text, true);
        });
    }
    keySyncBtns.forEach(btn => {
        if (!btn) return;
        btn.addEventListener('click', (e) => {
            e.stopPropagation();
            const val = parseFloat(btn.getAttribute('data-val'));
            setLfoParam('lfoKeySyncMode', val);
            if (typeof updateLCD === 'function') updateLCD("LFO KEYSYNC: " + btn.innerText, true);
        });
    });
    if (selectWave) {
        selectWave.addEventListener('change', (e) => {
            e.stopPropagation();
            const val = parseFloat(selectWave.value);
            setLfoParam('lfoWaveform', val);
            if (typeof updateLCD === 'function') updateLCD("LFO SHAPE: " + selectWave.options[selectWave.selectedIndex].text, true);
        });
    }
    if (btnPolarBi) {
        btnPolarBi.addEventListener('click', (e) => {
            e.stopPropagation();
            setLfoParam('lfoBipolar', 1.0);
            if (typeof updateLCD === 'function') updateLCD("LFO: BIPOLAR", true);
        });
    }
    if (btnPolarUni) {
        btnPolarUni.addEventListener('click', (e) => {
            e.stopPropagation();
            setLfoParam('lfoBipolar', 0.0);
            if (typeof updateLCD === 'function') updateLCD("LFO: UNIPOLAR", true);
        });
    }
    if (btnReset) {
        btnReset.addEventListener('click', (e) => {
            e.stopPropagation();
            setLfoParam('lfoTempoSync', 0.0);
            setLfoParam('lfoSyncDivision', 7.0);
            setLfoParam('lfoKeySyncMode', 2.0);
            setLfoParam('lfoWaveform', 1.0);
            setLfoParam('lfoBipolar', 1.0);
            if (typeof updateLCD === 'function') updateLCD("LFO: VINTAGE 1:1", true);
            popover.classList.add('hidden');
        });
    }
    updateLfoExtendedState();
}

function updateLfoExtendedState() {
    const isSync = (paramValuesCache['lfoTempoSync'] || 0.0) > 0.5;
    const div = Math.round(paramValuesCache['lfoSyncDivision'] !== undefined ? paramValuesCache['lfoSyncDivision'] : 7.0);
    const keySync = Math.round(paramValuesCache['lfoKeySyncMode'] !== undefined ? paramValuesCache['lfoKeySyncMode'] : 2.0);
    const wave = Math.round(paramValuesCache['lfoWaveform'] !== undefined ? paramValuesCache['lfoWaveform'] : 1.0);
    const isBipolar = (paramValuesCache['lfoBipolar'] !== undefined ? paramValuesCache['lfoBipolar'] : 1.0) > 0.5;
    const isExtended = isSync || (keySync !== 2) || (wave !== 1) || (!isBipolar);
    const btnMode = document.getElementById('btn-lfo-mode');
    if (btnMode) { btnMode.classList.toggle('active', isExtended); }
    const btnSyncOff = document.getElementById('btn-lfo-sync-off');
    const btnSyncOn = document.getElementById('btn-lfo-sync-on');
    if (btnSyncOff) btnSyncOff.classList.toggle('active', !isSync);
    if (btnSyncOn) btnSyncOn.classList.toggle('active', isSync);
    const selectDiv = document.getElementById('select-lfo-division');
    if (selectDiv) {
        selectDiv.value = String(div);
        selectDiv.disabled = !isSync;
        selectDiv.style.opacity = isSync ? '1' : '0.4';
    }
    const keySyncBtns = [
        document.getElementById('btn-lfo-keysync-voice'),
        document.getElementById('btn-lfo-keysync-beat'),
        document.getElementById('btn-lfo-keysync-free')
    ];
    keySyncBtns.forEach(btn => {
        if (!btn) return;
        const bVal = parseInt(btn.getAttribute('data-val'));
        btn.classList.toggle('active', bVal === keySync);
    });
    const selectWave = document.getElementById('select-lfo-waveform');
    if (selectWave) { selectWave.value = String(wave); }
    const btnPolarBi = document.getElementById('btn-lfo-polar-bi');
    const btnPolarUni = document.getElementById('btn-lfo-polar-uni');
    if (btnPolarBi) btnPolarBi.classList.toggle('active', isBipolar);
    if (btnPolarUni) btnPolarUni.classList.toggle('active', !isBipolar);
}
