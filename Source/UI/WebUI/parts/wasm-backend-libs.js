// parts/wasm-backend-libs.js — buildNativeLibraries y estado del backend WASM.
// Cargado antes de wasm-backend.js (facade). < 200 L.
function buildNativeLibraries() {
    const libs = [];
    const bankAPatches = [];
    for (let i = 0; i < 64; i++) {
        const raw = juno106PatchesRaw[i % juno106PatchesRaw.length];
        const p = parseJunoPatch(raw);
        const b = Math.floor(i / 8) + 1;
        const pt = (i % 8) + 1;
        bankAPatches.push({ name: `A-${b}${pt} ${p.name}`, category: "Factory 106", author: "Roland", tags: "Juno-106", favorite: false, data: p });
    }
    libs.push({ name: "A - Juno 106 Factory A", patches: bankAPatches });

    const bankBPatches = [];
    for (let i = 0; i < 64; i++) {
        const raw = juno106PatchesRaw[(i + 16) % juno106PatchesRaw.length];
        const p = parseJunoPatch(raw);
        const b = Math.floor(i / 8) + 1;
        const pt = (i % 8) + 1;
        bankBPatches.push({ name: `B-${b}${pt} ${p.name}`, category: "Factory 106", author: "Roland", tags: "Juno-106", favorite: false, data: p });
    }
    libs.push({ name: "B - Juno 106 Factory B", patches: bankBPatches });

    const bankCPatches = [];
    for (let i = 0; i < 64; i++) {
        const b = Math.floor(i / 8) + 1;
        const pt = (i % 8) + 1;
        bankCPatches.push({ name: `C-${b}${pt} INIT PATCH`, category: "User", author: "User", tags: "RAM", favorite: false, data: parseJunoPatch(juno106PatchesRaw[0]) });
    }
    libs.push({ name: "C - User Bank C", patches: bankCPatches });

    const bankDPatches = [];
    for (let i = 0; i < 64; i++) {
        const raw = juno60PatchesRaw[i % juno60PatchesRaw.length];
        const p = parseJunoPatch(raw, true);
        const b = Math.floor(i / 8) + 1;
        const pt = (i % 8) + 1;
        bankDPatches.push({ name: `D-${b}${pt} ${p.name}`, category: "Juno-60 Factory", author: "Roland", tags: "Juno-60", favorite: false, data: p });
    }
    libs.push({ name: "D - Juno 60 Factory", patches: bankDPatches });

    for (let idx = 4; idx < 26; idx++) {
        const letter = String.fromCharCode(65 + idx);
        const userPatches = [];
        for (let i = 0; i < 64; i++) {
            const b = Math.floor(i / 8) + 1;
            const pt = (i % 8) + 1;
            userPatches.push({ name: `${letter}-${b}${pt} INIT PATCH`, category: "User", author: "User", tags: "User", favorite: false, data: parseJunoPatch(juno106PatchesRaw[0]) });
        }
        libs.push({ name: `${letter} - User Bank ${letter}`, patches: userPatches });
    }
    return libs;
}

const allLibraries = buildNativeLibraries();

const state = {
    audioCtx: null,
    masterGain: null,
    workletNode: null,
    wasmBinary: null,
    parameterCache: Object.assign({
        noiseFloor: 1.0,
        mainsRipple: 1.0,
        masterNoise: -70.0,
        delayEnabled: 1.0,
        delaySetting: 11.0,
        delayRepeatRate: 0.5,
        delayIntensity: 0.4,
        polyMode: 0.0
    }, allLibraries[0].patches[0].data),
    currentPresetIndex: 0,
    currentLibIndex: 0,
    currentGroup: 0,
    currentBank: 1,
    currentPatch: 1,
    currentModel: 0,
    isAudioStarted: false
};
