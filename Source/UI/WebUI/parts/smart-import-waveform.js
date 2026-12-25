// parts/smart-import-waveform.js — renderSmartWaveform y closeSmartImport.
// Cargado antes de smart-import.js (facade). < 200 L.
function renderSmartWaveform(waveform) {
    const canvas = document.getElementById('si-waveform-canvas');
    if (!canvas || !waveform) return;
    const ctx = canvas.getContext('2d');
    const w = canvas.width, h = canvas.height, midY = h / 2;
    ctx.fillStyle = '#000';
    ctx.fillRect(0, 0, w, h);
    ctx.strokeStyle = '#0af';
    ctx.lineWidth = 1.5;
    ctx.beginPath();
    for (let px = 0; px < w; px++) {
        const idx = Math.min(Math.floor(px * waveform.length / w), waveform.length - 1);
        if (idx >= waveform.length) break;
        const y = midY - waveform[idx] * midY * 0.9;
        if (px === 0) ctx.moveTo(px, y); else ctx.lineTo(px, y);
    }
    ctx.stroke();
    ctx.strokeStyle = '#333'; ctx.lineWidth = 0.5; ctx.beginPath(); ctx.moveTo(0, midY); ctx.lineTo(w, midY); ctx.stroke();
}

function closeSmartImport() {
    const modal = document.getElementById('modal-smartImport');
    if (modal) modal.style.display = 'none';
    smartImportData = null;
    const log = document.getElementById('si-progress-log');
    if (log) log.innerHTML = '<div style="color: #555;">Waiting for analysis...</div>';
    const resultsSec = document.getElementById('si-results-section');
    if (resultsSec) resultsSec.style.display = 'none';
    const sections = ['si-preset-summary', 'si-preset-names-section', 'si-tape-section', 'si-sysex-section', 'si-csv-section'];
    sections.forEach(id => { const el = document.getElementById(id); if (el) el.style.display = 'none'; });
    const status = document.getElementById('si-progress-status');
    if (status) { status.innerText = 'ANALYZING...'; status.style.color = '#fa0'; status.classList.remove('done'); }
}
