// parts/ui-sliders-setup.js — setupSliders, updateOctaveLEDs, setupOctaveButtons, getPwmModeStops.
// Cargado antes de ui-sliders.js (facade). < 200 L.
function setupSliders() {
    document.querySelectorAll('.v-slider, .v-slider-mini, .b-track').forEach(container => {
        const pod = container.closest('[data-param]');
        if (!pod) return;
        const paramID = pod.getAttribute('data-param');
        const move = (e) => {
            const rect = container.getBoundingClientRect();
            let val = 1.0 - (e.clientY - rect.top) / rect.height;
            val = Math.max(0, Math.min(1, val));
            let hpfFine = null;
            if (paramID === 'hpfFreq') {
                const isJ6 = (typeof getCompiledTargetModel === 'function') && getCompiledTargetModel() === 3;
                if (isJ6) {
                    const steps = val * 3;
                    const pos = Math.min(3, Math.floor(steps));
                    hpfFine = Math.max(0, Math.min(1, steps - pos));
                    val = pos / 3;
                } else {
                    val = Math.round(val * 3) / 3;
                }
            }
            if (paramID === 'dcoRange') val = Math.round(val * 2) / 2;
            syncUI(paramID, val);
            callNative("setParameter", paramID, val);
            if (hpfFine !== null) callNative("setParameter", "hpfFreqFine", hpfFine);
            let displayVal = val.toFixed(2);
            if (paramID === 'hpfFreq') displayVal = hpfFine !== null ? (val * 3 + hpfFine).toFixed(2) : Math.round(val * 3);
            updateLCD(paramID.toUpperCase() + ": " + displayVal, true);
        };
        container.addEventListener('pointerdown', (e) => {
            e.preventDefault();
            container.setPointerCapture(e.pointerId);
            callNative("beginGesture", paramID);
            move(e);
            const onMove = (ev) => move(ev);
            const onUp = () => {
                container.removeEventListener('pointermove', onMove);
                container.removeEventListener('pointerup', onUp);
                callNative("endGesture", paramID);
            };
            container.addEventListener('pointermove', onMove);
            container.addEventListener('pointerup', onUp);
        });
    });
    document.querySelectorAll('.knob-ring, .reverb-filmstrip-knob, .preset-filmstrip-knob').forEach(ring => {
        const pod = ring.closest('[data-param]');
        if (!pod) return;
        const paramID = pod.getAttribute('data-param');
        let startY = 0;
        let startVal = 0;
        ring.addEventListener('pointerdown', (e) => {
            e.preventDefault();
            ring.setPointerCapture(e.pointerId);
            startY = e.clientY;
            callNative("beginGesture", paramID);
            startVal = paramValuesCache[paramID] !== undefined ? paramValuesCache[paramID] : 0.5;
            const onMove = (ev) => {
                const deltaY = startY - ev.clientY;
                const isDiscrete = (paramID === 'arpMode' || paramID === 'arpRange' || paramID === 'delayReverbType');
                const isPresetSelect = (paramID === 'delaySetting');
                const divisor = (paramID === 'tune') ? 3000 : (paramID === 'delayReverbType' ? 80 : ((isDiscrete || isPresetSelect) ? 150 : 500));
                let val = startVal + (deltaY / divisor);
                val = Math.max(0, Math.min(1, val));
                if (isDiscrete) val = Math.round(val * 2) / 2;
                else if (isPresetSelect) val = Math.round(val * 11) / 11;
                syncUI(paramID, val);
                callNative("setParameter", paramID, val);
                let displayVal = val.toFixed(2);
                if (paramID === 'tune') displayVal = ((val * 100) - 50).toFixed(1);
                else if (paramID === 'delayReverbType') {
                    const typeIdx = Math.round(val * 2);
                    displayVal = typeIdx === 0 ? "SPRING" : (typeIdx === 1 ? "DARK" : "HYBRID");
                }
                let label = paramID.toUpperCase();
                if (paramID === 'delayReverbType') label = 'REV TYPE';
                else if (paramID === 'delayWowFlutter') label = 'WOW/FLUTE';
                else if (paramID === 'delayReverbDecay') label = 'REV DECAY';
                else if (paramID === 'delayEchoIsolator') label = 'ECHO ISOLATOR';
                updateLCD(label + ": " + displayVal, true);
            };
            const onUp = () => {
                ring.removeEventListener('pointermove', onMove);
                ring.removeEventListener('pointerup', onUp);
                callNative("endGesture", paramID);
            };
            ring.addEventListener('pointermove', onMove);
            ring.addEventListener('pointerup', onUp);
        });
    });
    document.querySelectorAll('.knob-tick-lbl').forEach(lbl => {
        lbl.style.cursor = 'pointer';
        lbl.addEventListener('pointerdown', (e) => {
            e.preventDefault();
            e.stopPropagation();
            const wrapper = lbl.closest('.knob-tick-wrapper[data-param]');
            if (!wrapper) return;
            const paramID = wrapper.getAttribute('data-param');
            let val = 0.0;
            if (lbl.classList.contains('pos-center')) val = 0.5;
            else if (lbl.classList.contains('pos-right')) val = 1.0;
            syncUI(paramID, val);
            callNative("setParameter", paramID, val);
            const displayNames = {
                'arpMode': { 0.0: 'UP', 0.5: 'DN', 1.0: 'U/D' },
                'arpRange': { 0.0: '1 OCT', 0.5: '2 OCT', 1.0: '3 OCT' }
            };
            const labelStr = displayNames[paramID] ? displayNames[paramID][val] : val.toFixed(2);
            updateLCD(paramID.toUpperCase() + ": " + labelStr, true);
        });
    });
}

function updateOctaveLEDs() {
    const upLed = document.getElementById('led-octave-up');
    const downLed = document.getElementById('led-octave-down');
    [upLed, downLed].forEach(led => {
        if (!led) return;
        led.classList.remove('active', 'blink', 'blink-fast');
    });
    if (octaveShift > 0) {
        if (upLed) upLed.classList.add(octaveShift >= 2 ? 'blink' : 'active');
    } else if (octaveShift < 0) {
        if (downLed) downLed.classList.add(octaveShift <= -2 ? 'blink' : 'active');
    }
}

function setupOctaveButtons() {
    const upBtn = document.querySelector('.perf-octave-zone .oct-btn.up');
    const downBtn = document.querySelector('.perf-octave-zone .oct-btn.down');
    if (upBtn) {
        upBtn.addEventListener('pointerdown', (e) => {
            e.preventDefault(); e.stopPropagation();
            octaveShift = Math.min(2, octaveShift + 1);
            updateOctaveLEDs();
            updateLCD("OCTAVE: " + octaveShift, true);
        });
    }
    if (downBtn) {
        downBtn.addEventListener('pointerdown', (e) => {
            e.preventDefault(); e.stopPropagation();
            octaveShift = Math.max(-2, octaveShift - 1);
            updateOctaveLEDs();
            updateLCD("OCTAVE: " + octaveShift, true);
        });
    }
}

function getPwmModeStops(sw) {
    return (sw && sw.getAttribute('data-pwm-stops') === '2') ? 2 : 3;
}
