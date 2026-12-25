// parts/wasm-backend-audio.js — AudioContext, noteOn/Off, setParameter.
// Cargado antes de wasm-backend.js (facade). < 200 L.
function clampPwmModeForModel(value) {
    let normalized = Math.max(0.0, Math.min(1.0, Number(value) || 0));
    if (!pwmRules.envAllowed && normalized > 0.75) normalized = 0.5;
    return normalized;
}

function updateAudioButtonUI(active) {
    const btn = document.getElementById('wasm-audio-toggle-btn');
    if (btn) {
        btn.style.borderColor = active ? '#00ffcc' : '#ff4444';
        btn.style.color = active ? '#00ffcc' : '#ff4444';
        const iconSvg = active
            ? '<svg viewBox="0 0 24 24" width="12" height="12" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><polygon points="11 5 6 9 2 9 2 15 6 15 11 19 11 5"/><path d="M15.54 8.46a5 5 0 0 1 0 7.07"/><path d="M19.07 4.93a10 10 0 0 1 0 14.14"/></svg>'
            : '<svg viewBox="0 0 24 24" width="12" height="12" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><polygon points="11 5 6 9 2 9 2 15 6 15 11 19 11 5"/><line x1="23" y1="9" x2="17" y2="15"/><line x1="17" y1="9" x2="23" y2="15"/></svg>';
        btn.innerHTML = `${iconSvg}<span>${active ? 'WEB AUDIO: ON' : 'ACTIVAR AUDIO WEB'}</span>`;
    }
}

async function initAudioContext() {
    if (state.isInitializing) return false;
    if (state.audioCtx && state.masterGain && state.workletNode) {
        if (state.audioCtx.state === 'suspended') {
            state.audioCtx.resume().then(() => updateAudioButtonUI(true)).catch(() => {});
        } else {
            updateAudioButtonUI(true);
        }
        state.isAudioStarted = true;
        return true;
    }

    state.isInitializing = true;

    try {
        const Ctx = window.AudioContext || window.webkitAudioContext;
        if (!Ctx) return false;

        if (!state.audioCtx) {
            state.audioCtx = new Ctx({ sampleRate: 44100 });
        }

        if (!state.masterGain) {
            state.masterGain = state.audioCtx.createGain();
            state.masterGain.gain.setValueAtTime(0.85, state.audioCtx.currentTime);
            state.masterGain.connect(state.audioCtx.destination);
        }

        await state.audioCtx.audioWorklet.addModule('js/dsp-processor.js', { type: 'module' });

        state.workletNode = new AudioWorkletNode(state.audioCtx, 'abdjunio601-dsp-processor', {
            outputChannelCount: [2],
            processorOptions: {
                sampleRate: state.audioCtx.sampleRate,
                model: state.currentModel
            }
        });

        state.workletNode.port.onmessage = (event) => {
            if (event.data && event.data.type === 'status' && event.data.ready) {
                console.log('✅ [WASM Backend] AudioWorklet C++ DSP Ready!');
                state.workletNode.port.postMessage({ type: 'set_model', model: state.currentModel });
                state.workletNode.port.postMessage({ type: 'set_params', params: state.parameterCache });
            }
        };

        state.workletNode.connect(state.masterGain);

        if (state.audioCtx.state === 'suspended') {
            state.audioCtx.resume().then(() => updateAudioButtonUI(true));
        } else {
            updateAudioButtonUI(true);
        }

        state.isAudioStarted = true;
        state.isInitializing = false;
        console.log('🔊 [WASM Backend] AudioWorklet Pipeline Active');
        return true;
    } catch (e) {
        state.isInitializing = false;
        console.error('[WASM Backend] AudioContext init error:', e);
        return false;
    }
}

function noteOn(note, velocity) {
    initAudioContext();
    if (state.workletNode) {
        state.workletNode.port.postMessage({ type: 'note_on', note: note, velocity: velocity || 0.85 });
    }
}

function noteOff(note) {
    if (state.workletNode) {
        state.workletNode.port.postMessage({ type: 'note_off', note: note });
    }
}

function setParameter(id, val) {
    const normalized = (id === 'pwmMode') ? clampPwmModeForModel(val) : val;
    state.parameterCache[id] = normalized;
    if (state.workletNode) {
        state.workletNode.port.postMessage({ type: 'set_param', paramId: id, value: normalized });
        if (id === 'subOsc') state.workletNode.port.postMessage({ type: 'set_param', paramId: 'subOscLevel', value: normalized });
        if (id === 'subOscLevel') state.workletNode.port.postMessage({ type: 'set_param', paramId: 'subOsc', value: normalized });
        if (id === 'hpfFreq') state.workletNode.port.postMessage({ type: 'set_param', paramId: 'hpfCutoff', value: normalized });
        if (id === 'hpfCutoff') state.workletNode.port.postMessage({ type: 'set_param', paramId: 'hpfFreq', value: normalized });
        if (id === 'pwm') state.workletNode.port.postMessage({ type: 'set_param', paramId: 'pwmAmount', value: normalized });
        if (id === 'pwmAmount') state.workletNode.port.postMessage({ type: 'set_param', paramId: 'pwm', value: normalized });
    }
    emitSysExParamChange(id, normalized);
    if (typeof window.onJuceEvent === 'function') {
        window.onJuceEvent('onParameterChanged', { id, value: normalized });
    }
}
