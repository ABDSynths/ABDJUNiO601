// parts/browser-preset.js — PresetBrowser: CRUD de presets y guardar sonido.
// Cargado antes de browser.js (facade). < 200 L.
Object.assign(window.PresetBrowser, {
    addPreset() {
        const lib = this.data.libraries[this.selectedLibIdx];
        if (!lib) return;
        if (lib.name.toUpperCase() === "FACTORY") {
            alert("Cannot add presets to Factory library. Create a User library instead.");
            return;
        }
        const name = prompt("Enter new preset name:");
        if (!name || name.trim() === "") return;
        lib.patches.push({
            name: name.trim(), author: "", category: "User", tags: [], notes: "", favorite: false, data: {}
        });
        this.selectedPresetIdx = lib.patches.length - 1;
        this.saveData();
        this.render();
    },
    duplicatePreset() {
        const lib = this.data.libraries[this.selectedLibIdx];
        if (this.selectedPresetIdx < 0 || !lib) return;
        const source = lib.patches[this.selectedPresetIdx];
        if (!source) return;
        let targetLib = lib;
        if (lib.name.toUpperCase() === "FACTORY") {
            let userLibIdx = this.data.libraries.findIndex(l => l.name.toUpperCase() === "USER");
            if (userLibIdx < 0) {
                this.data.libraries.push({ name: "User", category: "User", patches: [] });
                userLibIdx = this.data.libraries.length - 1;
            }
            targetLib = this.data.libraries[userLibIdx];
            this.selectedLibIdx = userLibIdx;
        }
        const copy = JSON.parse(JSON.stringify(source));
        copy.name += " Copy";
        targetLib.patches.push(copy);
        this.selectedPresetIdx = targetLib.patches.length - 1;
        this.saveData();
        this.render();
    },
    deletePreset() {
        const lib = this.data.libraries[this.selectedLibIdx];
        if (this.selectedPresetIdx < 0 || !lib) return;
        if (lib.name.toUpperCase() === "FACTORY") {
            alert("Cannot delete Factory presets.");
            return;
        }
        if (confirm(`Delete preset "${lib.patches[this.selectedPresetIdx].name}"?`)) {
            lib.patches.splice(this.selectedPresetIdx, 1);
            this.selectedPresetIdx = -1;
            this.saveData();
            this.render();
        }
    },
    async saveSynthToPreset() {
        const lib = this.data.libraries[this.selectedLibIdx];
        if (this.selectedPresetIdx < 0 || !lib) return;
        if (lib.name.toUpperCase() === "FACTORY") {
            this.showSaveAsModal();
            return;
        }
        try {
            console.log("[JUNiO] Saving Current Sound (Overwrite)...");
            if (window.juce && juce.savePresetDetailed) {
                await juce.savePresetDetailed(this.selectedLibIdx, this.selectedPresetIdx);
                updateLCD("SOUND OVERWRITTEN", true);
                alert("SOUND SAVED: Synthesizer knob positions have been written into the current slot.");
            } else {
                await juce.menuAction('handleSavePreset');
                updateLCD("SOUND SAVED", true);
            }
        } catch (e) {
            console.error("Save failed", e);
            alert("SAVE FAILED: Could not persist sound to engine.");
        }
    }
});
