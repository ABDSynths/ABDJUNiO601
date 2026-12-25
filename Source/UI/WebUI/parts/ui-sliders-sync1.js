// parts/ui-sliders-sync1.js — syncUI parte 1: cache, sliders, knobs, switches, LEDs, básicos.
// Cargado antes de ui-sliders.js (facade). < 200 L.
function syncUI(id, val) {
    paramValuesCache[id] = val;
    if (id === 'arpMode' || id === 'arpRange') {
        const wrapper = document.querySelector(`.knob-tick-wrapper[data-param="${id}"]`);
        if (wrapper) {
            const labels = wrapper.querySelectorAll('.knob-tick-lbl');
            const activeIdx = Math.round(val * 2);
            labels.forEach((lbl, idx) => lbl.classList.toggle('active', idx === activeIdx));
        }
    }
    document.querySelectorAll('[data-param="' + id + '"]').forEach(pod => {
        const handle = pod.querySelector('.handle, .b-handle');
        if (handle) {
            const track = pod.querySelector('.track, .b-track') || pod;
            const containerH = track.getBoundingClientRect().height;
            const handleH = handle.getBoundingClientRect().height;
            const availableSpace = Math.max(0, containerH - handleH);
            if (availableSpace >= 0) handle.style.top = ((1.0 - val) * availableSpace) + 'px';
        }
        const knob = pod.querySelector('.knob');
        if (knob) knob.style.transform = 'translateX(-50%) rotate(' + ((val * 270) - 135) + 'deg)';
        const filmstrip = pod.querySelector('.reverb-filmstrip-knob');
        if (filmstrip) {
            const frame = Math.round(val * 30);
            const isSmall = filmstrip.closest('.delay-knob-ring') !== null;
            const size = isSmall ? 40 : 60;
            const yOffset = -(frame * size);
            filmstrip.style.backgroundPositionY = yOffset + 'px';
        }
        const peg = pod.querySelector('.sw-peg');
        if (id === 'pwmMode') {
            const stops = getPwmModeStops(pod);
            const stop = Math.min(stops - 1, Math.round(Math.min(Math.max(val, 0), 1) * 2));
            paramValuesCache[id] = stop / 2;
            if (peg) peg.style.bottom = (stops === 2 ? (1 - stop) * 38 : (2 - stop) * 19) + 'px';
            pod.setAttribute('data-state', String(stop));
        } else if (peg) {
            peg.style.bottom = (val > 0.5) ? ((id === 'vcaMode') ? '38px' : '0px') : ((id === 'vcaMode') ? '0px' : '38px');
            pod.setAttribute('data-state', val > 0.5 ? "1" : "0");
        }
        const btn = pod.tagName === 'BUTTON' ? pod : pod.querySelector('button');
        if (btn) {
            const isActive = val > 0.5;
            btn.setAttribute('data-active', isActive ? 'true' : 'false');
            if (btn.classList.contains('sq') || btn.classList.contains('juno-btn')) btn.classList.toggle('active-mode', isActive);
            if (id === 'power') btn.innerText = isActive ? "ON" : "OFF";
        }
        if (pod.tagName === 'SELECT') {
            let denormalized = val;
            if (id === 'midiChannel') denormalized = Math.round(val * 15 + 1);
            else if (id === 'benderRange') denormalized = Math.round(val * 11 + 1);
            else if (id === 'numVoices') denormalized = Math.round(val * 15 + 1);
            else if (id === 'sustainInverted') denormalized = val > 0.5 ? 1 : 0;
            else if (id.startsWith('model') || id === 'arpMode' || id === 'arpRange') denormalized = Math.round(val * 2) / 2;
            else if (id === 'arpDivision') denormalized = Math.round(val * 8) / 8;
            else if (id === 'arpEnabled' || id === 'arpSync') denormalized = val > 0.5 ? 1 : 0;
            pod.value = denormalized;
        }
        if (pod.tagName === 'INPUT' && pod.type === 'range') {
            pod.value = val;
            const lbl = document.getElementById('val-' + id);
            if (lbl) {
                if (id === 'velocitySens' || id === 'lcdBrightness' || id === 'unisonWidth' || id === 'chorusMix' || id === 'aftertouchToVCF') lbl.innerText = Math.round(val * 100) + '%';
                else if (id === 'chorusHiss') lbl.innerText = Math.round(val * 50) + '%';
                else if (id === 'unisonDetune') lbl.innerText = Math.round(val * 50) + 'c';
                else lbl.innerText = val.toFixed(2);
            }
        }
    });
    if (id === 'arpRate') {
        const rateValEl = document.getElementById('val-arpRate-perf');
        if (rateValEl) rateValEl.innerText = val.toFixed(2);
    }
    if (id === 'chorus1' || id === 'chorus2') {
        const c1 = id === 'chorus1' ? val : (paramValuesCache['chorus1'] || 0.0);
        const c2 = id === 'chorus2' ? val : (paramValuesCache['chorus2'] || 0.0);
        const isOff = (c1 < 0.5 && c2 < 0.5);
        const offBtn = document.getElementById('chorus-off-btn');
        if (offBtn) { offBtn.setAttribute('data-active', isOff ? 'true' : 'false'); offBtn.classList.toggle('active-mode', isOff); }
    }
    if (id === 'memoryProtect') {
        memoryProtectActive = val > 0.5;
        const pBtn = document.getElementById('protect-btn');
        if (pBtn) { pBtn.classList.toggle('active-mode', memoryProtectActive); pBtn.setAttribute('data-active', memoryProtectActive ? 'true' : 'false'); }
    }
    if (id === 'polyMode') {
        document.querySelectorAll('.poly-mode-btn').forEach(btn => {
            const btnVal = parseFloat(btn.getAttribute('data-poly-val'));
            const match = Math.abs(val - btnVal) < 0.2;
            btn.setAttribute('data-active', match ? 'true' : 'false');
            btn.classList.toggle('active-mode', match);
        });
    }
    const led = document.getElementById('led-' + id);
    if (led) led.classList.toggle('active', val > 0.5);
    if (id === "midiOut") {
        const item = document.getElementById("menu-midi-tx");
        if (item) item.classList.toggle("checked", val > 0.5);
    }
    if (id === 'dcoRange') {
        document.querySelectorAll('.range-btn').forEach(b => {
            const btnVal = parseFloat(b.getAttribute('data-val'));
            const match = Math.abs(val - btnVal) < 0.15;
            b.setAttribute('data-active', match ? 'true' : 'false');
            const rLed = document.getElementById('led-dcoRange-' + Math.round(btnVal * 2));
            if (rLed) rLed.classList.toggle('active', match);
        });
    }
    if (id === 'portamentoOn') {
        const led = document.getElementById('led-tab-port');
        if (led) led.classList.toggle('active', val > 0.5);
    }
    if (id === 'arpEnabled') {
        const led = document.getElementById('led-tab-arp');
        if (led) led.classList.toggle('active', val > 0.5);
    }
    if (id === 'delayEnabled') {
        const led = document.getElementById('led-tab-delay');
        if (led) led.classList.toggle('active', val > 0.5);
    }
    if (id === 'arpSync') {
        const rateColumn = document.querySelector('[data-param="arpRate"]')?.closest('.knob-column');
        if (rateColumn) {
            rateColumn.classList.toggle('arp-rate-disabled', val > 0.5);
        }
    }
    if (id === 'polyMode') {
        const led1 = document.getElementById('led-tab-poly1');
        const led2 = document.getElementById('led-tab-poly2');
        if (led1) led1.classList.toggle('active', Math.abs(val - 0.5) < 0.2);
        if (led2) led2.classList.toggle('active', Math.abs(val - 1.0) < 0.2);
    }
    if (typeof syncUIDelayPart === 'function') syncUIDelayPart(id, val);
}
