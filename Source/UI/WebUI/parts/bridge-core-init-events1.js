// parts/bridge-core-init-events1.js — initApp: primeros event listeners.
// Cargado antes de bridge-core.js (facade). < 200 L.
function initAppSetupEventListeners1() {
    listenEvent("onParameterChanged", (data) => {
        if (!data || data.id === undefined) return;
        const val = (window.__ABD_BRIDGE__ && window.__ABD_BRIDGE__.isNative && !data.normalized)
            ? plainToNormParamValue(data.id, data.value)
            : data.value;
        syncUI(data.id, val);
    });
    listenEvent("parameterSetUpdate", (data) => {
        if (data) { for (let id in data) syncUI(id, data[id]); }
    });
    listenEvent("showModal", (data) => {
        if (data === "preferences") showGlobalSettings('general');
        else if (data === "about") showAbout();
        else if (data === "serviceMode") showGlobalSettings('calibration');
        else if (data === "browser") showBrowser();
    });
    listenEvent("onShowAbout", () => showAbout());
    listenEvent("onShowSettings", () => showSettings());
    listenEvent("onTuningUpdate", (name) => {
        const info = document.getElementById('tuning-info');
        if (info) info.innerText = name.toUpperCase();
    });
    listenEvent("sysexLog", (hex) => {
        const log = document.getElementById('sysex-log');
        if (!log) return;
        const parts = hex.split(' ');
        let formatted = '';
        parts.forEach((p, i) => {
            if (i === 0 || i === parts.length - 1) formatted += `<span style="color: #fa0">${p}</span> `;
            else formatted += p + ' ';
        });
        log.innerHTML = formatted;
        log.scrollTop = log.scrollHeight;
    });
    listenEvent("onBankPatchUpdate", (data) => {
        if (!data) return;
        currentGroupGlobal = data.group || 0;
        const groupChar = String.fromCharCode(65 + currentGroupGlobal);
        const el = document.getElementById('bank-digit');
        if (el) el.innerText = groupChar;
        currentBankGlobal = data.bank || 1;
        const el2 = document.getElementById('patch-digit-1');
        if (el2) el2.innerText = currentBankGlobal;
        currentPatchGlobal = data.patch || 1;
        const el3 = document.getElementById('patch-digit-2');
        if (el3) el3.innerText = currentPatchGlobal;
    });
    listenEvent("onLCDUpdate", (text) => updateLCD(text, false));
    listenEvent("onMidiTraffic", (active) => {
        const led = document.getElementById('front-midi-badge');
        if (led) {
            led.classList.toggle('active', active);
            if (active) setTimeout(() => led.classList.remove('active'), 100);
        }
    });
}
