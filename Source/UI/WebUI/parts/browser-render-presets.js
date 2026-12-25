// parts/browser-render-presets.js — PresetBrowser: renderPresets y selectPreset.
// Cargado antes de browser.js (facade). < 200 L.
Object.assign(window.PresetBrowser, {
    renderPresets() {
        const list = document.getElementById('preset-list');
        if (!list) return;
        const lib = this.data.libraries[this.selectedLibIdx];
        if (!lib) return;
        const prevSelectedName = this.selectedPresetIdx >= 0 && lib.patches[this.selectedPresetIdx]
            ? lib.patches[this.selectedPresetIdx].name : null;
        const filtered = [];
        lib.patches.forEach((p, idx) => {
            const tagsStr = Array.isArray(p.tags) ? p.tags.join(', ') : (p.tags || '');
            const matchesSearch = !this.searchQuery ||
                p.name.toLowerCase().includes(this.searchQuery) ||
                (p.author && p.author.toLowerCase().includes(this.searchQuery)) ||
                tagsStr.toLowerCase().includes(this.searchQuery);
            let matchesCat = true;
            const libName = (lib.name || '').toUpperCase();
            if (this.currentCategory === 'Favorites') matchesCat = !!p.favorite;
            else if (this.currentCategory === 'WIP') matchesCat = libName.includes('WIP');
            else if (this.currentCategory === 'User') {
                matchesCat = (p.category === 'User') || (!libName.includes('FACTORY') && !libName.includes('RAM') && !libName.includes('WIP'));
            }
            else if (this.currentCategory === 'RAM') {
                matchesCat = (p.category === 'RAM') || libName.includes('RAM');
            }
            else if (this.currentCategory === 'Factory') {
                matchesCat = (p.category === 'Factory') || libName.includes('FACTORY');
            }
            else if (this.currentCategory !== 'All') {
                matchesCat = p.category === this.currentCategory;
            }
            if (matchesSearch && matchesCat) {
                filtered.push({ patch: p, origIdx: idx });
            }
        });
        filtered.sort((a, b) => {
            let cmp = 0;
            switch (this.sortColumn) {
                case 'name':
                    cmp = a.patch.name.localeCompare(b.patch.name);
                    break;
                case 'category':
                    cmp = (a.patch.category || '').localeCompare(b.patch.category || '');
                    if (cmp === 0) cmp = a.patch.name.localeCompare(b.patch.name);
                    break;
                case 'library':
                    cmp = (lib.name || '').localeCompare(lib.name || '');
                    if (cmp === 0) cmp = a.patch.name.localeCompare(b.patch.name);
                    break;
                case 'favorite':
                    cmp = (b.patch.favorite ? 1 : 0) - (a.patch.favorite ? 1 : 0);
                    if (cmp === 0) cmp = a.patch.name.localeCompare(b.patch.name);
                    break;
            }
            return this.sortAscending ? cmp : -cmp;
        });
        list.innerHTML = '';
        let restoredIdx = -1;
        filtered.forEach((item, displayIdx) => {
            const p = item.patch;
            const origIdx = item.origIdx;
            if (prevSelectedName && p.name === prevSelectedName) {
                restoredIdx = displayIdx;
                this.selectedPresetIdx = origIdx;
            }
            const li = document.createElement('li');
            li.className = 'preset-item';
            li.dataset.origIdx = origIdx;
            if (this.selectedPresetIdx === origIdx || restoredIdx === displayIdx) {
                li.classList.add('active');
            }
            const leftSide = document.createElement('div');
            leftSide.className = 'preset-item-left';
            const nameSpan = document.createElement('span');
            nameSpan.className = 'preset-name';
            nameSpan.textContent = p.name;
            leftSide.appendChild(nameSpan);
            const catSpan = document.createElement('span');
            catSpan.className = 'preset-cat-label';
            catSpan.textContent = p.category || '';
            leftSide.appendChild(catSpan);
            if (typeof p.originGroup === 'number' && p.originGroup >= 0) {
                const groupLetter = String.fromCharCode('A'.charCodeAt(0) + p.originGroup);
                const badge = document.createElement('span');
                badge.className = 'preset-origin-badge';
                badge.textContent = groupLetter + '-' + p.originBank + '-' + p.originPatch;
                leftSide.appendChild(badge);
            }
            const favBtn = document.createElement('span');
            favBtn.className = 'preset-fav-btn' + (p.favorite ? ' active' : '');
            favBtn.textContent = '★';
            favBtn.onclick = (e) => this.toggleFavorite(e, this.selectedLibIdx, origIdx);
            li.appendChild(leftSide);
            li.appendChild(favBtn);
            li.onclick = (e) => {
                if (e.target.classList.contains('preset-fav-btn')) return;
                this.selectPreset(origIdx);
            };
            li.ondblclick = (e) => {
                if (e.target.classList.contains('preset-fav-btn')) return;
                this.selectPreset(origIdx);
                hideBrowser();
            };
            list.appendChild(li);
        });
        const countLabel = document.getElementById('preset-count-label');
        if (countLabel) countLabel.innerText = filtered.length + ' Presets';
    },
    selectPreset(idx) {
        this.selectedPresetIdx = idx;
        const lib = this.data.libraries[this.selectedLibIdx];
        const p = lib.patches[idx];
        if (window.juce && juce.loadLibraryPreset) {
            juce.loadLibraryPreset(this.selectedLibIdx, idx);
        } else {
            juce.loadPreset(idx);
        }
        document.getElementById('meta-name').value = p.name;
        document.getElementById('meta-author').value = p.author || '';
        document.getElementById('meta-category').value = p.category || 'Bass';
        document.getElementById('meta-tags').value = p.tags || '';
        document.getElementById('meta-notes').value = p.notes || '';
        const dateVal = p.date && p.date !== '--/--/----' ? p.date : new Date().toLocaleDateString();
        document.getElementById('meta-date').innerText = 'Created: ' + dateVal;
        this.renderPresets();
    }
});
