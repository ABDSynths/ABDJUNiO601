// parts/ui-sliders-buttons.js — setupButtons.
// Cargado antes de ui-sliders.js (facade). < 200 L.
function setupButtons() {
    document.querySelectorAll('.sq[data-param], .tiny-btn[data-param], .juno-btn[data-param], .poly-btn[data-param]').forEach(btn => {
        const paramID = btn.getAttribute('data-param');
        btn.addEventListener('pointerdown', (e) => {
            e.preventDefault();
            btn.classList.add('pushed');
            if (paramID === 'memoryProtect') {
                const nextVal = memoryProtectActive ? 0 : 1;
                callNative("setParameter", paramID, nextVal);
                return;
            }
            if (btn.classList.contains('range-btn')) {
                const val = parseFloat(btn.getAttribute('data-val'));
                syncUI("dcoRange", val);
                callNative("setParameter", "dcoRange", val);
            } else {
                const isActive = btn.getAttribute('data-active') === 'true';
                const nextVal = isActive ? 0 : 1;
                syncUI(paramID, nextVal);
                callNative("setParameter", paramID, nextVal);
            }
        });
        btn.addEventListener('pointerup', () => btn.classList.remove('pushed'));
        btn.addEventListener('pointerleave', () => btn.classList.remove('pushed'));
    });
    document.querySelectorAll('.nav-arrow, .num-btn, #random-btn, #panic-btn, [data-action]').forEach(btn => {
        btn.addEventListener('pointerdown', (e) => {
            e.preventDefault();
            btn.classList.add('pushed');
            const actionID = btn.getAttribute('data-action');
            if (actionID) {
                if (actionID === 'handleSave' || actionID === 'handleWriteArm') {
                    if (memoryProtectActive) { updateLCD("MEMORY PROTECTED", true); return; }
                    if (btn.id === 'write-btn') {
                        isWriteArmed = !isWriteArmed;
                        if (isWriteArmed) {
                            targetBank = currentBankGlobal;
                            targetPatch = currentPatchGlobal;
                            updateLCD("WRITE TO? " + targetBank + "-" + targetPatch, false);
                        } else { updateLCD(lastPresetName, false); }
                        callNative("menuAction", "handleWriteArm");
                    } else if (btn.id === 'save-patch-btn') {
                        if (isWriteArmed) showSaveModal(targetBank, targetPatch);
                        else updateLCD("PRESS WRITE FIRST", true);
                    }
                    return;
                }
                if (actionID === 'handleManual' || actionID === 'handleTest') {
                    const isActive = btn.getAttribute('data-active') === 'true';
                    document.querySelectorAll('[data-action="handleManual"], [data-action="handleTest"]').forEach(b => {
                        b.setAttribute('data-active', 'false');
                        b.classList.remove('active-mode');
                    });
                    if (!isActive) {
                        btn.setAttribute('data-active', 'true');
                        btn.classList.add('active-mode');
                    }
                }
                callNative("menuAction", actionID);
                return;
            }
            if (btn.classList.contains('num-btn')) {
                const idx = parseInt(btn.getAttribute('data-bank')) + 1;
                if (isWriteArmed) {
                    targetPatch = idx;
                    updateLCD("WRITE TO? " + String.fromCharCode(65 + currentGroupGlobal) + targetBank + "-" + targetPatch, false);
                    return;
                }
                const isPatchButton = btn.classList.contains('patch-btn');
                const isBankButton = btn.classList.contains('bank-btn');
                if (isPatchButton) {
                    callNative("loadPreset", (currentGroupGlobal * 64) + ((currentBankGlobal - 1) * 8) + (idx - 1));
                } else if (isBankButton) {
                    callNative("loadPreset", (currentGroupGlobal * 64) + ((idx - 1) * 8) + (currentPatchGlobal - 1));
                } else {
                    callNative("loadPreset", (currentGroupGlobal * 64) + (currentBankGlobal - 1) * 8 + (idx - 1));
                }
            } else if (btn.id === 'random-btn') {
                callNative("menuAction", "handleRandomize");
            } else if (btn.id === 'panic-btn') {
                callNative("menuAction", "panic");
            } else {
                const actionMap = { 'bank-dec': 'handleBankDec', 'bank-inc': 'handleBankInc', 'patch-dec': 'handlePatchDec', 'patch-inc': 'handlePatchInc' };
                if (actionMap[btn.id]) {
                    if (isWriteArmed) {
                        if (btn.id === 'bank-inc') targetBank = (targetBank % 16) + 1;
                        if (btn.id === 'bank-dec') targetBank = targetBank === 1 ? 16 : targetBank - 1;
                        if (btn.id === 'patch-inc') targetPatch = (targetPatch % 8) + 1;
                        if (btn.id === 'patch-dec') targetPatch = targetPatch === 1 ? 8 : targetPatch - 1;
                        updateLCD("WRITE TO? " + targetBank + "-" + targetPatch, false);
                    } else { callNative("menuAction", actionMap[btn.id]); }
                }
            }
        });
        btn.addEventListener('pointerup', () => btn.classList.remove('pushed'));
        btn.addEventListener('pointerleave', () => btn.classList.remove('pushed'));
    });
    document.querySelectorAll('.poly-mode-btn').forEach(btn => {
        btn.addEventListener('pointerdown', (e) => {
            e.preventDefault();
            const val = parseFloat(btn.getAttribute('data-poly-val'));
            const isActive = btn.getAttribute('data-active') === 'true';
            const nextVal = isActive ? 0.0 : val;
            syncUI("polyMode", nextVal);
            callNative("setParameter", "polyMode", nextVal);
        });
    });
    document.querySelectorAll('.sw-unit[data-param], .sw-col[data-param]').forEach(sw => {
        const paramID = sw.getAttribute('data-param');
        sw.addEventListener('pointerdown', (e) => {
            e.preventDefault();
            const isPwmMode = paramID === 'pwmMode';
            const current = parseFloat(sw.getAttribute('data-state') || "0");
            let next;
            if (isPwmMode) {
                const stops = getPwmModeStops(sw);
                const stop = Math.min(Math.max(parseInt(current, 10) || 0, 0), stops - 1);
                next = ((stop + 1) % stops) / 2;
            } else {
                next = current > 0.5 ? 0.0 : 1.0;
            }
            syncUI(paramID, next);
            callNative("setParameter", paramID, next);
        });
    });
    const offBtn = document.getElementById('chorus-off-btn');
    if (offBtn) {
        offBtn.addEventListener('pointerdown', (e) => {
            e.preventDefault();
            offBtn.classList.add('pushed');
            syncUI("chorus1", 0.0);
            syncUI("chorus2", 0.0);
            callNative("setParameter", "chorus1", 0.0);
            callNative("setParameter", "chorus2", 0.0);
            updateLCD("CHORUS: OFF", true);
        });
        offBtn.addEventListener('pointerup', () => offBtn.classList.remove('pushed'));
        offBtn.addEventListener('pointerleave', () => offBtn.classList.remove('pushed'));
    }
}
