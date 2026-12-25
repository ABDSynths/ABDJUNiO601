// parts/browser-core.js — PresetBrowser: datos, init, setupListeners.
// Cargado antes de browser.js (facade). < 200 L.
window.PresetBrowser = {
    data: { libraries: [] },
    selectedLibIdx: 0,
    selectedPresetIdx: -1,
    currentCategory: 'All',
    searchQuery: '',
    pendingSaveAsName: null,
    sortColumn: 'name',
    sortAscending: true,

    async init() {
        console.log("PresetBrowser: Initializing...");
        this.setupListeners();
        try {
            const response = await juce.getBrowserData();
            if (response) {
                this.data = response;
                this.render();
            }
        } catch (e) {
            console.error("PresetBrowser: Failed to load data", e);
        }
    },

    setupListeners() {
        if (window.listenEvent) {
            window.listenEvent("onPresetListUpdate", async (data) => {
                console.log("PresetBrowser: Received Reactive Update", data);
                if (this.pendingUserLibrarySwitch || this.pendingSaveAsName) {
                    const response = await juce.getBrowserData();
                    if (response) this.data = response;
                    if (this.pendingSaveAsName) {
                        console.log("[JUNiO] Auto-selecting new preset:", this.pendingSaveAsName);
                        const userIdx = this.data.libraries.findIndex(l => l.name.toUpperCase() === "USER");
                        if (userIdx >= 0) {
                            this.selectedLibIdx = userIdx;
                            const prstIdx = this.data.libraries[userIdx].patches.findIndex(p => p.name === this.pendingSaveAsName);
                            if (prstIdx >= 0) {
                                this.selectedPresetIdx = prstIdx;
                                this.pendingSaveAsName = null;
                                this.pendingUserLibrarySwitch = false;
                                this.currentCategory = "User";
                            }
                        }
                    } else if (this.pendingUserLibrarySwitch) {
                        const userIdx = this.data.libraries.findIndex(l => l.name.toUpperCase() === "USER");
                        if (userIdx >= 0) this.selectedLibIdx = userIdx;
                        this.pendingUserLibrarySwitch = false;
                    } else {
                        const currentLib = this.data.libraries[this.selectedLibIdx];
                        if (currentLib && this.selectedPresetIdx >= 0 && data.currentPresetIndex !== undefined) {
                        }
                    }
                    this.render();
                    setTimeout(() => {
                        const active = document.querySelector('.preset-item.active');
                        if (active) active.scrollIntoView({ behavior: 'smooth', block: 'nearest' });
                    }, 100);
                    return;
                }
                if (data.items && data.currentLibrary) {
                    const targetLibIdx = this.data.libraries.findIndex(l => l.name === data.currentLibrary);
                    if (targetLibIdx >= 0) {
                        const lib = this.data.libraries[targetLibIdx];
                        lib.patches = data.items;
                        if (targetLibIdx === this.selectedLibIdx) {
                            if (typeof data.currentPresetIndex === 'number')
                                this.selectedPresetIdx = data.currentPresetIndex;
                            this.renderPresets();
                            this.updateButtons();
                        }
                    }
                }
            });
            window.listenEvent("onImportResult", async (data) => {
                console.log("PresetBrowser: Received Import Result", data);
                if (data && data.message) {
                    showNotification(data.message, data.success ? 'success' : 'error');
                }
                if (data && data.success) {
                    const response = await juce.getBrowserData();
                    if (response) {
                        this.data = response;
                        this.render();
                    }
                }
            });
        }
        const search = document.getElementById('browser-search');
        if (search) {
            search.oninput = (e) => {
                this.searchQuery = e.target.value.toLowerCase();
                this.renderPresets();
            };
        }
        document.getElementById('cat-list').onkeydown = (e) => this.handleListKeydown(e, 'category');
        document.getElementById('lib-list').onkeydown = (e) => this.handleListKeydown(e, 'library');
        document.getElementById('preset-list').onkeydown = (e) => this.handleListKeydown(e, 'preset');
        const attach = (id, fn) => {
            const el = document.getElementById(id);
            if (el) el.onclick = fn;
        };
        attach('lib-edit-btn', () => this.editLibrary());
        attach('lib-delete-btn', () => this.deleteLibrary());
        attach('preset-add-btn', () => this.addPreset());
        attach('preset-dup-btn', () => this.duplicatePreset());
        attach('preset-move-btn', () => this.movePresetToLibrary());
        attach('preset-delete-btn', () => this.deletePreset());
        attach('preset-write-btn', () => this.saveSynthToPreset());
        attach('preset-saveas-btn', () => this.showSaveAsModal());
        const updateBtn = document.querySelector('.meta-actions button[onclick*="applyMetadata"]');
        if (updateBtn) updateBtn.onclick = () => this.applyMetadata();
    }
};
