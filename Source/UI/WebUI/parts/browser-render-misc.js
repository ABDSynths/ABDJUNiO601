// parts/browser-render-misc.js — PresetBrowser: favorite, metadata, switchAB, copyAB.
// Cargado antes de browser.js (facade). < 200 L.
Object.assign(window.PresetBrowser, {
    async toggleFavorite(event, libIdx, prstIdx) {
        event.stopPropagation();
        const p = this.data.libraries[libIdx].patches[prstIdx];
        p.favorite = !p.favorite;
        try {
            await juce.setFavorite(libIdx, prstIdx, p.favorite);
            this.renderPresets();
        } catch (e) {
            console.error("Failed to set favorite", e);
        }
    },
    async applyMetadata() {
        const lib = this.data.libraries[this.selectedLibIdx];
        if (!lib || this.selectedPresetIdx < 0 || lib.name.toUpperCase() === "FACTORY") return;
        const nameInput = document.getElementById('meta-name');
        const name = nameInput ? nameInput.value.trim() : "";
        const author = document.getElementById('meta-author') ? document.getElementById('meta-author').value : "";
        const cat = document.getElementById('meta-category') ? document.getElementById('meta-category').value : "User";
        const tags = document.getElementById('meta-tags') ? document.getElementById('meta-tags').value : "";
        const notes = document.getElementById('meta-notes') ? document.getElementById('meta-notes').value : "";
        try {
            const p = lib.patches[this.selectedPresetIdx];
            if (name) p.name = name;
            p.author = author;
            p.tags = tags;
            p.notes = notes;
            p.category = cat;
            await juce.updateMetadata(this.selectedLibIdx, this.selectedPresetIdx, name, author, tags, notes);
            this.render();
            updateLCD("METADATA SAVED", true);
            alert("METADATA UPDATED: Only text information (Name, Author, Tags) has been updated. The sound remains unchanged.");
        } catch (e) {
            console.error("Metadata save failed", e);
            alert("METADATA FAILED: Could not update text info.");
        }
    },
    async switchAB(slot) {
        await juce.switchAB(slot);
        document.getElementById('btn-slot-a').classList.toggle('active', slot === 0);
        document.getElementById('btn-slot-b').classList.toggle('active', slot === 1);
        updateLCD("SLOT " + (slot === 0 ? "A" : "B") + " ACTIVE", true);
    },
    async copyAB() {
        await juce.copyAB();
        updateLCD("COPIED TO ALTERNATE", true);
    }
});
