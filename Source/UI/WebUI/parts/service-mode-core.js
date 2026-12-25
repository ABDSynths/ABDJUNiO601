// parts/service-mode-core.js — ServiceMode core: init, refreshParams, render.
// Cargado antes de service.js (facade). < 200 L.
const ServiceMode = {
    params: [],
    showAllParams: false,

    toggleShowAllParams(checked) {
        this.showAllParams = checked;
        this.renderParams();
    },

    async init() {
        if (isWasmStandaloneMode()) {
            console.log("ServiceMode: modo standalone WASM detectado, ocultando panel");
            const container = document.getElementById('service-params-list');
            if (container) container.closest('.settings-content').classList.add('hidden');
            const calTab = document.querySelector('.tab-btn.active[onclick*="calibration"]');
            if (calTab) calTab.classList.add('hidden');
            return;
        }
        try {
            await this.refreshParams();
        } catch (e) {
            console.error("ServiceMode: refresh fallido, sigo con las voces", e);
        }
        this.renderVoices();
    },

    async refreshParams() {
        console.log("ServiceMode: Refreshing params...");
        try {
            this.params = await juce.getCalibrationParams();
            if (!this.params) this.params = [];
            console.log(`ServiceMode: Loaded ${this.params.length} params`);
            this.params.forEach(p => {
                paramValuesCache[p.id] = p.currentValue;
            });
            const skinParam = this.params.find(p => p.id === 'skinType');
            if (skinParam) {
                applySkinTheme(skinParam.currentValue);
            }
        } catch (e) {
            console.error("Failed to get calibration params:", e);
            this.params = [];
        }
        this.renderParams();
        this.renderCategory("GENERAL", "general-params-list");
        if (typeof requestCustomTableState === 'function') requestCustomTableState();
    },

    renderParams() {
        const container = document.getElementById('service-params-list');
        if (!container) return;
        container.innerHTML = '';
        const categories = ["LFO", "DCO", "HPF", "VCF", "VCA", "ADSR", "CHORUS", "THERMAL", "AGING", "SYSTEM"].concat(
            getCompiledTargetModel() === 0 ? ["SPACE ECHO"] : []
        );
        categories.forEach(cat => {
            this.internalRenderCategory(cat, container);
        });
        console.log("ServiceMode: Params refreshed and rendered to", container.id);
    },

    renderCategory(cat, containerId) {
        const container = document.getElementById(containerId);
        if (!container) return;
        container.innerHTML = '';
        this.internalRenderCategory(cat, container);
    }
};
