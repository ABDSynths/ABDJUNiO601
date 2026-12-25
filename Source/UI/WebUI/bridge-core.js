// bridge-core.js — Fachada del puente JUCE.
// Globales, callNative, listenEvent, juce, LCD, updateModelVisibility,
// updateUIProductNames, initApp partes en bridge-core-*.js (cargadas antes). < 200 L.
function initApp() {
    initAppProcessInitData();
    initAppSetupEventListeners1();
    initAppSetupUI();
    initAppSetupEventListeners2();
    initAppSetupTheme();
}

document.addEventListener('DOMContentLoaded', () => {
    const splashVersion = document.getElementById('splash-version-info');
    let splashDismissed = false;
    function forceDismissSplash() {
        if (splashDismissed) return;
        splashDismissed = true;
        const splash = document.getElementById('splash-screen');
        if (splash) {
            splash.style.transition = 'opacity 0.5s';
            splash.style.opacity = '0';
            setTimeout(() => { splash.style.display = 'none'; }, 600);
        }
        document.getElementById('synth-app')?.classList.add('app-visible');
    }
    setTimeout(forceDismissSplash, 10000);
    let retries = 0;
    const checkBridge = setInterval(() => {
        try {
            const backend = getBackend();
            if (backend) {
                clearInterval(checkBridge);
                if (splashVersion) splashVersion.innerText = "BRIDGE DETECTED, INITIALIZING...";
                initApp();
            } else {
                retries++;
                if (retries === 20 && splashVersion) splashVersion.innerText = "WAITING FOR JUCE BRIDGE (Retrying...)";
                if (retries === 50 && splashVersion) splashVersion.innerText = "NO BRIDGE DETECTED - CONTACT SUPPORT";
                if (retries > 100) { clearInterval(checkBridge); initApp(); }
            }
        } catch (e) {
            console.error('[JUNiO] Bridge check / initApp error:', e);
            clearInterval(checkBridge);
            forceDismissSplash();
        }
    }, 100);
});

function copySysExToClipboard() {
    if (lastSysExHex) {
        navigator.clipboard.writeText(lastSysExHex).then(() => updateLCD("SYSEX COPIED", true))
            .catch(err => { console.error('Clipboard error:', err); updateLCD("COPY ERROR", true); });
    } else { updateLCD("NO SYSEX DATA", true); }
}
