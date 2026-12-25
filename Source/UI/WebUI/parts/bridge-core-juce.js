// parts/bridge-core-juce.js — listenEvent y objeto window.juce.
// Cargado antes de bridge-core.js (facade). < 200 L.
function listenEvent(eventName, callback) {
    if (!eventListenersInternal[eventName]) eventListenersInternal[eventName] = [];
    if (!eventListenersInternal[eventName].includes(callback)) {
        eventListenersInternal[eventName].push(callback);
    }
    const backend = getBackend();
    if (backend && typeof backend.addEventListener === 'function') {
        backend.addEventListener(eventName, callback);
    }
}
window.juce = {
    menuAction: (action, ...args) => callNative("menuAction", action, ...args),
    setParameter: (id, val) => callNative("setParameter", id, val),
    beginGesture: (id) => callNative("beginGesture", id),
    endGesture: (id) => callNative("endGesture", id),
    loadPreset: (idx) => callNative("loadPreset", idx),
    confirmTapeImport: (baud) => callNative("confirmTapeImport", baud),
    confirmImportFile: () => callNative("confirmImportFile"),
    chooseDirectory: (path) => callNative("chooseDirectory", path),
    getLibraryPath: () => callNative("getLibraryPath"),
    setLibraryPath: (path) => callNative("setLibraryPath", path),
    getCalibrationParams: () => callNative("getCalibrationParams"),
    setCalibrationParam: (id, val) => callNative("setCalibrationParam", id, val),
    serviceAction: (data) => callNative("serviceAction", data),
    getBrowserData: () => callNative("getBrowserData"),
    setFavorite: (lib, prst, fav) => callNative("setFavorite", lib, prst, fav),
    updateMetadata: (lib, prst, name, aut, tag, nts) => callNative("updateMetadata", lib, prst, name, aut, tag, nts),
    switchAB: (slot) => callNative("switchAB", slot),
    copyAB: () => callNative("copyAB"),
    exportBank: (lib) => callNative("exportBank", lib),
    importBank: () => callNative("importBank"),
    setBrowserData: (data) => callNative("setBrowserData", data),
    loadLibraryPreset: (libIdx, prstIdx) => callNative("loadLibraryPreset", libIdx, prstIdx),
    savePresetDetailed: (libIdx, prstIdx) => callNative("savePresetDetailed", libIdx, prstIdx),
    saveAsNewPresetDetailed: (name, cat, aut, tag, nts) => callNative("saveAsNewPresetDetailed", name, cat, aut, tag, nts),
    selectLibrary: (idx) => callNative("selectLibrary", idx)
};
