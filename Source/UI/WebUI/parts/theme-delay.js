// parts/theme-delay.js — Estado de delay, switchPerformanceTab, K_SYNC_DIV_NAMES, timers LED.
// Cargado antes de theme-manager.js (facade). < 200 L.
let delayEffectActive = true;
let delayActiveSubpage = 'settings';

function switchPerformanceTab(tabName) {
    document.querySelectorAll('.perf-tab-btn').forEach(btn => {
        const isTarget = btn.id === 'tab-btn-' + tabName;
        btn.classList.toggle('active', isTarget);
    });
    document.querySelectorAll('.perf-tab-content').forEach(panel => {
        const isTarget = panel.id === 'panel-' + tabName;
        panel.classList.toggle('hidden', !isTarget);
    });
    if (tabName !== 'delay') {
        startPeakLedAnimation(false);
    }
    if (tabName === 'delay') {
        const navRow = document.getElementById('delay-nav-row');
        if (navRow) navRow.classList.remove('hidden');
        const below = document.getElementById('delay-controls-below');
        if (below) below.classList.add('hidden');
        const svg = document.getElementById('tape-echo-visual');
        if (svg) svg.style.display = '';
        const panel = document.getElementById('panel-delay');
        if (panel) {
            panel.classList.add('delay-main-view');
            panel.classList.toggle('delay-stopped', !delayEffectActive);
            panel.classList.toggle('delay-running', delayEffectActive);
        }
        startPeakLedAnimation(delayEffectActive);
    }
}

const kSyncDivBeats = [4.0, 2.0, 1.0, 2.0/3.0, 0.5, 1.0/3.0, 0.25, 1.0/6.0, 0.125];

let arpSyncTimer = null;
function startArpSyncBlink() {
    const led = document.getElementById('led-arpSync');
    if (!led) return;
    if (arpSyncTimer) { clearInterval(arpSyncTimer); arpSyncTimer = null; }
    const arpSync = paramValuesCache['arpSync'] !== undefined ? paramValuesCache['arpSync'] > 0.5 : false;
    if (!arpSync || typeof delaySyncBPM === 'undefined' || delaySyncBPM <= 0) {
        return;
    }
    const intervalMs = 60000 / delaySyncBPM;
    const clampedInterval = Math.max(125, Math.min(2000, intervalMs));
    let flip = false;
    arpSyncTimer = setInterval(() => {
        flip = !flip;
        led.classList.toggle('active', flip);
    }, clampedInterval);
}

let peakLedTimer = null;
function startPeakLedAnimation(running) {
    const led = document.getElementById('svg-peak-led');
    if (!led) return;
    if (peakLedTimer) { clearInterval(peakLedTimer); peakLedTimer = null; }
    if (!running) {
        led.classList.remove('peak-led-active', 'peak-led-on');
        led.classList.add('peak-led-off');
        return;
    }
    const syncEnabled = paramValuesCache['delaySyncEnabled'] !== undefined ? paramValuesCache['delaySyncEnabled'] > 0.5 : false;
    if (syncEnabled && typeof delaySyncBPM !== 'undefined' && delaySyncBPM > 0) {
        const divIdx = paramValuesCache['delaySyncDivision'] !== undefined ? Math.round(paramValuesCache['delaySyncDivision'] * 8) : 2;
        const divBeats = kSyncDivBeats[divIdx] || 1.0;
        const intervalMs = 60000 / (delaySyncBPM * divBeats);
        const clampedInterval = Math.max(62, Math.min(2000, intervalMs));
        led.classList.remove('peak-led-off');
        led.classList.add('peak-led-on');
        const flashDuration = Math.max(20, Math.min(clampedInterval * 0.15, 100));
        peakLedTimer = setInterval(() => {
            led.classList.add('peak-led-active');
            setTimeout(() => led.classList.remove('peak-led-active'), flashDuration);
        }, clampedInterval);
    } else {
        led.classList.remove('peak-led-off');
        led.classList.add('peak-led-on');
        peakLedTimer = setInterval(() => {
            if (Math.random() > 0.6) {
                led.classList.add('peak-led-active');
                setTimeout(() => led.classList.remove('peak-led-active'), 100);
            }
        }, 300);
    }
}
