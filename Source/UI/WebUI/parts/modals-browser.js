// parts/modals-browser.js — Template HTML del modal Preset Browser.
// Cargado antes de modals.js (facade). < 200 L.
const MODAL_BROWSER = `
        <div class="browser-container">
            <div class="browser-header">
                <div class="browser-title-zone">
                    <span class="browser-title">PRESET BROWSER</span>
                    <div id="browser-status-badges">
                        <div class="badge-unit"><div class="badge" id="badge-lc">LC</div><div class="badge-lbl">MIDI</div></div>
                        <div class="badge-unit"><div class="badge" id="badge-ab">A</div><div class="badge-lbl">SLOT</div></div>
                        <div class="badge-unit"><div class="badge" id="badge-wip">0</div><div class="badge-lbl">WIP</div></div>
                    </div>
                </div>
                <div class="browser-search-zone">
                    <input type="text" id="browser-search" placeholder="Search presets, authors, tags...">
                    <button class="close-btn" onclick="hideBrowser()">&times;</button>
                </div>
            </div>
            <div class="browser-main">
                <div class="browser-pane" id="pane-categories">
                    <div class="pane-header">
                        CATEGORIES
                        <div class="pane-actions">
                            <button class="icon-btn" onclick="PresetBrowser.addCategory()" title="Add Category">+</button>
                            <button class="icon-btn" onclick="PresetBrowser.editCategory()" title="Edit Selected">✎</button>
                            <button class="icon-btn" onclick="PresetBrowser.deleteCategory()" title="Delete Selected">×</button>
                        </div>
                    </div>
                    <ul class="pane-list styled-scroll" id="cat-list" tabindex="0">
                        <li class="active" data-cat="All">All</li>
                        <li data-cat="Factory">Factory</li>
                        <li data-cat="User">User</li>
                        <li data-cat="WIP">WIP (Work in Progress)</li>
                        <li data-cat="Favorites">Favorites</li>
                    </ul>
                </div>
                <div class="browser-pane" id="pane-libraries">
                    <div class="pane-header">
                        LIBRARIES / BANKS
                        <div class="pane-actions">
                            <button class="icon-btn" onclick="PresetBrowser.addLibrary()" title="Add Library">+</button>
                            <button class="icon-btn" id="lib-edit-btn" onclick="PresetBrowser.editLibrary()" title="Rename Library">✎</button>
                            <button class="icon-btn" id="lib-delete-btn" onclick="PresetBrowser.deleteLibrary()" title="Delete Library">×</button>
                        </div>
                    </div>
                    <ul class="pane-list styled-scroll" id="lib-list" tabindex="0"></ul>
                    <div class="pane-footer-actions bank-ops-grid">
                        <button class="footer-action-btn" onclick="juce.menuAction('handleImportSysex')">IMPORT PRESET/S</button>
                        <button class="footer-action-btn" onclick="PresetBrowser.importLibrary()">IMPORT .JSON</button>
                        <button class="footer-action-btn" onclick="PresetBrowser.exportLibrary()">EXPORT .JSON</button>
                        <button class="footer-action-btn" id="btn-save-tape" onclick="PresetBrowser.saveTape()">SAVE TAPE (.WAV)</button>
                        <button class="footer-action-btn" id="btn-load-tape" onclick="PresetBrowser.loadTape()">LOAD TAPE (.WAV)</button>
                    </div>
                </div>
                <div class="browser-pane" id="pane-presets">
                    <div class="pane-header">
                        PRESETS
                        <div class="pane-actions">
                            <button class="icon-btn" id="preset-add-btn" onclick="PresetBrowser.addPreset()" title="New Preset">+</button>
                            <button class="icon-btn" id="preset-dup-btn" onclick="PresetBrowser.duplicatePreset()" title="Duplicate Selected">⧉</button>
                            <button class="icon-btn" id="preset-move-btn" onclick="PresetBrowser.movePresetToLibrary()" title="Move to another Bank">➔</button>
                            <button class="icon-btn" onclick="PresetBrowser.movePreset(-1)" title="Move Up">▲</button>
                            <button class="icon-btn" onclick="PresetBrowser.movePreset(1)" title="Move Down">▼</button>
                            <button class="icon-btn" id="preset-delete-btn" onclick="PresetBrowser.deletePreset()" title="Delete Selected">×</button>
                        </div>
                    </div>
                    <div class="preset-col-headers">
                        <span class="col-sort active asc" data-sort="name" onclick="PresetBrowser.sortBy('name')">NAME <span class="sort-arrow">▼</span></span>
                        <span class="col-sort" data-sort="category" onclick="PresetBrowser.sortBy('category')">CAT <span class="sort-arrow"></span></span>
                        <span class="col-sort" data-sort="library" onclick="PresetBrowser.sortBy('library')">LIB <span class="sort-arrow"></span></span>
                        <span class="col-sort col-fav" data-sort="favorite" onclick="PresetBrowser.sortBy('favorite')">★ <span class="sort-arrow"></span></span>
                    </div>
                    <ul class="pane-list styled-scroll" id="preset-list" tabindex="0"></ul>
                    <div class="pane-footer-actions">
                        <div class="preset-count" id="preset-count-label">0 Presets</div>
                    </div>
                </div>
                <div id="pane-info">
                    <div class="info-header">METADATA</div>
                    <div class="info-content">
                        <div class="meta-row"><label>Name</label><input type="text" id="meta-name" readonly></div>
                        <div class="meta-row"><label>Author</label><input type="text" id="meta-author"></div>
                        <div class="meta-row"><label>Category</label>
                            <select id="meta-category"><option>Bass</option><option>Lead</option><option>Pad</option><option>Strings</option><option>Brass</option><option>FX</option><option>Keys</option><option>Organ</option><option>Arp</option><option>User</option></select>
                        </div>
                        <div class="meta-row"><label>Tags</label><input type="text" id="meta-tags" placeholder="80s, analog, warm..."></div>
                        <div class="meta-row stack"><label>Notes</label><textarea id="meta-notes" class="styled-scroll"></textarea></div>
                        <div class="meta-footer-info"><span id="meta-date">Created: --/--/----</span></div>
                        <div class="meta-actions">
                            <button class="footer-action-btn primary" onclick="PresetBrowser.applyMetadata()">UPDATE METADATA</button>
                            <button class="footer-action-btn" id="preset-saveas-btn" onclick="PresetBrowser.showSaveAsModal()">SAVE AS...</button>
                            <button class="footer-action-btn" id="preset-write-btn" onclick="PresetBrowser.saveSynthToPreset()">SAVE CURRENT SOUND (WRITE)</button>
                        </div>
                    </div>
                    <div class="ab-compare-zone">
                        <div class="ab-header">A/B COMPARE</div>
                        <div class="ab-buttons">
                            <button id="btn-slot-a" class="ab-btn active" onclick="PresetBrowser.switchAB(0)">SLOT A</button>
                            <button id="btn-slot-b" class="ab-btn" onclick="PresetBrowser.switchAB(1)">SLOT B</button>
                            <button id="btn-copy-ab" class="ab-btn" onclick="PresetBrowser.copyAB()">COPY A➔B</button>
                        </div>
                    </div>
                </div>
            </div>
            <div class="browser-footer">
                <div class="footer-right" style="width: 100%; display: flex; justify-content: flex-end; padding: 10px 20px;">
                    <button class="footer-btn cancel" onclick="hideBrowser()">CLOSE</button>
                </div>
            </div>
        </div>
    `;
