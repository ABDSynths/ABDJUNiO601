// parts/browser-crud.js — PresetBrowser: CRUD de categorías y librerías.
// Cargado antes de browser.js (facade). < 200 L.
Object.assign(window.PresetBrowser, {
    async saveData() {
        try {
            await juce.setBrowserData(this.data);
            console.log("PresetBrowser: Data saved successfully");
        } catch (e) {
            console.error("PresetBrowser: Failed to save data", e);
            alert("Error saving data to engine.");
        }
    },
    addCategory() {
        const name = prompt("Enter new category name:");
        if (!name || name.trim() === "") return;
        const cat = name.trim();
        if (["All", "Factory", "User", "WIP", "Favorites"].includes(cat)) {
            alert("Invalid category name (reserved).");
            return;
        }
        if (!this.data.categories) this.data.categories = [];
        if (!this.data.categories.includes(cat)) {
            this.data.categories.push(cat);
            this.saveData();
            this.render();
        }
    },
    editCategory() {
        if (["All", "Factory", "User", "WIP", "Favorites"].includes(this.currentCategory)) {
            alert("Cannot rename system categories.");
            return;
        }
        const newName = prompt("Rename category:", this.currentCategory);
        if (!newName || newName.trim() === "" || newName === this.currentCategory) return;
        const oldName = this.currentCategory;
        const updatedName = newName.trim();
        if (this.data.categories) {
            const idx = this.data.categories.indexOf(oldName);
            if (idx >= 0) this.data.categories[idx] = updatedName;
        }
        this.data.libraries.forEach(lib => {
            if (lib.category === oldName) lib.category = updatedName;
        });
        this.currentCategory = updatedName;
        this.saveData();
        this.render();
    },
    deleteCategory() {
        if (["All", "Factory", "User", "WIP", "Favorites"].includes(this.currentCategory)) {
            alert("Cannot delete system categories.");
            return;
        }
        const hasLibs = this.data.libraries.some(lib => lib.category === this.currentCategory);
        if (hasLibs) {
            alert("Cannot delete category containing libraries. Move or delete libraries first.");
            return;
        }
        if (confirm(`Delete category "${this.currentCategory}"?`)) {
            if (this.data.categories) {
                this.data.categories = this.data.categories.filter(c => c !== this.currentCategory);
            }
            this.currentCategory = "All";
            this.saveData();
            this.render();
        }
    },
    addLibrary() {
        let cat = this.currentCategory;
        if (cat === "All" || cat === "Factory" || cat === "Favorites") cat = "User";
        const name = prompt(`Enter new library name for category "${cat}":`);
        if (!name || name.trim() === "") return;
        this.data.libraries.push({
            name: name.trim(),
            category: cat,
            patches: []
        });
        this.selectedLibIdx = this.data.libraries.length - 1;
        this.selectedPresetIdx = -1;
        this.saveData();
        this.render();
    },
    editLibrary() {
        const lib = this.data.libraries[this.selectedLibIdx];
        if (!lib) return;
        if (lib.name.toUpperCase() === "FACTORY") {
            alert("Cannot edit Factory library.");
            return;
        }
        const newName = prompt("Rename library:", lib.name);
        if (!newName || newName.trim() === "" || newName === lib.name) return;
        lib.name = newName.trim();
        this.saveData();
        this.render();
    },
    deleteLibrary() {
        const lib = this.data.libraries[this.selectedLibIdx];
        if (!lib) return;
        if (lib.name.toUpperCase() === "FACTORY") {
            alert("Cannot delete Factory library.");
            return;
        }
        if (lib.patches && lib.patches.length > 0) {
            alert("Cannot delete library containing presets. Delete presets first.");
            return;
        }
        if (confirm(`Delete library "${lib.name}"?`)) {
            this.data.libraries.splice(this.selectedLibIdx, 1);
            this.selectedLibIdx = 0;
            this.selectedPresetIdx = -1;
            this.saveData();
            this.render();
        }
    }
});
