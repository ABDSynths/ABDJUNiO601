# Acciones `clearCustom*Table` en la WebUI — decision

**Estado: implementadas** (2026-11-25). Este fichero era un marcador de posicion
mientras se decidia donde vivian las acciones; queda como registro de la
decision.

## Decision

Se exponen en la UI. El bridge ya estaba completo y probado
(`CalibrationSettings::clearCustom*Table()` en `CalibrationTablesTests`), pero
la WebUI solo tenia IMPORT/EXPORT por tabla: tras importar un CSV no habia
vuelta a la tabla de fabrica sin editar `calibration.json` a mano. Ademas la
etiqueta de cada tabla era texto fijo ("Default Factory Table (N values)"), que
miente en cuanto una tabla importada sobrevive a un reinicio.

La alternativa (dejar constancia de que quedan sin UI) se descarto: el coste es
un boton por tabla y una lectura de estado por el mismo canal
`serviceAction` / `dispatchToJS` que ya usa `calibrationRecoveryStatus`.

## Que se cableo

- **Botones**: uno por tabla en la pestana CALIBRATION de `modals.js`
  (`btn-clear-dac`, `btn-clear-vca`, `btn-clear-lfo-speed`,
  `btn-clear-lfo-ramp`, `btn-clear-sub-level`). Confirman antes de limpiar.
- **Acciones**: `clearCustomDacTable`, `clearCustomVcaTable`,
  `clearCustomLfoSpeedTable`, `clearCustomLfoRampTable`,
  `clearCustomSubLevelTable` (ya existian en `BridgeService.cpp`).
- **Evento de vuelta**: `onCustomTableCleared` con `{ table: <clave> }`, que
  ahora SI tiene consumidor en `ui-modals.js` (badge a fabrica + toast).
- **Badge de estado real**: accion `calibrationTableState` →
  `BridgeService::calibrationTableState()` (los cinco `hasCustom*`) →
  evento `onCustomTableState`. La UI lo pide al abrir el panel
  (`ServiceMode.refreshParams()`), de modo que una tabla importada en una
  sesion anterior se pinta como activa y no como de fabrica.
- **Cableado cubierto**: `Source/Core/Tests/CalibrationBridgeTests.cpp`
  comprueba los nombres exactos de las cinco acciones, el evento de estado, el
  consumidor de `onCustomTableCleared` y que exista un boton por tabla.

## Limites conocidos

- En el backend WASM (`wasm-backend.js`) `serviceAction` es un no-op: los
  botones no hacen nada y el badge se queda en su texto inicial. Es el mismo
  comportamiento que ya tienen IMPORT/EXPORT en ese backend.
- Los `hasCustom*` siguen siendo `bool` sin seqlock (ver `PENDING_TASKS.md`
  §22): el badge puede leer un cambio recien publicado con un frame de retraso,
  nunca un valor a medias.
