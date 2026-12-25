// parts/theme-delay-views.js — showDelayMainView y switchDelaySubpage.
// Cargado antes de theme-manager.js (facade). < 200 L.
function showDelayMainView() {
    document.querySelectorAll('.delay-subpage').forEach(sp => { sp.classList.add('hidden'); });
    document.querySelectorAll('.delay-subpage-btn').forEach(btn => {
        btn.classList.remove('active');
        const led = btn.querySelector('.nav-led');
        if (led) led.classList.remove('active');
    });
    const svg = document.getElementById('tape-echo-visual');
    if (svg) svg.style.display = '';
    const below = document.getElementById('delay-controls-below');
    if (below) below.classList.add('hidden');
    const panel = document.getElementById('panel-delay');
    if (panel) panel.classList.add('delay-main-view');
    const genBtn = document.getElementById('delay-nav-gen');
    if (genBtn) {
        genBtn.classList.add('active');
        const led = genBtn.querySelector('.nav-led');
        if (led) led.classList.add('active');
    }
}

function switchDelaySubpage(page) {
    if (!delayEffectActive) return;
    delayActiveSubpage = page;
    const panel = document.getElementById('panel-delay');
    if (panel) panel.classList.remove('delay-main-view');
    document.querySelectorAll('.delay-subpage-btn').forEach(btn => {
        const btnPage = btn.id.replace('delay-nav-', '');
        const isActive = btnPage === page;
        btn.classList.toggle('active', isActive);
        const led = btn.querySelector('.nav-led');
        if (led) led.classList.toggle('active', isActive);
    });
    const genBtn = document.getElementById('delay-nav-gen');
    if (genBtn) {
        genBtn.classList.remove('active');
        const led = genBtn.querySelector('.nav-led');
        if (led) led.classList.remove('active');
    }
    document.querySelectorAll('.delay-subpage').forEach(sp => { sp.classList.add('hidden'); });
    const selected = document.getElementById('delay-sub-' + page);
    if (selected) selected.classList.remove('hidden');
    const svg = document.getElementById('tape-echo-visual');
    if (svg) svg.style.display = 'none';
    const below = document.getElementById('delay-controls-below');
    if (below) below.classList.remove('hidden');
}
