// parts/browser-nav.js — PresetBrowser: sort, mover presets, teclado de listas.
// Cargado antes de browser.js (facade). < 200 L.
Object.assign(window.PresetBrowser, {
    sortBy(column) {
        if (this.sortColumn === column) {
            this.sortAscending = !this.sortAscending;
        } else {
            this.sortColumn = column;
            this.sortAscending = true;
        }
        document.querySelectorAll('.preset-col-headers .col-sort').forEach(el => {
            const col = el.getAttribute('data-sort');
            el.classList.toggle('active', col === column);
            el.classList.toggle('asc', col === column && this.sortAscending);
            el.classList.toggle('desc', col === column && !this.sortAscending);
            const arrow = el.querySelector('.sort-arrow');
            if (arrow) {
                arrow.textContent = col === column ? (this.sortAscending ? '▲' : '▼') : '';
            }
        });
        this.renderPresets();
    },
    movePreset(dir) {
        const lib = this.data.libraries[this.selectedLibIdx];
        if (this.selectedPresetIdx < 0 || !lib) return;
        if (lib.name.toUpperCase() === "FACTORY") return;
        const targetIdx = this.selectedPresetIdx + dir;
        if (targetIdx < 0 || targetIdx >= lib.patches.length) return;
        const temp = lib.patches[this.selectedPresetIdx];
        lib.patches[this.selectedPresetIdx] = lib.patches[targetIdx];
        lib.patches[targetIdx] = temp;
        this.selectedPresetIdx = targetIdx;
        this.saveData();
        this.render();
    },
    movePresetToLibrary() {
        const lib = this.data.libraries[this.selectedLibIdx];
        if (this.selectedPresetIdx < 0 || !lib) return;
        const targetLibName = prompt("Enter target library name (Exact match):");
        if (!targetLibName) return;
        const targetLibIdx = this.data.libraries.findIndex(l => l.name.toLowerCase() === targetLibName.toLowerCase());
        if (targetLibIdx < 0) {
            alert("Target library not found.");
            return;
        }
        if (this.data.libraries[targetLibIdx].name.toUpperCase() === "FACTORY") {
            alert("Cannot move presets TO Factory library.");
            return;
        }
        const preset = lib.patches[this.selectedPresetIdx];
        if (lib.name.toUpperCase() === "FACTORY") {
            this.data.libraries[targetLibIdx].patches.push(JSON.parse(JSON.stringify(preset)));
        } else {
            this.data.libraries[targetLibIdx].patches.push(preset);
            lib.patches.splice(this.selectedPresetIdx, 1);
            this.selectedPresetIdx = -1;
        }
        this.selectedLibIdx = targetLibIdx;
        this.saveData();
        this.render();
    },
    handleListKeydown(e, type) {
        if (e.key === 'Escape') {
            hideBrowser();
            return;
        }
        if (type === 'preset') {
            if (e.key === 'Enter' || e.key === ' ') {
                e.preventDefault();
                const active = document.querySelector('#preset-list .active');
                if (active) active.click();
                return;
            }
        }
        if (e.key === 'ArrowDown' || e.key === 'ArrowUp') {
            e.preventDefault();
            const listId = type === 'category' ? '#cat-list' : type === 'library' ? '#lib-list' : '#preset-list';
            const items = Array.from(document.querySelectorAll(listId + ' li'));
            if (items.length === 0) return;
            const currentIdx = items.findIndex(li => li.classList.contains('active'));
            let nextIdx = currentIdx + (e.key === 'ArrowDown' ? 1 : -1);
            if (type === 'preset') {
                nextIdx = Math.max(0, Math.min(nextIdx, items.length - 1));
            } else {
                if (nextIdx < 0) nextIdx = items.length - 1;
                if (nextIdx >= items.length) nextIdx = 0;
            }
            if (nextIdx >= 0 && nextIdx < items.length) {
                items[nextIdx].click();
                setTimeout(() => {
                    const active = document.querySelector(listId + ' .active');
                    if (active) active.scrollIntoView({ block: 'nearest' });
                }, 0);
            }
        }
    }
});
