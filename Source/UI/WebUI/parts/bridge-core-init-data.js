// parts/bridge-core-init-data.js — initApp: procesamiento de datos de inicialización.
// Cargado antes de bridge-core.js (facade). < 200 L.
function initAppProcessInitData() {
    const backend = getBackend();
    const initData = window.__JUCE__ ? window.__JUCE__.initialisationData :
                    (backend ? (backend.initialisationData || (typeof backend.getInitialisationData === 'function' ? backend.getInitialisationData() : null)) : null);
    currentTargetModel = MODEL.SUPER_SIX;
    if (initData) {
        if (initData.productName) currentProductName = unwrapInitValue(initData.productName);
        if (initData.targetModel !== undefined) currentTargetModel = normalizeModelId(initData.targetModel);
        const pwmInit = unwrapInitValue(initData.pwm);
        if (pwmInit && typeof pwmInit === 'object') {
            pwmRules = Object.assign({}, pwmRules, pwmInit);
        }
    }
    updateModelVisibility(currentTargetModel);
    updateUIProductNames(currentProductName, currentTargetModel);
    const buildVer = (initData && initData.buildVersion) ? initData.buildVersion : null;
    if (buildVer) {
        document.querySelectorAll('.splash-version, #app-title-mini, .about-version').forEach(el => {
            if (el.id === 'app-title-mini') el.innerText = currentProductName + " v" + buildVer;
            else el.innerText = "Version " + buildVer;
        });
    }
    const splashDelayMs = (window.__ABD_BRIDGE__ && window.__ABD_BRIDGE__.isNative) ? 400 : 3000;
    setTimeout(() => {
        const splash = document.getElementById('splash-screen');
        if (splash) {
            splash.style.opacity = '0';
            setTimeout(() => { splash.style.display = 'none'; }, 500);
        }
        document.getElementById('synth-app')?.classList.add('app-visible');
    }, splashDelayMs);
    updateUIProductNames(currentProductName, currentTargetModel);
}
