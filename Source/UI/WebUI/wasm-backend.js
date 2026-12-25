// wasm-backend.js — Fachada WASM Backend.
// IIFE + API window.juceBackend. Las funciones de audio/sysex/preset
// viven en parts/*.js (cargadas antes). < 200 L.
(function() {
    'use strict';

    const isNativePluginHost = typeof window !== 'undefined' &&
        Boolean((window.__ABD_BRIDGE__ && window.__ABD_BRIDGE__.isNative) || (window.__JUCE__ && window.__JUCE__.backend));

    if (isNativePluginHost) {
        document.addEventListener('DOMContentLoaded', () => {
            const audioBtn = document.getElementById('wasm-audio-toggle-btn');
            if (audioBtn) audioBtn.style.display = 'none';
            const modelSelect = document.getElementById('model-profile-select');
            if (modelSelect) {
                modelSelect.addEventListener('change', (e) => {
                    const modelId = parseInt(e.target.value, 10);
                    if (typeof window.callNative === 'function') {
                        window.callNative('setTargetModel', Number.isFinite(modelId) ? modelId : 0);
                    }
                });
            }
        });
        window._wasmBackendState = state;
        return;
    }

    document.addEventListener('DOMContentLoaded', () => {
        const audioBtn = document.getElementById('wasm-audio-toggle-btn');
        if (audioBtn) {
            audioBtn.addEventListener('click', (e) => {
                e.stopPropagation();
                initAudioContext();
            });
        }
        const modelSelect = document.getElementById('model-profile-select');
        if (modelSelect) {
            modelSelect.addEventListener('change', (e) => {
                setModel(parseInt(e.target.value, 10));
            });
        }
    });

    ['mousedown','pointerdown','touchstart','keydown','click'].forEach(evt => {
        window.addEventListener(evt, () => {
            initAudioContext();
        }, { capture: true, passive: true });
    });

    // ─── Backend API ───
    window.juceBackend = {
        setParameter: (id, val) => setParameter(id, val),
        beginGesture: () => {},
        endGesture: () => {},
        getUserName: () => Promise.resolve("ABD USER"),

        menuAction: (action, ...args) => {
            let cur = state.currentPresetIndex;
            switch (action) {
                case 'handleBankInc':   cur = (cur + 8) % (26 * 64); break;
                case 'handleBankDec':   cur = (cur - 8 + 26 * 64) % (26 * 64); break;
                case 'handlePatchInc':  cur = (cur + 1) % (26 * 64); break;
                case 'handlePatchDec':  cur = (cur - 1 + 26 * 64) % (26 * 64); break;
                case 'handleManual':    cur = 0; break;
                case 'getUserName':     return Promise.resolve("ABD USER");
                case 'panic':
                    if (state.workletNode) state.workletNode.port.postMessage({ type: 'panic' });
                    return;
                case 'handleRandomize':
                    const randomizeList = [
                        "sawOn", "pulseOn", "pwm", "subOsc", "noise",
                        "dcoRange", "vcfFreq", "resonance", "hpfFreq",
                        "envAmount", "lfoToVCF", "vcaMode", "vcaLevel",
                        "lfoRate", "lfoDelay", "lfoToDCO", "attack", "decay",
                        "sustain", "release", "chorus1", "chorus2", "pwmMode"
                    ];
                    randomizeList.forEach(pId => {
                        let val = Math.random();
                        if (pId === 'sawOn' || pId === 'pulseOn' || pId === 'chorus1' || pId === 'chorus2') {
                            val = Math.random() > 0.5 ? 1.0 : 0.0;
                        } else if (pId === 'dcoRange') {
                            val = Math.random() > 0.66 ? 1.0 : (Math.random() > 0.5 ? 0.5 : 0.0);
                        } else if (pId === 'vcaMode') {
                            val = Math.random() > 0.5 ? 1.0 : 0.0;
                        } else if (pId === 'pwmMode') {
                            val = Math.floor(Math.random() * 3) / 2;
                        }
                        setParameter(pId, val);
                    });
                    if (typeof window.__syncAllSliders === 'function') {
                        window.__syncAllSliders();
                    }
                    return Promise.resolve();
                case 'handleTest':
                    if (typeof window.onJuceEvent === 'function') {
                        window.onJuceEvent('onLCDUpdate', 'TEST MODE ACTIVE');
                    }
                    return Promise.resolve();
                case 'handleExportBank':
                    if (typeof window.onJuceEvent === 'function') {
                        window.onJuceEvent('onLCDUpdate', 'VERIFY OK');
                    }
                    return Promise.resolve();
                default:
                    console.log('[WASM Backend] menuAction:', action, args);
                    return Promise.resolve();
            }
            window.juceBackend.loadPreset(cur);
        },

        loadPreset: (idx) => loadPreset(idx),

        loadLibraryPreset: (libIdx, prstIdx) => loadLibraryPreset(libIdx, prstIdx),

        selectLibrary: (idx) => selectLibrary(idx),

        getBrowserData: () => Promise.resolve({
            libraries: allLibraries,
            categories: ["Factory 106", "Juno-60 Factory", "User"],
            currentLib: state.currentLibIndex,
            currentPatch: state.currentPresetIndex % 64
        }),

        getCalibrationParams: () => Promise.resolve([]),
        setCalibrationParam: (id, val) => setParameter(id, val),
        serviceAction: () => {},
        getSynthState: () => Promise.resolve(Object.assign({}, state.parameterCache)),

        setFavorite: (libIdx, presetIdx, fav) => {
            if (allLibraries[libIdx] && allLibraries[libIdx].patches[presetIdx]) {
                allLibraries[libIdx].patches[presetIdx].favorite = fav;
            }
            return Promise.resolve();
        },

        updateMetadata: () => Promise.resolve(),
        setBrowserData: () => Promise.resolve(),
        savePresetDetailed: () => Promise.resolve(),
        saveAsNewPresetDetailed: () => Promise.resolve(),
        exportBank: () => Promise.resolve(),
        importBank: () => Promise.resolve(),
        confirmImportFile: () => Promise.resolve(),
        confirmTapeImport: () => Promise.resolve(),
        getLibraryPath: () => Promise.resolve(''),
        setLibraryPath: () => Promise.resolve(),
        chooseDirectory: () => Promise.resolve(),
        switchAB: () => Promise.resolve(),
        copyAB: () => Promise.resolve(),

        pianoNoteOn: (note, vel) => noteOn(note, vel),
        pianoNoteOff: (note) => noteOff(note),

        uiReady: () => {
            console.log('[WASM Backend] UI ready');
            setTimeout(() => {
                if (typeof window.onJuceEvent === 'function') {
                    window.onJuceEvent('onVersionUpdate', '1.3.0 (AudioWorklet WASM DSP)');
                    window.onJuceEvent('onProductNameUpdate', { name: 'ABD JUNiO SUPER SIX', targetModel: 0 });
                    window.onJuceEvent('onBankPatchUpdate', { group: 0, bank: 1, patch: 1 });
                    window.juceBackend.loadPreset(0);
                }
            }, 100);
            return Promise.resolve();
        }
    };

    window._wasmBackendState = state;
})();
