// parts/bridge-core-init-events2.js — initApp: segundos event listeners.
// Cargado antes de bridge-core.js (facade). < 200 L.
function initAppSetupEventListeners2() {
    listenEvent("onVersionUpdate", (version) => {
        document.querySelectorAll('.splash-version, #app-title-mini, .about-version').forEach(el => {
            if (el.id === 'app-title-mini') el.innerText = currentProductName + " v" + version;
            else el.innerText = "Version " + version;
        });
    });
    listenEvent("onProductNameUpdate", (data) => {
        if (typeof data === 'string') {
            updateUIProductNames(data, currentTargetModel);
        } else if (typeof data === 'object') {
            updateUIProductNames(data.name || currentProductName, data.targetModel !== undefined ? data.targetModel : currentTargetModel);
        }
    });
    listenEvent("onVisualUpdate", (data) => {
        const c1Led = document.getElementById('led-chorus1');
        const c2Led = document.getElementById('led-chorus2');
        if (c1Led && c1Led.classList.contains('active')) c1Led.style.opacity = 0.5 + Math.sin(data.c1 * Math.PI * 2) * 0.5;
        else if (c1Led) c1Led.style.opacity = 1;
        if (c2Led && c2Led.classList.contains('active')) c2Led.style.opacity = 0.5 + Math.sin(data.c2 * Math.PI * 2) * 0.5;
        else if (c2Led) c2Led.style.opacity = 1;
    });
    listenEvent("onLCDStatusUpdate", (data) => {
        const lcLed = document.getElementById('badge-lc');
        const abLed = document.getElementById('badge-ab');
        const wipLed = document.getElementById('badge-wip');
        if (lcLed) { lcLed.classList.toggle('active', data.lc); lcLed.innerText = data.lc ? 'LRN' : 'LC'; }
        if (abLed) { abLed.innerText = data.ab; abLed.classList.toggle('b-slot', data.ab === 'B'); }
        if (wipLed) { wipLed.innerText = data.wip; wipLed.classList.toggle('has-wip', data.wip > 0); }
    });
    listenEvent("onDelayBPMUpdate", (bpm) => {
        delaySyncBPM = Math.round(bpm);
        const delaySyncSwitch = document.querySelector('.sw-unit.mini[data-param="delaySyncEnabled"]');
        if (delaySyncSwitch && delaySyncSwitch.getAttribute('data-state') === "1") {
            updateLCD("SYNC: " + delaySyncBPM + " BPM", true);
        }
        const bpmEl = document.getElementById('svg-bpm-indicator');
        if (bpmEl) {
            const syncEnabled = paramValuesCache['delaySyncEnabled'] !== undefined ? paramValuesCache['delaySyncEnabled'] > 0.5 : false;
            if (syncEnabled) { bpmEl.textContent = delaySyncBPM + ' BPM'; }
        }
        const arpBpmEl = document.getElementById('arp-bpm-indicator');
        const arpSync = paramValuesCache['arpSync'] !== undefined ? paramValuesCache['arpSync'] > 0.5 : false;
        if (arpBpmEl) {
            if (arpSync) {
                arpBpmEl.textContent = delaySyncBPM + ' BPM';
                arpBpmEl.classList.remove('arp-bpm-hidden');
                arpBpmEl.classList.add('arp-bpm-visible');
            } else {
                arpBpmEl.classList.remove('arp-bpm-visible');
                arpBpmEl.classList.add('arp-bpm-hidden');
            }
        }
        const arpBpmSettingsEl = document.getElementById('arp-bpm-indicator-settings');
        const arpBpmRow = document.getElementById('arp-bpm-row-settings');
        if (arpBpmSettingsEl && arpBpmRow) {
            if (arpSync) {
                arpBpmSettingsEl.textContent = delaySyncBPM + ' BPM';
                arpBpmRow.style.display = '';
            } else { arpBpmRow.style.display = 'none'; }
        }
        if (arpSync) { updateLCD("ARP SYNC: " + delaySyncBPM + " BPM", true); }
        if (typeof startArpSyncBlink === 'function') { startArpSyncBlink(); }
    });
    listenEvent("onSysExUpdate", (hex) => {
        const log = document.getElementById('sysex-log');
        if (!log) return;
        const parts = hex.trim().split(' ');
        const bytes = parts.filter(p => p.length > 0).map(h => parseInt(h, 16));
        if (bytes.length === 23) { sysexMirror = [...bytes]; }
        else if (bytes.length === 7 && bytes[2] === 0x32) {
            const paramId = bytes[4];
            const paramVal = bytes[5];
            const bodyIndex = 4 + paramId;
            if (bodyIndex < sysexMirror.length - 1) sysexMirror[bodyIndex] = paramVal;
        }
        let html = '';
        sysexMirror.forEach((byte, i) => {
            const h = byte.toString(16).toUpperCase().padStart(2, '0');
            const label = i === 20 ? 'SW1' : (i === 21 ? 'SW2' : '');
            const highlight = (bytes.length === 7 && (i === (4 + bytes[4]))) ? 'changed' : 'normal';
            html += `<span class="hex-byte ${highlight}" title="Index ${i} ${label}">${h}</span> `;
            if (i === 11) html += '<br>';
        });
        log.innerHTML = html;
        lastSysExHex = hex;
        setTimeout(() => { log.querySelectorAll('.changed').forEach(el => el.classList.remove('changed')); }, 1000);
    });
}
