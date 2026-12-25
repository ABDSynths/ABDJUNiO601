// parts/bridge-core-ui-product-names.js — updateUIProductNames (extraído de initApp).
// Cargado antes de bridge-core.js (facade). < 200 L.
function updateUIProductNames(name, targetModel) {
    const model = (targetModel !== undefined) ? normalizeModelId(targetModel) : currentTargetModel;
    currentProductName = name;
    currentTargetModel = model;
    document.title = name + " - Gold Standard";
    const splashH1 = document.querySelector('#splash-screen h1');
    if (splashH1) splashH1.innerText = name;
    const aboutTitle = document.querySelector('.about-title');
    if (aboutTitle) aboutTitle.innerText = name;
    const aboutP = document.querySelector('.about-content p');
    if (aboutP) {
        if (name.includes("Super")) aboutP.innerText = 'A meticulous "Gold Standard" hybrid emulation combining Juno-6, Juno-60 and Juno-106 circuits.';
        else if (name.includes("601")) aboutP.innerText = 'A meticulous "Gold Standard" emulation of the classic 1984 analog poly-synth (Juno-106).';
        else if (name.includes("06")) aboutP.innerText = 'A meticulous "Gold Standard" emulation of the classic 1982 analog poly-synth (Juno-60).';
        else if (name.includes("SIX")) aboutP.innerText = 'A meticulous "Gold Standard" emulation of the classic 1982 analog poly-synth (Juno-6).';
    }
    const miniTitle = document.getElementById('app-title-mini');
    if (miniTitle) {
        const vMatch = miniTitle.innerText.match(/v\d+\.\d+\.\d+/);
        const vStr = vMatch ? " " + vMatch[0] : "";
        miniTitle.innerText = name + vStr;
    }
    document.querySelectorAll('.dropdown li').forEach(li => {
        if (li.innerText.startsWith("About ABD") || li.innerText.startsWith("About JUNiO")) {
            li.innerText = "About " + name + "...";
        }
    });
    const repairBtn = document.getElementById('about-repair-btn');
    if (repairBtn) { repairBtn.style.display = (model === MODEL.SUPER_SIX) ? 'inline-block' : 'none'; }
    updateModelVisibility(model);
}
