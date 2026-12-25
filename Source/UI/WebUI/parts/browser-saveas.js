// parts/browser-saveas.js — PresetBrowser: Save As modal.
// Cargado antes de browser.js (facade). < 200 L.
Object.assign(window.PresetBrowser, {
    showSaveAsModal: async function () {
        let currentName = "New Patch";
        const nameEl = document.getElementById('meta-name');
        if (nameEl) currentName = nameEl.value || "New Patch";
        const input = document.getElementById('saveas-name-input');
        if (input) input.value = currentName + " Copy";
        const modal = document.getElementById('modal-saveas');
        if (modal) {
            console.log("[JUNiO] Opening SaveAs Modal via Style Display");
            modal.style.display = 'flex';
            modal.classList.remove('hidden');
            if (input) setTimeout(() => input.focus(), 50);
        } else {
            console.error("[JUNiO] SaveAs Modal NOT FOUND in DOM");
        }
    },
    closeSaveAsModal: function () {
        const modal = document.getElementById('modal-saveas');
        if (modal) {
            modal.style.display = 'none';
            modal.classList.add('hidden');
        }
    },
    confirmSaveAs: function () {
        const nameInput = document.getElementById('saveas-name-input');
        const name = nameInput ? nameInput.value : "";
        if (name && name.trim().length > 0) {
            const finalName = name.trim();
            console.log("[JUNiO] Saving As:", finalName);
            const author = document.getElementById('meta-author') ? document.getElementById('meta-author').value : "";
            const tags = document.getElementById('meta-tags') ? document.getElementById('meta-tags').value : "";
            const notes = document.getElementById('meta-notes') ? document.getElementById('meta-notes').value : "";
            const category = document.getElementById('meta-category') ? document.getElementById('meta-category').value : "User";
            this.pendingSaveAsName = finalName;
            this.pendingUserLibrarySwitch = true;
            if (window.juce && juce.saveAsNewPresetDetailed) {
                juce.saveAsNewPresetDetailed(finalName, category, author, tags, notes);
                updateLCD("NEW PRESET CREATED", true);
                alert("SUCCESS: New preset '" + finalName + "' added to User library.");
            } else {
                juce.menuAction('handleSavePresetAs', finalName);
            }
            this.closeSaveAsModal();
        }
    }
});
