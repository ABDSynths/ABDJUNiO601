// parts/ui-modals-ui.js — Notificaciones, ruta de librería, banner de recuperación y Easter Egg de reparación.
// Cargado antes de ui-modals.js (facade). < 200 L.
function renderCalibrationRecoveryBanner(pending) {
    const banner = document.getElementById('calibration-recovery-banner');
    if (banner) banner.style.display = pending ? 'flex' : 'none';
}

function acceptRecoveredProfileFromUI() {
    if (!window.juce || typeof juce.serviceAction !== 'function') return;
    juce.serviceAction({ action: 'acceptRecoveredProfile' });
}

listenEvent('onCalibrationRecoveryStatus', (payload) => {
    const pending = !!(payload && payload.pending);
    renderCalibrationRecoveryBanner(pending);
    if (pending) {
        showNotification('Calibration profile unreadable: saving is paused. Accept it in CALIBRATION.', 'error');
    }
});

listenEvent('onCalibrationRecoveredProfile', (payload) => {
    const ok = !!(payload && payload.ok);
    renderCalibrationRecoveryBanner(!!(payload && payload.pending));
    showNotification(ok ? 'Recovered calibration profile saved.'
                        : 'Could not save the recovered calibration profile.',
                     ok ? 'success' : 'error');
});

function showNotification(message, type = 'success') {
    const toast = document.getElementById('notification-toast');
    const msg = document.getElementById('notification-message');
    if (!toast || !msg) return;

    msg.innerText = message;
    toast.className = `notification-toast active ${type}`;

    clearTimeout(window.__notificationTimer);
    window.__notificationTimer = setTimeout(() => {
        toast.className = 'notification-toast';
    }, 4000);
}

function browseLibraryPath() {
    const currentPath = document.getElementById('setting-libraryPath')?.value || '';
    juce.chooseDirectory(currentPath || undefined).then(path => {
        if (path) {
            document.getElementById('setting-libraryPath').value = path;
            juce.setLibraryPath(path);
            updateLCD('LIBRARY PATH SET', true);
        }
    }).catch(() => {});
}

function initLibraryPath() {
    juce.getLibraryPath().then(path => {
        const input = document.getElementById('setting-libraryPath');
        if (input && path) input.value = path;
    }).catch(() => {});
}

let repairSequenceRunning = false;
function startRepairSequence() {
    if (repairSequenceRunning) return;
    repairSequenceRunning = true;

    hideAbout();

    const app = document.getElementById('synth-app');
    const overlay = document.getElementById('repair-bg-overlay');
    const slide1 = document.getElementById('repair-bg-1');
    const slide2 = document.getElementById('repair-bg-2');
    const slide3 = document.getElementById('repair-bg-3');

    if (!app || !overlay || !slide1 || !slide2 || !slide3) {
        console.error("Repair overlay or app elements not found!");
        repairSequenceRunning = false;
        return;
    }

    app.style.pointerEvents = 'none';

    app.classList.remove('repair-stage-0', 'repair-stage-1', 'repair-stage-2');
    slide1.classList.remove('visible');
    slide2.classList.remove('visible');
    slide3.classList.remove('visible');

    app.classList.add('repair-stage-0');
    overlay.classList.add('active');
    slide1.classList.add('visible');

    setTimeout(() => {
        app.classList.add('repair-stage-1');
        slide1.classList.remove('visible');
        slide2.classList.add('visible');
    }, 2500);

    setTimeout(() => {
        app.classList.add('repair-stage-2');
        slide2.classList.remove('visible');
        slide3.classList.add('visible');
    }, 5000);

    setTimeout(() => {
        app.classList.remove('repair-stage-2');
        slide3.classList.remove('visible');
        slide2.classList.add('visible');
    }, 8500);

    setTimeout(() => {
        app.classList.remove('repair-stage-1');
        slide2.classList.remove('visible');
        slide1.classList.add('visible');
    }, 11000);

    setTimeout(() => {
        app.classList.remove('repair-stage-0');
        slide1.classList.remove('visible');
        overlay.classList.remove('active');

        setTimeout(() => {
            app.style.pointerEvents = 'auto';
            repairSequenceRunning = false;
        }, 1200);

    }, 13500);
}
