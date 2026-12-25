// smart-import.js — Fachada de Smart Import Dialog.
// Globales y listeners; la lógica de UI vive en parts/*.js (cargados antes).
let smartImportData = null;
let selectedDecoderIdx = 0;

listenEvent("onSmartImportProgress", (msg) => {
    const log = document.getElementById('si-progress-log');
    if (!log) return;
    const line = document.createElement('div');
    let color = '#aaa';
    if (msg.startsWith('===')) { color = '#fa0'; line.style.fontWeight = 'bold'; line.style.marginTop = '4px'; }
    else if (msg.startsWith('  [AUTO]')) { color = '#0f0'; line.style.fontWeight = 'bold'; }
    else if (msg.startsWith('  [OPCIONES]')) { color = '#ff0'; line.style.fontWeight = 'bold'; }
    else if (msg.startsWith('    ->')) { color = '#0af'; }
    else if (msg.startsWith('  SNR') || msg.startsWith('  Jitter') || msg.startsWith('  Dropouts') || msg.startsWith('  Duracion') || msg.startsWith('  Calidad')) { color = '#0f0'; }
    else if (msg.includes('ERROR') || msg.includes('Error')) { color = '#f44'; }
    else { color = '#888'; }
    line.style.color = color;
    line.innerText = '> ' + msg;
    log.appendChild(line);
    log.scrollTop = log.scrollHeight;
    const status = document.getElementById('si-progress-status');
    if (status) {
        if (msg.includes('COMPLETADO')) { status.innerText = 'DONE'; status.classList.add('done'); }
        else if (msg.startsWith('===')) { status.innerText = msg.replace(/=/g, '').trim(); status.classList.remove('done'); }
        else { status.innerText = 'PROCESSING...'; status.classList.remove('done'); }
    }
});

listenEvent("onSmartImportResult", (data) => {
    if (!data) return;
    if (data.format === undefined) data.format = 'tape';
    processSmartImportResult(data);
});

listenEvent("onImportResult", (data) => {
    if (!data) return;
    const success = data.success === true;
    const message = data.message || (success ? 'Import completed.' : 'Import failed.');
    showNotification(message, success ? 'success' : 'error');
});

function selectSmartDecoder(idx) {
    selectedDecoderIdx = idx;
    document.querySelectorAll('.si-decoder-card').forEach((card, i) => {
        card.classList.toggle('winner', i === idx);
        const check = card.querySelector('.si-decoder-check');
        if (check) check.innerHTML = (i === idx) ? '&#10003;' : '';
    });
}

function confirmSmartImport() {
    if (!smartImportData) return;
    const fmt = smartImportData.format || 'tape';
    const doImport = () => {
        if (fmt === 'tape') return juce.confirmTapeImport(selectedDecoderIdx);
        else return juce.confirmImportFile();
    };
    const promise = doImport();
    closeSmartImport();
    if (promise && typeof promise.then === 'function') {
        promise.then(result => {
            if (result && typeof result === 'object' && result.success !== undefined) {
                const msg = result.message || (result.success ? 'Import completed.' : 'Import failed.');
                showNotification(msg, result.success ? 'success' : 'error');
            }
        }).catch(err => {
            console.error('Import error:', err);
        });
    }
}
