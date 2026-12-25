// parts/service-constants.js — Constantes de tema, perfiles y etiquetas de servicio.
// Cargado antes de service.js (facade). < 200 L.
function applySkinTheme(skinVal) {
    console.log("Applying UI Skin Theme:", skinVal);
    const themes = {
        0: 'classic', 1: 'juno-60', 2: 'juno-6', 3: 'juno-106', 4: 'dark-106s',
        5: 'tr-808', 6: 'deepmind', 7: 'space-echo', 8: 'arp-2600', 9: 'jp-80x0'
    };
    const themeName = themes[Math.round(skinVal)] || 'classic';
    document.body.setAttribute('data-theme', themeName);
}
window.applySkinTheme = applySkinTheme;

const SERVICE_CHOICE_LABELS = {
    "calibrationProfile": { 0: "JUNO-6 (1982)", 1: "JUNO-60 (1982)", 2: "JUNO-106 (1984)", 3: "SUPER SIX (HYBRID)" },
    "midiChannel": { 0: "OMNI", 1: "1", 2: "2", 3: "3", 4: "4", 5: "5", 6: "6", 7: "7", 8: "8", 9: "9", 10: "10", 11: "11", 12: "12", 13: "13", 14: "14", 15: "15", 16: "16" },
    "numVoices": { 1: "1 (MONO)", 2: "2", 4: "4", 6: "6 (CLASSIC)", 8: "8", 12: "12", 16: "16 (MAX)" },
    "benderRange": { 1: "1 SEMI", 2: "2 SEMIS", 3: "3 SEMIS", 4: "4 SEMIS", 7: "5th", 12: "OCTAVE" },
    "midiFunction": { 0: "I (NOTES)", 1: "II (+PATCH)", 2: "III (+SYSEX)" },
    "sustainPedalInvert": { 0: "NORMAL", 1: "INVERTED" },
    "enableLogging": { 0: "OFF", 1: "ON" },
    "skinType": { 0: "CLASSIC BLUE", 1: "JUNO-60 CLASSIC", 2: "JUNO-6 ANALOG", 3: "JUNO-106 CLASSIC", 4: "JUNO-106S DARK", 5: "TR-808 SEQUENCER", 6: "DEEPMIND AMBER", 7: "SPACE ECHO RE-201", 8: "ARP 2600 RETRO", 9: "JP-80X0 SUPERSÄW" },
    "delayReverbType": { 0: "WAVEGUIDE (SPRING)", 1: "SCHROEDER (DARK)", 2: "SCHROEDER (HYBRID)" }
};

const PROFILE_MODEL_DEFAULTS = {
    0: { "modelDCO": 0.0, "modelHPF": 0.0, "modelVCF": 0.0, "modelADSR": 0.0, "modelChorus": 0.0, "modelArp": 0.0, "modelPoly": 0.0, "modelPorta": 0.0, "modelUnison": 0.0 },
    1: { "modelDCO": 0.5, "modelHPF": 0.5, "modelVCF": 0.5, "modelADSR": 0.5, "modelChorus": 0.5, "modelArp": 0.5, "modelPoly": 0.5, "modelPorta": 0.5, "modelUnison": 0.5 },
    2: { "modelDCO": 1.0, "modelHPF": 1.0, "modelVCF": 1.0, "modelADSR": 1.0, "modelChorus": 1.0, "modelArp": 1.0, "modelPoly": 1.0, "modelPorta": 1.0, "modelUnison": 1.0 },
    3: { "modelDCO": 1.0, "modelHPF": 1.0, "modelVCF": 1.0, "modelADSR": 1.0, "modelChorus": 1.0, "modelArp": 0.5, "modelPoly": 1.0, "modelPorta": 1.0, "modelUnison": 1.0 }
};

const CIRCUIT_MODEL_LABELS = {
    "modelPoly": { 0: "Juno-6 (Analog / Shockley)", 0.5: "Juno-60 (LFO / Shockley)", 1: "Juno-106 (uPD7811 / Boaris)" },
    "modelDCO": { 0: "Juno-6 (Continuous DCO)", 0.5: "Juno-60 (Standard DCO)", 1: "Juno-106 (Quartz Clock)" },
    "modelHPF": { 0: "Juno-6 (Continuous HPF)", 0.5: "Juno-60 (Discrete 4-Pos HPF)", 1: "Juno-106 (Active Bass Boost)" },
    "modelVCF": { 0: "Juno-6 (IR3109 SoftClip)", 0.5: "Juno-60 (IR3109 Classic)", 1: "Juno-106 (80017A Emulation)" },
    "modelADSR": { 0: "Juno-6 (Analog RC)", 0.5: "Juno-60 (RC Envelope)", 1: "Juno-106 (Digital Ticks)" },
    "modelChorus": { 0: "Juno-6 (Classic BBD)", 0.5: "Juno-60 (MN3009 Wide)", 1: "Juno-106 (Hiss Emulation)" }
};

function skinChoicesForBuild(allChoices) {
    const universal = { 5: allChoices[5], 6: allChoices[6], 7: allChoices[7], 8: allChoices[8], 9: allChoices[9] };
    switch (getCompiledTargetModel()) {
        case 1: return Object.assign({ 3: allChoices[3], 4: allChoices[4] }, universal);
        case 2: return Object.assign({ 1: allChoices[1] }, universal);
        case 3: return Object.assign({ 2: allChoices[2] }, universal);
        default: return allChoices;
    }
}
