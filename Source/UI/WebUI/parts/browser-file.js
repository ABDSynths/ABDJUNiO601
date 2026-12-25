// parts/browser-file.js — PresetBrowser: operaciones de archivo y cinta.
// Cargado antes de browser.js (facade). < 200 L.
Object.assign(window.PresetBrowser, {
    async exportLibrary() {
        const lib = this.data.libraries[this.selectedLibIdx];
        if (!lib) return;
        try {
            await juce.exportBank(lib);
        } catch (e) {
            console.error("Export failed", e);
        }
    },
    async importLibrary() {
        try {
            await juce.menuAction('handleImportJson');
        } catch (e) {
            console.error("Import failed", e);
        }
    },
    async saveTape() {
        const lib = this.data.libraries[this.selectedLibIdx];
        if (!lib) return;
        try {
            await juce.menuAction('handleSaveTape');
            updateLCD("TAPE SAVED", true);
        } catch (e) { console.error("Save Tape failed", e); }
    },
    async loadTape() {
        const lib = this.data.libraries[this.selectedLibIdx];
        if (!lib) return;
        try {
            await juce.menuAction('handleLoadTape');
            this.init();
        } catch (e) { console.error("Load Tape failed", e); }
    }
});
