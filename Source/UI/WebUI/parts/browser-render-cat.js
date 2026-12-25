// parts/browser-render-cat.js — PresetBrowser: render y categorías.
// Cargado antes de browser.js (facade). < 200 L.
Object.assign(window.PresetBrowser, {
    render() {
        this.renderCategories();
        this.renderLibraries();
        this.renderPresets();
        this.updateButtons();
    },
    renderCategories() {
        const list = document.getElementById('cat-list');
        if (!list) return;
        const system = ["All", "RAM", "Factory", "User", "WIP", "Favorites"];
        const custom = this.data.categories || [];
        const seen = new Set();
        let html = '';
        [...system, ...custom].forEach(cat => {
            if (seen.has(cat)) return;
            seen.add(cat);
            const active = this.currentCategory === cat ? 'active' : '';
            html += `<li class="${active}" data-cat="${cat}" onclick="PresetBrowser.selectCategory('${cat}')">${cat}</li>`;
        });
        list.innerHTML = html;
    },
    selectCategory(cat) {
        this.currentCategory = cat;
        this.selectedLibIdx = 0;
        if (this.currentCategory !== 'All') {
            const firstVisible = this.data.libraries.findIndex(lib => {
                const name = lib.name.toUpperCase();
                if (this.currentCategory === 'Factory') return name.includes('FACTORY');
                if (this.currentCategory === 'RAM') return name.includes('INTERNAL RAM') || name.includes('RAM');
                if (this.currentCategory === 'User') return name.includes('USER') || (!name.includes('FACTORY') && !name.includes('RAM'));
                if (this.currentCategory === 'WIP') return name.includes('WIP');
                if (this.currentCategory === 'Favorites') return lib.patches.some(p => p.favorite);
                return lib.category === this.currentCategory;
            });
            if (firstVisible >= 0) this.selectedLibIdx = firstVisible;
        }
        this.render();
    }
});
