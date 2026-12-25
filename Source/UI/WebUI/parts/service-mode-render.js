// parts/service-mode-render.js — ServiceMode.internalRenderCategory y renderVoices.
// Cargado antes de service.js (facade). < 200 L.
ServiceMode.internalRenderCategory = function(cat, container) {
    const catModelParams = {
        "LFO": "modelPoly", "DCO": "modelDCO", "HPF": "modelHPF",
        "VCF": "modelVCF", "VCA": "modelPoly", "ADSR": "modelADSR",
        "CHORUS": "modelChorus"
    };
    const modelParamId = catModelParams[cat];
    let activeSuffix = '';
    if (modelParamId) {
        const modelVal = paramValuesCache[modelParamId] !== undefined ? paramValuesCache[modelParamId] : 1.0;
        if (modelVal === 0.0) activeSuffix = '_J6';
        else if (modelVal === 0.5) activeSuffix = '_J60';
        else activeSuffix = '_J106';
    }
    const profile = paramValuesCache['calibrationProfile'] !== undefined ? Math.round(paramValuesCache['calibrationProfile']) : 2;
    const catParams = this.params.filter(p => {
        if (p.category !== cat) return false;
        if (this.showAllParams) return true;
        if (activeSuffix) {
            if (p.id.endsWith('_J6') || p.id.endsWith('_J60') || p.id.endsWith('_J106')) {
                return p.id.endsWith(activeSuffix);
            }
            if (this.params.some(x => x.id === p.id + activeSuffix)) return false;
        } else {
            if (profile === 0) {
                if (p.id.endsWith("_J60") || p.id.endsWith("_J106")) return false;
                if (!p.id.endsWith("_J6") && !p.id.endsWith("_J60") && !p.id.endsWith("_J106")) {
                    if (this.params.some(x => x.id === p.id + '_J6')) return false;
                }
            } else if (profile === 1) {
                if (p.id.endsWith("_J6") || p.id.endsWith("_J106")) return false;
                if (!p.id.endsWith("_J6") && !p.id.endsWith("_J60") && !p.id.endsWith("_J106")) {
                    if (this.params.some(x => x.id === p.id + '_J60')) return false;
                }
            } else if (profile === 2) {
                if (p.id.endsWith("_J6") || p.id.endsWith("_J60")) return false;
                if (!p.id.endsWith("_J6") && !p.id.endsWith("_J60") && !p.id.endsWith("_J106")) {
                    if (this.params.some(x => x.id === p.id + '_J106')) return false;
                }
            }
        }
        if (profile === 0 || profile === 1) {
            if (p.id.includes("Porta") || p.id.includes("Unison") || p.id.includes("porta")) return false;
        } else if (profile === 2) {
            if (p.id.includes("Arp") || p.id.includes("arp")) return false;
        }
        if (p.id === "calibrationProfile" && getCompiledTargetModel() !== 0) return false;
        if (profile !== 3) {
            if (p.id === "aftertouchToVCF" || p.id === "unisonWidth" || p.id === "unisonDetune" || p.id === "sustainMode") return false;
        }
        return true;
    });
    if (catParams.length === 0 && cat !== "GENERAL" && !modelParamId) return;
    const section = document.createElement('div');
    section.className = 'service-section';
    section.setAttribute('data-category', cat);
    const header = document.createElement('div');
    header.className = 'service-cat-header';
    header.innerHTML = `<span>${cat}</span><button class="service-reset-btn cat-reset" onclick="ServiceMode.resetCategory('${cat}')" title="Reset this section to factory defaults">RESET SECTION</button>`;
    section.appendChild(header);
    const grid = document.createElement('div');
    grid.className = 'service-param-grid';
    if (modelParamId) {
        const modelVal = paramValuesCache[modelParamId] !== undefined ? paramValuesCache[modelParamId] : 1.0;
        const modelRow = document.createElement('div');
        modelRow.className = 'service-param-row model-selector-row';
        modelRow.style.borderBottom = '1px dashed rgba(255,255,255,0.15)';
        modelRow.style.paddingBottom = '12px';
        modelRow.style.marginBottom = '12px';
        const options = Object.entries(CIRCUIT_MODEL_LABELS[modelParamId]).map(([val, lbl]) =>
            `<option value="${val}" ${Math.abs(modelVal - parseFloat(val)) < 0.1 ? 'selected' : ''}>${lbl}</option>`
        ).join('');
        modelRow.innerHTML = `
            <div class="service-param-info">
                <span class="service-param-label" style="color: var(--juno-orange); font-weight: bold;">ACTIVE CIRCUIT MODEL</span>
                <div class="service-param-values"><span class="service-param-value" id="val-${modelParamId}" style="color: var(--juno-orange); font-weight: bold;">${CIRCUIT_MODEL_LABELS[modelParamId][modelVal] || ''}</span></div>
            </div>
            <div class="service-slider-row"><select class="service-select" style="border: 1px solid var(--juno-orange);" onchange="ServiceMode.changeCircuitModel('${modelParamId}', this.value)">${options}</select></div>`;
        grid.appendChild(modelRow);
    }
    if (catParams.length === 0 && !modelParamId) {
        const empty = document.createElement('div');
        empty.className = 'service-param-empty';
        empty.innerText = 'No adjustable parameters';
        section.appendChild(empty);
    } else {
        catParams.forEach(p => {
            const row = document.createElement('div');
            row.className = 'service-param-row';
            row.title = p.tooltip || '';
            const fmtVal = p.isInteger ? Math.round(p.currentValue) : p.currentValue.toFixed(2);
            const fmtDef = p.isInteger ? Math.round(p.defaultValue) : p.defaultValue.toFixed(2);
            const unitStr = p.unit || '';
            if (SERVICE_CHOICE_LABELS[p.id]) {
                const currentChoices = p.id === 'skinType' ? skinChoicesForBuild(SERVICE_CHOICE_LABELS[p.id]) : SERVICE_CHOICE_LABELS[p.id];
                const options = Object.entries(currentChoices).map(([val, lbl]) =>
                    `<option value="${val}" ${Math.round(p.currentValue) == val ? 'selected' : ''}>${lbl}</option>`
                ).join('');
                const isProfile = p.id === 'calibrationProfile';
                const resetClick = isProfile ? `ServiceMode.fullResetToProfile()` : `ServiceMode.resetParam('${p.id}')`;
                const resetTitle = isProfile ? `Reset ALL parameters, skin, and models to this profile` : `Reset to default`;
                const isSkinDisabled = p.id === 'skinType' && Object.keys(currentChoices).length <= 1;
                row.innerHTML = `
                    <div class="service-param-info">
                        <span class="service-param-label">${p.label}</span>
                        <div class="service-param-values">
                            <span class="service-param-default">Def: ${currentChoices[Math.round(p.defaultValue)] || currentChoices[Object.keys(currentChoices)[0]]}</span>
                            <span class="service-param-value" id="val-${p.id}">${currentChoices[Math.round(p.currentValue)] || p.currentValue.toFixed(0)}</span>
                        </div>
                    </div>
                    <div class="service-slider-row">
                        <select class="service-select" onchange="ServiceMode.updateParam('${p.id}', this.value)" ${isSkinDisabled ? 'disabled' : ''}>${options}</select>
                        <button class="service-reset-btn param-reset" id="reset-btn-${p.id}" onclick="${resetClick}" title="${resetTitle}" ${isProfile && Math.round(p.currentValue) !== 3 ? 'style="display:none;"' : ''}>↺</button>
                    </div>`;
            } else {
                row.innerHTML = `
                    <div class="service-param-info">
                        <span class="service-param-label">${p.label}</span>
                        <div class="service-param-values">
                            <span class="service-param-default">Def: ${fmtDef}${unitStr}</span>
                            <span class="service-param-value" id="val-${p.id}">${fmtVal}${unitStr}</span>
                        </div>
                    </div>
                    <div class="service-slider-row">
                        <input type="range" class="service-slider" min="${p.minValue}" max="${p.maxValue}" step="${p.stepSize}" value="${p.currentValue}" oninput="ServiceMode.updateParam('${p.id}', this.value)">
                        <button class="service-reset-btn param-reset" onclick="ServiceMode.resetParam('${p.id}')" title="Reset to ${fmtDef}${unitStr}">↺</button>
                    </div>`;
            }
            grid.appendChild(row);
        });
        section.appendChild(grid);
    }
    container.appendChild(section);
};

ServiceMode.renderVoices = function() {
    const container = document.getElementById('voice-test-grid');
    if (!container) return;
    container.innerHTML = '';
    for (let i = 0; i < 16; i++) {
        const btn = document.createElement('button');
        btn.className = 'voice-test-btn';
        btn.innerText = `V${i + 1}`;
        btn.id = `btn-voice-${i}`;
        btn.onclick = () => this.toggleVoiceTest(i);
        if (this.activeVoice === i) btn.classList.add('active');
        container.appendChild(btn);
    }
};
ServiceMode.activeVoice = -1;
