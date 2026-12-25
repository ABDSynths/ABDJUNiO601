// parts/theme-tapes.js — updatePainterTapes y click listener de cintas.
// Cargado antes de theme-manager.js (facade). < 200 L.
function updatePainterTapes() {
    const getVal = (paramId) => {
        const el = document.querySelector(`[data-param="${paramId}"]`);
        return el ? parseFloat(el.value) : 1.0;
    };
    const formatTape = (module, val) => {
        const tape = document.getElementById('tape-' + module);
        if (!tape) return;
        const moduleEl = document.getElementById(module);
        if (moduleEl) {
            moduleEl.setAttribute('data-model', val.toString());
        }
        tape.classList.remove('tape-j6', 'tape-j60', 'tape-j106');
        if (val === 0) { tape.classList.add('tape-j6'); }
        else if (val === 0.5) { tape.classList.add('tape-j60'); }
        else { tape.classList.add('tape-j106'); }
        let txt = '';
        if (module === 'lfo') {
            txt = val === 0 ? "J6 (Analog)" : (val === 0.5 ? "J60 (LFO)" : "J106 (uPD7811)");
        } else if (module === 'dco') {
            txt = val === 0 ? "J6 (DCO)" : (val === 0.5 ? "J60 (DCO)" : "J106 (8253)");
        } else if (module === 'hpf') {
            txt = val === 0 ? "J6 (Cont)" : (val === 0.5 ? "J60 (122Hz)" : "J106 (Boost)");
        } else if (module === 'vcf') {
            txt = val === 0 ? "J6 (IR3109)" : (val === 0.5 ? "J60 (IR3109)" : "J106 (80017A)");
        } else if (module === 'vca') {
            txt = val === 0 ? "J6 (Shockley)" : (val === 0.5 ? "J60 (Shockley)" : "J106 (Boaris)");
        } else if (module === 'env') {
            txt = val === 0 ? "J6 (Analog RC)" : (val === 0.5 ? "J60 (RC)" : "J106 (Linear)");
        } else if (module === 'chorus') {
            txt = val === 0 ? "J6 (BBD)" : (val === 0.5 ? "J60 (MN3009)" : "J106 (Hiss)");
        }
        tape.innerText = txt;
    };
    formatTape('lfo', getVal('modelPoly'));
    formatTape('dco', getVal('modelDCO'));
    formatTape('hpf', getVal('modelHPF'));
    formatTape('vcf', getVal('modelVCF'));
    formatTape('vca', getVal('modelPoly'));
    formatTape('env', getVal('modelADSR'));
    formatTape('chorus', getVal('modelChorus'));
}

document.querySelectorAll('.painter-tape').forEach(tape => {
    tape.addEventListener('click', (e) => {
        const module = tape.getAttribute('data-module').toLowerCase();
        showGlobalSettings('calibration');
        setTimeout(() => {
            document.querySelectorAll('.service-section').forEach(sec => {
                const title = sec.querySelector('.service-cat-header span');
                if (title) {
                    const catName = title.innerText.toLowerCase();
                    let match = catName.includes(module);
                    if (module === 'env' && catName.includes('adsr')) {
                        match = true;
                    }
                    sec.style.display = match ? 'block' : 'none';
                    if (match) {
                        const selectEl = sec.querySelector('.model-selector-row select, select');
                        if (selectEl) selectEl.focus();
                    }
                }
            });
            const listContainer = document.getElementById('service-params-list');
            if (listContainer) listContainer.scrollTop = 0;
        }, 100);
    });
});
