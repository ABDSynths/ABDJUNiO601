// service.js — Fachada de Service Mode.
// Lógica dividida en parts/service-*.js (cargadas antes). < 200 L.
window.ServiceMode = ServiceMode;

listenEvent('onCalibrationImport', (payload) => {
    if (payload && payload.ok) ServiceMode.refreshParams();
});

listenEvent('onTestScaleState', (payload) => {
    const isActive = payload && payload.toBoolean();
    const btn = document.getElementById('btn-test-scale');
    if (btn) {
        btn.innerText = isActive ? 'STOP TEST SCALE' : 'PLAY TEST SCALE';
        btn.style.background = isActive ? '#060' : '';
    }
});

listenEvent('onRecordingState', (payload) => {
    const isRecording = payload && payload.toBoolean();
    const btn = document.getElementById('btn-record-audio');
    const txt = document.getElementById('record-text');
    if (btn && txt) {
        if (isRecording) {
            btn.classList.add('recording');
            btn.style.background = '#600';
            txt.innerText = 'STOP RECORDING';
        } else {
            btn.classList.remove('recording');
            btn.style.background = '';
            txt.innerText = 'RECORD AUDIO';
        }
    }
});
