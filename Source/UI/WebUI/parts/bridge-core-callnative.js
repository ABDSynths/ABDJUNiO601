// parts/bridge-core-callnative.js — callNative function.
// Cargado antes de bridge-core.js (facade). < 200 L.
function callNative(name, ...args) {
    const backend = getBackend();
    if (!backend) {
        console.error("No JUCE bridge available for", name);
        return Promise.reject("No bridge");
    }
    if (window.__ABD_BRIDGE__ && window.__ABD_BRIDGE__.isNative) {
        if (name === 'setParameter') {
            const cid = canonicalParamId(args[0]);
            const plain = normToPlainParamValue(cid, args[1]);
            paramValuesCache[args[0]] = Number(args[1]);
            paramValuesCache[cid] = Number(args[1]);
            return Promise.resolve(window.__ABD_BRIDGE__.setParameter(cid, plain));
        }
        if (name === 'beginGesture') {
            return Promise.resolve(window.__ABD_BRIDGE__.beginGesture(canonicalParamId(args[0])));
        }
        if (name === 'endGesture') {
            return Promise.resolve(window.__ABD_BRIDGE__.endGesture(canonicalParamId(args[0])));
        }
    }
    if (typeof backend[name] === 'function') {
        try {
            return backend[name](...args);
        } catch (e) {
            console.warn(`[JS Bridge] Direct call to ${name} failed, falling back to emitEvent:`, e);
        }
    }
    if (typeof backend.emitEvent === 'function') {
        const id = promiseId++;
        const p = new Promise((resolve) => {
            const handler = backend.addEventListener("__juce__complete", (data) => {
                if (data && data.promiseId === id) {
                    backend.removeEventListener(handler);
                    resolve(data.result);
                }
            });
            setTimeout(() => { backend.removeEventListener(handler); resolve(null); }, 5000);
        });
        backend.emitEvent("__juce__invoke", { name, params: args, resultId: id });
        return p;
    }
    console.error(`[JS Bridge] Function ${name} not found on backend and emitEvent is not available`);
    return Promise.reject("Not found");
}
