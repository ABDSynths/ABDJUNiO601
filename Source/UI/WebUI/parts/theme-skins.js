// parts/theme-skins.js — updateThemeAndSkins (tema, piel, visibilidad de pestañas, model label).
// Cargado antes de theme-manager.js (facade). < 200 L.
function updateThemeAndSkins() {
    let profileVal = paramValuesCache['calibrationProfile'] !== undefined ? paramValuesCache['calibrationProfile'] : 2.0;
    console.log(`[DEBUG] updateThemeAndSkins profileVal=${profileVal} cacheProfile=${paramValuesCache['calibrationProfile']}`);
    let targetModel = 0;
    const backend = getBackend();
    const initData = window.__JUCE__ ? window.__JUCE__.initialisationData :
                    (backend ? (backend.initialisationData || (typeof backend.getInitialisationData === 'function' ? backend.getInitialisationData() : null)) : null);
    if (initData && initData.targetModel !== undefined) {
        targetModel = parseInt(initData.targetModel);
    }
    if (typeof window.__updateModelVisibility === 'function') {
        const profileModelMap = { 0: 3, 1: 2, 2: 1, 3: 0 };
        let mappedModel = profileModelMap[Math.round(profileVal)];
        if (mappedModel !== undefined) {
            window.__updateModelVisibility(mappedModel);
        }
    }
    const appSpec = document.getElementById('active-model-spec');
    document.body.removeAttribute('data-theme');
    let skinTheme = "juno-106";
    let labelText = "SUPER SIX HYBRID";
    let modelSubtitle = "601";
    if (targetModel === 1) {
        const skinVal = paramValuesCache['skinType'] !== undefined ? paramValuesCache['skinType'] : 3.0;
        const themesMap = { 3: 'juno-106', 4: 'dark-106s', 5: 'tr-808', 6: 'deepmind', 7: 'space-echo', 8: 'arp-2600', 9: 'jp-80x0' };
        skinTheme = themesMap[Math.round(skinVal)] || 'juno-106';
        labelText = "JUNO-106 MODE";
        modelSubtitle = "601";
    } else if (targetModel === 2) {
        const skinVal = paramValuesCache['skinType'] !== undefined ? paramValuesCache['skinType'] : 1.0;
        const themesMap = { 1: 'juno-60', 5: 'tr-808', 6: 'deepmind', 7: 'space-echo', 8: 'arp-2600', 9: 'jp-80x0' };
        skinTheme = themesMap[Math.round(skinVal)] || 'juno-60';
        labelText = "JUNO-60 MODE";
        modelSubtitle = "06";
    } else if (targetModel === 3) {
        const skinVal = paramValuesCache['skinType'] !== undefined ? paramValuesCache['skinType'] : 2.0;
        const themesMap = { 2: 'juno-6', 5: 'tr-808', 6: 'deepmind', 7: 'space-echo', 8: 'arp-2600', 9: 'jp-80x0' };
        skinTheme = themesMap[Math.round(skinVal)] || 'juno-6';
        labelText = "JUNO-6 MODE";
        modelSubtitle = "SIX";
    } else {
        labelText = "SUPER SIX HYBRID";
        modelSubtitle = "SUPER SIX";
        const skinVal = paramValuesCache['skinType'] !== undefined ? paramValuesCache['skinType'] : 0.0;
        const themesMap = {
            0: 'classic', 1: 'juno-60', 2: 'juno-6', 3: 'juno-106', 4: 'dark-106s',
            5: 'tr-808', 6: 'deepmind', 7: 'space-echo', 8: 'arp-2600', 9: 'jp-80x0'
        };
        skinTheme = themesMap[Math.round(skinVal)] || 'classic';
        if (profileVal === 0.0) { labelText = "SUPER SIX (JUNO-6 PROFILE)"; }
        else if (profileVal === 1.0) { labelText = "SUPER SIX (JUNO-60 PROFILE)"; }
        else if (profileVal === 2.0) { labelText = "SUPER SIX (JUNO-106 PROFILE)"; }
        else { labelText = "SUPER SIX (HYBRID MODE)"; }
    }
    const perfPanel = document.querySelector('.sunken-performance-panel');
    if (perfPanel) perfPanel.setAttribute('data-model-name', modelSubtitle);
    document.body.setAttribute('data-theme', skinTheme);
    if (appSpec) appSpec.innerText = labelText;
    document.querySelectorAll('.painter-tape').forEach(tape => {
        tape.classList.toggle('hidden', targetModel !== 0);
        if (targetModel === 0) {
            tape.style.pointerEvents = 'auto';
            tape.style.cursor = 'pointer';
        } else {
            tape.style.pointerEvents = 'none';
            tape.style.cursor = 'default';
        }
    });
    const btnArp = document.getElementById('tab-btn-arp');
    const btnPort = document.getElementById('tab-btn-port');
    const btnPoly = document.getElementById('tab-btn-poly');
    if (targetModel === 1) {
        if (btnArp) btnArp.classList.add('hidden');
        if (btnPort) btnPort.classList.remove('hidden');
        if (btnPoly) btnPoly.classList.remove('hidden');
    } else if (targetModel === 2 || targetModel === 3) {
        if (btnArp) btnArp.classList.remove('hidden');
        if (btnPort) btnPort.classList.add('hidden');
        if (btnPoly) btnPoly.classList.add('hidden');
    } else {
        if (profileVal === 0.0 || profileVal === 1.0) {
            if (btnArp) btnArp.classList.remove('hidden');
            if (btnPort) btnPort.classList.add('hidden');
            if (btnPoly) btnPoly.classList.add('hidden');
        } else if (profileVal === 2.0) {
            if (btnArp) btnArp.classList.add('hidden');
            if (btnPort) btnPort.classList.remove('hidden');
            if (btnPoly) btnPoly.classList.remove('hidden');
        } else {
            if (btnArp) btnArp.classList.remove('hidden');
            if (btnPort) btnPort.classList.remove('hidden');
            if (btnPoly) btnPoly.classList.remove('hidden');
        }
    }
    const isSuperSixActive = (targetModel === 0 && profileVal === 3.0);
    const delayTab = document.getElementById('tab-btn-delay');
    if (delayTab) delayTab.classList.toggle('hidden', !isSuperSixActive);
    const tabNavLeft = document.getElementById('tab-nav-left');
    const tabNavRight = document.getElementById('tab-nav-right');
    if (tabNavLeft) tabNavLeft.classList.toggle('hidden', !isSuperSixActive);
    if (tabNavRight) tabNavRight.classList.toggle('hidden', !isSuperSixActive);
    const tabRoutingBtn = document.querySelector('button[onclick="switchTab(\'routing\')"]');
    if (tabRoutingBtn) {
        if (profileVal === 3.0) { tabRoutingBtn.style.display = ''; }
        else { tabRoutingBtn.style.display = 'none'; }
    }
    const activeTabBtn = document.querySelector('.perf-tab-btn.active');
    if (activeTabBtn && activeTabBtn.classList.contains('hidden')) {
        deactivatePerformanceTabs();
    }
}
