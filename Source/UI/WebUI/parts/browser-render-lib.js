// parts/browser-render-lib.js — PresetBrowser: selectLib, renderLibraries, updateButtons.
// Cargado antes de browser.js (facade). < 200 L.
Object.assign(window.PresetBrowser, {
    async selectLib(idx) {
        this.selectedLibIdx = idx;
        this.selectedPresetIdx = -1;
        const lib = this.data.libraries[idx];
        if (lib) {
            const name = lib.name.toUpperCase();
            const isFact = name.includes('FACTORY');
            const isUser = name.includes('USER') || (!name.includes('FACTORY') && !name.includes('RAM'));
            if (this.currentCategory === 'Factory' && !isFact) this.currentCategory = 'All';
            if (this.currentCategory === 'User' && !isUser) this.currentCategory = 'All';
        }
        const presetList = document.getElementById('preset-list');
        if (presetList) {
            presetList.innerHTML = '<li style="pointer-events: none; flex-direction: column; justify-content: center; opacity: 0.7; height: 100%; display: flex; align-items: center; font-style: italic; color: #888;">Loading bank presets...<div class="preset-browser-spinner"></div></li>';
        }
        updateLCD("LOADING BANK...", true);
        document.body.style.cursor = 'wait';
        await new Promise(resolve => setTimeout(resolve, 50));
        try {
            if (window.juce) await juce.selectLibrary(idx);
        } catch (e) {
            console.warn("Native selectLibrary fails", e);
        } finally {
            document.body.style.cursor = '';
        }
        this.render();
    },
    renderLibraries() {
        const list = document.getElementById('lib-list');
        if (!list) return;
        list.innerHTML = '';
        this.data.libraries.forEach((lib, idx) => {
            let shouldShow = true;
            const name = lib.name.toUpperCase();
            if (this.currentCategory === 'Factory') shouldShow = name.includes('FACTORY');
            else if (this.currentCategory === 'RAM') shouldShow = name.includes('INTERNAL RAM') || name.includes('RAM');
            else if (this.currentCategory === 'User') shouldShow = name.includes('USER') || (!name.includes('FACTORY') && !name.includes('RAM'));
            else if (this.currentCategory === 'WIP') shouldShow = name.includes('WIP');
            else if (this.currentCategory === 'Favorites') {
                shouldShow = lib.patches.some(p => p.favorite);
            } else if (this.currentCategory !== 'All') {
                shouldShow = lib.category === this.currentCategory;
            }
            if (!shouldShow) return;
            const li = document.createElement('li');
            li.innerHTML = `<span>${lib.name}</span> <small style="opacity:0.5; font-size:9px;">${lib.category || ''}</small>`;
            if (this.selectedLibIdx === idx) li.classList.add('active');
            li.onclick = () => this.selectLib(idx);
            list.appendChild(li);
        });
    },
    updateButtons() {
        const lib = this.data.libraries[this.selectedLibIdx];
        if (!lib) return;
        const isFactory = lib.name.toUpperCase() === "FACTORY";
        document.getElementById('lib-edit-btn').style.display = isFactory ? 'none' : 'block';
        document.getElementById('lib-delete-btn').style.display = isFactory ? 'none' : 'block';
        document.getElementById('preset-add-btn').style.display = isFactory ? 'none' : 'block';
        document.getElementById('preset-delete-btn').style.display = isFactory ? 'none' : 'block';
        const writeBtn = document.getElementById('preset-write-btn');
        if (writeBtn) {
            writeBtn.style.display = isFactory ? 'none' : 'block';
            writeBtn.innerText = "SAVE CURRENT SOUND (WRITE)";
        }
        const countLabel = document.getElementById('preset-count-label');
        if (countLabel) {
            countLabel.innerText = `${lib.patches.length} Presets`;
        }
        const metaFields = ['meta-name', 'meta-author', 'meta-category', 'meta-tags', 'meta-notes'];
        metaFields.forEach(id => {
            const el = document.getElementById(id);
            if (el) el.readOnly = isFactory;
        });
        const saveAsBtn = document.getElementById('preset-saveas-btn');
        if (saveAsBtn) saveAsBtn.style.display = 'block';
        const updateBtn = document.querySelector('.meta-actions .footer-action-btn:not(.primary):not(#preset-saveas-btn)');
        if (updateBtn) updateBtn.style.display = isFactory ? 'none' : 'block';
    }
});
