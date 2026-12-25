// parts/ui-modals-save.js — Save modal y sincronización de settings de usuario.
// Cargado antes de ui-modals.js (facade). < 200 L.
let pendingSaveSlot = -1;

function showSaveModal(bank, patch) {
    const slot = (bank - 1) * 8 + (patch - 1);
    pendingSaveSlot = slot;

    document.getElementById('save-target-display').innerText = `BANK ${bank} - PATCH ${patch}`;

    const nameInput = document.getElementById('save-patch-name');
    nameInput.value = "NEW " + lastPresetName.substring(0, 12);

    document.getElementById('save-patch-author').value = globalUserName;

    document.getElementById('modal-savePatch').classList.add('active');
    nameInput.focus();
    nameInput.select();
}

function hideSaveModal() {
    document.getElementById('modal-savePatch').classList.remove('active');
    isWriteArmed = false;
    updateLCD(lastPresetName.toUpperCase().substring(0, 16));
}

function commitInternalSave() {
    const name = document.getElementById('save-patch-name').value || "NEW PATCH";
    const author = document.getElementById('save-patch-author').value || globalUserName;

    if (pendingSaveSlot >= 0) {
        callNative("menuAction", "writeToInternalSlot", pendingSaveSlot, name, author);

        updateLCD("WRITTEN TO RAM");
        setTimeout(() => {
            updateLCD(name.toUpperCase().substring(0, 16));
            isWriteArmed = false;
        }, 1500);
    }

    document.getElementById('modal-savePatch').classList.remove('active');
}

function initUserSettingsSync() {
    callNative("menuAction", "getUserName").then(name => {
        if (name) {
            globalUserName = name;
            const input = document.getElementById('setting-userName');
            if (input) input.value = name;
        }
    });

    const userNameInput = document.getElementById('setting-userName');
    if (userNameInput) {
        userNameInput.addEventListener('change', (e) => {
            globalUserName = e.target.value;
            callNative("menuAction", "setUserName", globalUserName);
        });
    }
}
