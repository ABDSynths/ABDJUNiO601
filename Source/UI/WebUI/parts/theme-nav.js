// parts/theme-nav.js — Navegación de pestañas de performance y LED.
// Cargado antes de theme-manager.js (facade). < 200 L.
function tabNavLeft() {
    const scroll = document.querySelector('.perf-tabs-scroll');
    if (!scroll) return;
    const tabWidth = scroll.querySelector('.perf-tab-btn')?.offsetWidth || 80;
    scroll.scrollBy({ left: -tabWidth, behavior: 'smooth' });
}
function tabNavRight() {
    const scroll = document.querySelector('.perf-tabs-scroll');
    if (!scroll) return;
    const tabWidth = scroll.querySelector('.perf-tab-btn')?.offsetWidth || 80;
    scroll.scrollBy({ left: tabWidth, behavior: 'smooth' });
}
function deactivatePerformanceTabs() {
    document.querySelectorAll('.perf-tab-btn').forEach(btn => { btn.classList.remove('active'); });
    document.querySelectorAll('.perf-tab-content').forEach(panel => { panel.classList.add('hidden'); });
}
