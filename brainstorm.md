# Brainstorm — mejoras del banco del Juno-6

Lista de mejoras para el fixture sintético del 6, sus guardas, la línea base y el banco local.
Nació de revisar `Tests/fixtures/Juno6.csv`, `applyJ6Patch()`, las guardas de
`Juno6PatchBenchTests` y `Juno6LocalPatchBenchTests`.

> **Nota de estado (18-nov-2026).** La lista se escribió con el fixture en **10 filas**. Hoy el CSV
> tiene **14** y la línea base `j6_patches_baseline.csv` también 14, así que las cifras «10 patches»,
> «10 filas» y «9 combinaciones» del texto original describen el punto de partida. Los puntos 1, 3, 4,
> 5, 6 y 7 ya están implementados; el punto 2 (`impulse` en la huella de los bancos de patches) se
> probó en `J6PATCH` y `J6FROMJ60PATCH` y se revirtió por constante (ver §2), y la matriz tiene
> **`SENS_COVERAGE_RESUMEN` emite 10 cubiertas, 13 pendientes y 2 fuera del panel** (8 de los 21 controles de panel, más `poly` y `clicks`).
> El resto sigue pendiente y no se ha empezado.

## Resumen

| # | Mejora | Valor | Coste | Estado |
|---|---|---|---|---|
| 1 | El banco local no acepta un volcado falso | alto | bajo | **hecho** |
| 2 | `impulse` (envolvente) dentro de la huella de los bancos de patches | alto | medio | revertido (ver §2) |
| 3 | El eje PWM/pulso del 6 se ejerce | alto | medio-alto | **hecho** |
| 4 | Política explícita para fixtures ausentes | alto (CI) | mínimo | **hecho** |
| 5 | Contrato literal en vez de guardas derivadas del CSV | medio-alto | bajo | **hecho** |
| 6 | Cobertura del HPF continuo por bandas de fracción | medio | bajo | **hecho** |
| 7 | Invariantes de señal, no solo huellas | medio | bajo | **hecho** |
| 8 | Columnas muertas del fixture (`octaveTranspose`, `volume`) | medio | bajo | pendiente |
| 9 | Conectar el banco local a la ejecución normal | medio | bajo | **hecho** |
| 10 | Cross-model 60↔6 sobre el mismo patch | medio | medio | pendiente |
| 11 | Barrido aleatorio acotado como red de seguridad | medio | medio | pendiente |
| 12 | Regeneración asistida de líneas base | medio-bajo | bajo | pendiente |
| 13 | Detalles menores | bajo | bajo | pendiente |

## Punto de partida (lo que había al escribir la lista)

- `Tests/fixtures/Juno6.csv`: 10 filas, todas con `saw=1`, `pulse=0`, `dcoPwm=0`, `pwmMode=0`,
  `lfoMode=0`, `vcfPolarity=0`, `vcaMode=0`, `octaveTranspose=2`; sub encendido en 4/10.
- Guardas: 10 HPF distintos, 4 escalones + fracciones, 3 chorus, sub on/off, 9 combinaciones
  HPF(escalón)/sub/chorus, 10/10 huellas distintas, comparación de 10 filas.
- Banco local: 100 × 280 bytes, sin ninguna comprobación de que el volcado sea real.

---

## 1. Que el banco local no acepte un volcado falso — **hecho**

Hoy (entonces) un fichero de 28 000 bytes todo a cero pasaba el test y escribía «Comparados 100
patches»: el banco no exigía que los 100 patches sonaran distintos ni que los campos tuvieran forma
válida. Es la única barrera entre «el rig sigue bien» y «has apuntado `JUNO6_PATCHES_PATH` a un
fichero equivocado o truncado»; además delata deriva del struct de origen (un campo añadido o
reordenado en UltraMaster haría leer basura en los offsets `8 + f*8`).

*Implementado:* `validateJ6LocalRecord()` (34 campos finitos; interruptores `{0,1}`; `pwmMode` en
`-1..1`; coro `{0,1}`; `volume` y deslizadores en `[0,1]`; octava `[0,2]`), `readJ6LocalRecord()`,
la puerta `expectEquals(distinctPrints.size(), 100)` y el canario del swap conocido sustain/release
(campos 31/30) en `J6LocalDumpShapeTests`. `scripts/test_local_bank.py` cubre hoy tres escenarios
(el caso sin fichero sale con `SKIP`; luego tamaño, válido y todo a cero debe fallar); la forma rota en el campo 21 se cubre en
`J6LocalDumpShapeTests`.

## 2. `impulse` (envolvente) fuera de la huella de los bancos de patches — **revertido**

`measure()` calcula `impulse` y la línea base de escenarios lo compara, pero `renderPatchBank()` lo
descarta: las líneas base de patches solo guardan `rms, peak, zcr, centroid`. Dos patches que solo
difieren en ataque 0,01 vs 0,45 mueven el RMS un poco y la huella apenas se entera. En el banco del 6
el ADSR es lo único que aporta el modelo frente al corpus del 60.

*Propuesta:* añadir `impulse` a la huella de los bancos de patches y regenerar las cinco líneas base
(o empezar por J6 y J6-from-J60). Al ser regeneración, conviene hacerlo como cambio aislado y
revisable.

*Revertido (19-nov-2026):* la columna se añadió y se quitó en el mismo cambio. `impulse` sale
~3,99598 en las **70** filas de `J6PATCH` y `J6FROMJ60PATCH`, así que las 70 comparaciones no podían
fallar por patch: solo ensanchaban la tolerancia (1 % → 2 %) y aceptaban `[3,916; 4,076]` en todas.
El impulso DC ya tiene guarda global en `render_baseline.csv`. `renderPatchBank()` vuelve a emitir y
comparar `rms, peak, zcr, centroid` en todos los bancos, y `expectFingerprintMatches()` compara
`impulse` al 1 % solo cuando la fila lo trae.

## 3. El eje PWM/pulso del 6 no se ejercía — **hecho**

`dcoPwm=0`, `pwmMode=0` y `pulse=0` en las 10 filas: el README lo admitía («el mapeo de PWM no se
ejerce»). PWM MODE L/M/E y la onda de pulso son la firma del Juno-6 y el motor tiene ramas distintas
por modo que el banco sintético nunca tocaba.

*Implementado:* cuatro filas nuevas (`J6P 11`–`J6P 14`) con los tres modos — LFO (`0`, `dcoPwm`
0,45), MAN (`1`, 0,30), ENV (`2`, 0,60) — y un pulso sin PWM (`dcoPwm = 0`), todas con `pulse = 1`.
El contrato literal `kContract` fija, fila a fila, modo, profundidad, pulso y sierra; recoge los
tres modos con profundidad, un patch de pulso puro y las diez filas de HPF/sub/chorus con
`dcoPwm = 0` y `pulse = 0`. Línea base regenerada (14 filas) y README/roadmap actualizados.

## 4. Falta una política clara para fixtures ausentes — **hecho**

Los bancos J60, J6, J6-from-J60 y J106-KR hacían `return` con skip si no encontraban el CSV: la suite
salía con código 0 y sin filas comparadas. En un checkout sin `Tests/fixtures`, «todo verde» no
significaba nada.

*Implementado:* `JUNO_REQUIRE_FIXTURES=1` convierte en fallo el skip autorizado (gana a
`JUNO_ALLOW_MISSING_FIXTURES=1`), con casos propios en `FixturePolicyTests`. Lo activan
`verify_all_models.bat`, el workflow de CI y `scripts/check_strict_fixtures.py`; el script
comprueba una raíz sin fixtures en modo permisivo y estricto, y una raíz con todas las fixtures
menos `Juno6.csv` para exigir que el fallo nombre ese fichero concreto. El caso de un fichero
presente ya lo cubre `FixturePolicyTests`.

## 5. Sustituir las guardas derivadas del CSV por un contrato literal — **hecho**

Las guardas (10 HPF, 4 escalones, 9 combinaciones) se recalculaban desde el propio CSV: detectaban
que quitaras una fila, pero no que editaras una manteniendo los recuentos (cambiar el HPF de 0,66 a
0,67 conserva 10 valores, 4 escalones y 9 combinaciones). La guarda era «coherente consigo misma»,
no «coherente con lo acordado».

*Implementado:* `kContract` en `Juno6PatchBenchTests`, una fila por patch con HPF, escalón, banda de
fracción, sub, chorus y PWM/pulso; la cobertura (10 HPF, 4 escalones, 3 chorus, sub on/off, 9
combinaciones) está fijada en esa tabla, y el CSV se compara contra ella fila a fila.

## 6. Cobertura del HPF continuo por bandas de fracción — **hecho**

Solo se exigía que existiera alguna fracción (`anyFractionalHpf`); un cambio que dejara todas las
fracciones en 0,02 habría pasado. `hpfFreqFine` es la única pieza que el corpus del 60 no puede
aportar: es exactamente lo que el banco sintético existe para cubrir.

*Implementado:* el contrato declara la banda de cada fila (cuartos de la fracción, `0..3`) y exige
las cuatro bandas presentes. En las diez filas del bloque HPF/sub/chorus, `applyJ6Patch` calcula
`hpf * 3`, separa escalón y fracción y asigna `floor(fracción * 4)`; en el orden del fixture las
fracciones son `0,00, 0,54, 0,02, 0,41, 0,74, 0,98, 0,34, 0,24, 0,00, 0,84` y las bandas
`0, 2, 0, 1, 2, 3, 1, 0, 0, 3` (banda 0: 4 filas; bandas 1, 2 y 3: 2 filas cada una). Esos
diez valores coinciden uno a uno con la columna `band` de `kContract`.

## 7. Invariantes de señal, no solo huellas — **hecho**

Tres comprobaciones independientes de la línea base, que no necesitan regenerar nada:

- **HPF monótono:** a igual resto de parámetros, el centroide sube con `hpfFreq`/`hpfFreqFine`.
  Detecta una ley de HPF rota sin depender de números copiados.
- **Sub audible:** con `subEnabled` y nivel alto hay más energía por debajo de ~110 Hz que con el sub
  apagado (par diferencial sobre el mismo patch).
- **Chorus:** el mismo patch con chorus 0/I/II da tres huellas distintas y monótonas en
  anchura/energía; el banco sintético ya no duplica esta comprobación.

Son las aserciones que sobreviven a una regeneración de línea base. Están **integradas** en
`Juno6SensitivityTests` + `RenderRig.h`, que compilan y corren (`CMakeLists.txt:428`, `Juno6Sensitivity`,
20 comprobaciones); las tres invariantes pasan (HPF, sub y chorus I/II). El `.cpp`, `RenderRig.h` y la
línea de `CMakeLists.txt` están en el índice y en `HEAD`, así que un clon limpio las ejecuta. Además
la auditoría de mutación pasa: los diez mutantes mueren en su fila (20 de 20), incluido
`hpf_fraccion_ignorada`. El banco J6 conserva el contrato y la línea base, sin repetirlas.

## 8. Columnas muertas en el fixture del 6 — pendiente

`octaveTranspose` y `volume` están en el CSV y el mapper los ignora; además `dcoRange = 1` está
fijado a mano y `vcaLevel = 0.5` también. Resultado: el rango de octava (16'/8'/4') no se prueba en
el banco sintético —solo llega por el corpus del 60— y dos columnas sugieren una cobertura que no
existe.

*Propuesta:* mapear `octaveTranspose` a `dcoRange` con 2–3 filas en 16' y 4', o eliminar las columnas
y decirlo en el README. Preferible mapearlo: es un control real del panel del 6.

## 9. Conectar el banco local a la ejecución normal — **hecho**

`scripts/test_local_bank.py` funciona (tres escenarios más el `SKIP` sin variable), pero no estaba en la ejecución
normal: solo corría si alguien lo invocaba a mano.

*Implementado:* test CTest `Juno6LocalBank` en `CMakeLists.txt`; con
`JUNO6_PATCHES_PATH` ausente imprime `SKIP` y sale con 0, y con la variable presente
ejecuta los tres escenarios (el cuarto caso, sin variable, es el `SKIP`). Verificado el 20-nov-2026
desde la raíz con `ctest --test-dir build_supersix -C Release -R Juno6LocalBank -V`: `Passed` en los
dos modos, `rc=0`; sin `-C Release` el test no arranca (generador multi-config).
Todo esto está en el repo: `scripts/test_local_bank.py`, `Tests/fixtures/J6_SENSITIVITY_MATRIX.md`
y el `add_test` están en `HEAD`; la CI ejecuta `ctest -L local-bank` en las filas J-6, así que el verde
también viaja al job.

## 10. Cross-model 60↔6 sobre el mismo patch — pendiente

El corpus del 60 se renderiza en el 60 y en el 6 con líneas base separadas, pero nadie compara entre
modelos. Con panel idéntico (y el HPF como única diferencia conocida), dos modelos que comparten
DCO/VCF/ADSR/VCA deberían dar huellas próximas; una divergencia grande señalaría una rama
`getValueForModel` filtrándose donde no debe.

*Propuesta:* comparación relativa `centroid6/centroid60` y `rms6/rms60` con tolerancia amplia, solo
como alarma (log + `expect` laxo), no como línea base.

## 11. Barrido aleatorio acotado como red de seguridad — pendiente

Un puñado de patches pseudoaleatorios con semilla fija (p. ej. 20) comprobando solo invariantes
duros: sin NaN/Inf, pico < 1,2, sin silencio y estabilidad al repetir el render. No guarda huellas.
Los patches curados evitan combinaciones extremas (resonancia alta + `envAmount` alto + chorus II)
donde viven las inestabilidades; con semilla fija es reproducible y no ensucia líneas base.

## 12. Regeneración asistida de líneas base — pendiente

La regeneración es manual y está descrita en prosa en el README («ejecutar y copiar las líneas
`J6PATCH,` sin el prefijo»). Es el paso donde un cambio de comportamiento se cuela como «nueva
verdad»; la línea base del 6 se regeneró a mano al añadir las cuatro filas de PWM.

*Propuesta:* un script que extraiga las líneas del log a los CSV, con `--check` que falle si el
fichero cambiaría. Así la regeneración es un diff revisable en vez de un copiar-pegar.

## 13. Detalles menores, solo si se tocan esas zonas — pendiente

- `vcfPolarity` y `vcaMode` constantes en el fixture del 6 (la cobertura real viene del corpus del
  60; es barato añadir una fila con I y otra con G al bloque de HPF/sub/chorus).
- `noise` nunca pasa de 0,06: el generador de ruido del 6 no se prueba con un nivel audible.
- Envolventes: el render de 0,9 s con ataques de 0,45–0,55 deja los pads a medio camino; si se añade
  `impulse` (punto 2), conviene revisar si 0,9 s basta o hace falta un segundo render largo para los
  patches lentos.

---

# Red de pruebas y entrega — 17-nov-2026

Origen: cola de mensajes de una sesión larga (carga estricta de fixtures J60/J6/KR-106,
revisión de warnings y bundles VST3, y una propuesta de 20 mejoras para la red de pruebas).
Aquí entra solo lo que **no** está en los puntos 1–13; el solape se marca entre corchetes.
Primero lo que aquella sesión daba por roto y ya no lo está, para que nadie lo reabra.

## Ya resuelto en el árbol actual (no reabrir)

- **`vcfFbScale`**: era `C4189` («se lee y no se usa»). Hoy `JunoVCF` lo aplica: `mFbScale`
  escala la realimentación del OTA. Ya no es un mando muerto.
- **`getCurrentPosition`** (`C4996`): migrado a `getPosition()` en `PluginProcessor`.
- **`moduleinfo.json`**: ya es JSON estricto. Verificado hoy con `json.load` en los bundles de
  `build_j60`, `build_j106` y `build_j6`; el arreglo es el paso `scripts/sanitize_moduleinfo.cmake`.
- **Identidad VST3**: el 6 ya lleva código propio (`J006`). El 60 y el 106 comparten `J106`
  **a propósito** (no romper bundles instalados). Falta el test que lo fije, no el cambio.
  Los tres bundles siguen con `Vendor: "yourcompany"`, `Version: "0.0.1"` y URL/E-Mail vacíos.
- **`kV4Hz.bin`**: `DacHzTable.h` ya compila `kr106::kV4Hz`; el `.bin` suelto de `Release/` es
  residuo de builds antiguos y no hay que empaquetarlo.
- **Datos de test versionados**: `BaselineCoverage.h`, `Tests/fixtures/Juno6.csv`,
  `KR106_J106.csv` y `j6_patches_baseline.csv` ya están en git. Queda
  **`Tests/baseline/baseline_manifest.json` sin trackear**, y `TestRepoFile` lo exige con
  política `repo`: en un clon limpio se falla en cerrado. Es el único P0 real que sobrevive de
  aquella lista (y parte del rojo de `verify_all_models.bat`).

## Pendiente, por valor

| # | Mejora | Por qué merece la pena | Valor | Coste |
|---|---|---|---|---|
| T1 | Registrar las suites en `ctest` | `ABDShared_SynthCore_Tests` se compila pero no hay `add_test` en ninguna parte (solo `Scope` lo tiene). Con `enable_testing` + `add_test` se gana `-R`, `-j`, `--output-on-failure` y un único punto de entrada | alto | mínimo |
| T2 | Salida JUnit/XML y código de salida con el número de fallos | Hoy un fallo es «exit 1» y 2 324 checks que hay que leer a mano; con XML cada fallo es una anotación del PR | alto | medio |
| T3 | Filtro por suite (`--only=EnvelopeAnalog`) | El bucle real es «una suite, veinte veces»; sin filtro se recompila y se corren los 2 324 checks cada vez | alto | bajo |
| T4 | Contratos de cabecera para J6 y KR-106 | El 60 ya valida sus 28 etiquetas (`J60HeaderContractTests`); el 6 y el KR solo miran `name` y `chorus`, y `getFloatValue()` convierte basura en 0: columnas desordenadas cargan datos falsos sin protestar | alto | bajo |
| T5 | Manifiesto de procedencia de fixtures y líneas base | `baseline_manifest.json` cubre las baselines; para los CSV falta decir origen (medido en hardware, fecha, equipo), hash y versión de esquema. Sin eso, un baseline es inservible a los seis meses | medio-alto | bajo |
| T6 | Tolerancias con nombre y motivo (`exact`/`near(x, y, tol)`/`within`) | Vimos `1.0e-6` y `0.78..0.84` sin rastro de por qué; un cambio en el `pow` tumbó un check sin decir nada. Un check que prohíba literales de tolerancia sueltos cierra el círculo | medio-alto | bajo |
| T7 | Test «el parámetro hace algo» sobre el `ParameterLayout` | Mueve cada parámetro al 0 % y al 100 % y exige que la salida cambie, o que esté en una lista blanca razonada. Habría cazado `vcfFbScale` y su familia sin que nadie lo buscara | alto | medio |
| T8 | Test de estructura del bundle VST3 | `moduleinfo` lo escribe un helper de JUCE, no el proyecto: JSON estricto, CID distinto por modelo salvo el alias 60/106 documentado, y vendor/versión que no sean de plantilla. Ninguna suite lo nota hoy | alto | bajo |
| T9 | Auditoría de tiempo real por motor | El Arpeggiator ya cuenta alojamientos (`operator new` alrededor de `generate()`); extenderlo a LFO, ADSR, VCF, chorus y tape detecta el pecado clásico de audio sin oír nada | medio-alto | medio |
| T10 | Guardas de NaN/Inf y denormales con semilla fija | Barrido por los extremos (attack 0,001, curvas ±1, `timeScale` 0) con 10⁶ muestras y aserción de finitud; cubre el hueco de «solo probé valores razonables» | medio | bajo |
| T11 | Property tests con semilla fija | Monotonía de attack/decay, estabilidad del VCF (`|H| ≤ 1` en todo el barrido) y round-trip de serialización de presets, sin flakiness | medio | medio |
| T12 | Invariantes por modelo en `JunoUnitTests` | La suite corre sin defines fijos y CI la compila tres veces igual; aprovechar esas tres compilaciones para assertar nombre de producto, routing y rangos por modelo convierte un build redundante en cobertura | medio | bajo |
| T13 | Golden hashes en vez de CSV grandes | SHA-256 de los primeros N samples por caso, tabla pequeña y regenerable: detecta deriva entre compiladores, `/arch` y optimizaciones sin mantener megabytes | medio | medio |
| T14 | Un solo motor de configure+build en los scripts | El esqueleto está copiado en seis `.bat`. `:ConfigureRetry` ya centraliza el reintento `--fresh`; falta el resto, y con `--dry-run` se podrían probar los flujos en vez de clonarlos a mano | medio | medio |
| T15 | Fallar si `ABDShared` resuelve al legacy | `canonical` (`../ABDShared/Code`) gana a legacy, pero nadie lo comprueba: se pueden pasar horas tocando el árbol que no se enlaza. El configure ya imprime la ruta; convertirlo en test es una línea | medio | mínimo |
| T16 | Caché de build en CI y captura del log cuando `CL.exe` sale 1 sin diagnóstico | ~20 min por runner y tres modelos; y el fallo mudo con `--parallel` ya apareció dos veces | medio | bajo |
| T17 | Regeneración de líneas base como herramienta con `--check` | Es el punto 12 de arriba, pero con la política escrita: regenerar solo con justificación, en el mismo PR, nunca «para que pase» | medio | bajo |
| T18 | Cobertura acotada y mutación limitada a EnvelopeAnalog/LfoAnalog | Dirige el esfuerzo donde ya se vio que un cambio numérico se cuela o revienta tres checks a la vez | medio-bajo | alto |
| T19 | Smoke de arranque automatizado de los Standalone | La prueba de humo de los dos binarios se hace a mano; un test headless (ventana, cierre limpio, sin `Application Error`) cierra el hueco entre «compila» y «arranca» | medio-bajo | medio |
| T20 | Presupuesto de warnings en CI | El build limpio de `build_j60` da 11 warnings (5 `C4100`, 4 `C4244`, 1 `C4456`, 1 `C4458`); sin un contador que falle al subir, la limpieza se deshace en dos semanas | medio-alto | bajo |

## Correcciones a la lista original (1–20)

La lista llegó escrita contra un árbol anterior. Al confrontarla con el estado de hoy, seis
afirmaciones ya no son ciertas del todo:

- **Punto 1 (versionar los datos)**: `BaselineCoverage.h`, `Juno6.csv`, `KR106_J106.csv` y las seis
  líneas base (`j60`, `j6`, `j6_from_j60`, `j106`, `j106_kr`, `render`) están **trackeadas**. Quedan
  sin trackear solo `Tests/baseline/baseline_manifest.json` —que sí bloquea, por la política `repo`
  de `TestRepoFile`— y `Tests/fixtures/KR106_Presets.h`, que no se incluye desde ningún `.cpp` (solo
  se menciona en comentarios), así que no rompe la compilación. El trabajo real del punto 1 es un
  `git add` del manifiesto y decidir si el `.h` se versiona como procedencia del banco KR o se ignora.
- **Punto 5**: los dos CSV del 6 y del KR sí están versionados; el hueco que queda es el contrato de
  cabecera (T4), no el `git add`.
- **Punto 8**: `fbScaleVal` ya se aplica (`mFbScale`). El test «el parámetro hace algo» (T7) sigue
  mereciendo la pena, pero ya no puede contar ese caso como ejemplo vivo.
- **Punto 9**: `moduleinfo.json` ya es JSON estricto en los tres bundles y `kV4Hz.bin` ya no se lee.
  Del test queda lo que ninguna suite cubre: CID distinto por modelo (60 y 106 comparten `J106` a
  propósito) y metadatos que no sean de plantilla (`yourcompany`, `0.0.1`, URL/E-Mail vacíos).
- **Punto 16**: el legacy ya no rompe el configure: `ABDSharedCode/CMakeLists.txt` omite
  `AudioComparator` con un `STATUS` cuando faltan sus fuentes (movidas a `_Deprecados`). El riesgo
  que queda es el original: optimizar el árbol que no se enlaza.
- **Punto 18**: `regen_baselines.py` existe solo en `../ABDSharedCode/tools/` (24 KB); no hay copia en
  `ABDShared/Code` ni en este repo. Versionarlo empieza por decidir en cuál de los tres debe vivir.

Correspondencia: T1–T19 son, en orden, los puntos 2–20 de la lista original; T20 (presupuesto de
warnings) es nuevo; el punto 1 no tiene fila porque es un `git add`, no una mejora.

## Si solo hubiera tres

`T1`, `T7` y commitear `Tests/baseline/baseline_manifest.json`. El primero porque sin `ctest` cada
rojo cuesta arqueología; el segundo porque es el único que habría encontrado un defecto real ya
presente (`vcfFbScale`) sin que nadie lo buscara; el tercero porque hoy deja la verificación completa
en rojo en un clon limpio y contamina cualquier lectura de los demás fallos.

---

# Verificación y CI — 17-nov-2026 (segunda pasada)

Tres cosas se han cerrado desde que se escribió la lista T1–T20 y no hay que reabrirlas: **T1**
(`ctest` con las dos suites), **T3** (`--only=<subcadena>` en `JunoUnitTests` y en
`ABDShared_SynthCore_Tests`, y cero coincidencias devuelve 2) y **T7** (`ParameterEffectTests`
barre los 84 IDs al 0 % y al 100 %). El manifiesto y las cuatro líneas base que T5/18.15.1 daban
por ausentes están trackeados.

## Lo que toca al banco (no está en ningún otro sitio)

- **Validar el esquema de los fixtures antes de la suite.** Un CSV con una columna desordenada hoy
  se convierte en cientos de checks rojos; `StrictCsv` ya lee estricto, falta el validador que
  corra *antes* y diga «la columna 12 no es un entero» una sola vez. Cubre también
  `baseline_manifest.json` con su JSON Schema (18.15.16 lo quiere generable; esto lo quiere
  validable).
- **WAV del caso que falla.** El rig ya renderiza 1,5 s por escenario y por patch; cuando una fila
  no cuadra, escribir ese render a un temporal y adjuntarlo al run hace el triaje inmediato. Es el
  único punto de la lista donde «medir» se convierte en «oír».
- **Tiempo por banco y por test.** La suite completa son 167 s en un modelo; sin un presupuesto
  publicado, un banco que se vuelve O(n²) o un render largo añadido sin querer solo se nota cuando
  el job toca el timeout.

El resto de propuestas nuevas (sanitizers, fuzzing de importadores, gate de «la suite registrada es
la que corrió», entorno hermético, resumen en `$GITHUB_STEP_SUMMARY`, toolchain registrado, paridad
Linux↔Windows, crash dumps y sharding) vive en `roadmap.md` §18.17, para no mantener dos listas.

---

# Backlog cruzado — 17-nov-2026

Espejo de `roadmap.md` §18.19. Recoge lo que faltaba **aquí** (la red de pruebas y CI de T1–T20 que
no tiene ficha en roadmap, y las ideas nuevas de la revisión de los informes) y deja también las
filas del banco con su esfuerzo, dependencia y valor, para que este fichero se lea solo. El detalle
largo sigue en su sitio: `roadmap.md` §18.15–§18.18 y los puntos 1–13 de arriba. **Si se toca una
fila, se toca en los dos ficheros.** Ninguna de estas ideas está empezada.

| # | Idea | Esfuerzo | Depende de | Valor esperado |
|---|---|---|---|---|
| 18.19.1 | Versionar `brainstorm.md` | mínimo | — | alto: hoy está sin trackear (`??`); un `git clean -fd` se lleva el backlog entero. En Windows `BRAINSTORM.MD` resuelve al mismo fichero, así que un `git add` cubre las dos grafías |
| 18.19.2 | Segunda pasada de `INFORME_AUDITORIA_J106.md` | bajo | decisión del autor (solo referencias / referencias + nota / anexo) | alto: 146 citas, 10 a código que ya no existe y 8 hallazgos cerrados con la prosa obsoleta; el del J60/J6 ya está corregido |
| 18.19.3 | `scripts/check_audit_refs.py --check` | bajo-medio | 18.19.2 | alto: las dos pasadas del J60/J6 se hicieron a mano (30 tokens de línea corregidos, 8 el último día) y el patrón se repite en cada auditoría. Resuelve cada `ruta:línea` contra el árbol y, con `--from-commit <sha>`, contra el commit auditado; falla si el fichero no existe o la línea se sale |
| 18.19.4 | Guarda del fade 40/60 del LFO **[HECHO 17-nov]** | bajo | — | alto: `JunoLfoAnalogFadeGuardTests` fija la RC del perfil y que `analog.setDelay(0.0f)` siga antes de `nextSample()`. No reabrir |
| 18.19.5 | `impulse` en la huella de los bancos de patches (`brainstorm.md` 2) | medio | 18.19.11 | alto: el ADSR es lo único que aporta el 6 frente al corpus del 60 y hoy solo mueve el RMS |
| 18.19.6 | Invariantes de señal: HPF monótono, sub audible, coro I/II (`brainstorm.md` 7) **[HECHO: `Juno6SensitivityTests.cpp` y `RenderRig.h` en `HEAD`; 20/20 comprobaciones y 10/10 mutantes muertos]** | bajo-medio | — | alto: no necesitan regenerar nada y sobreviven a cualquier regeneración; es la única red que no depende de números copiados |
| 18.19.7 | Columnas muertas del fixture (`octaveTranspose`, `volume`, `dcoRange`, `vcaLevel`) (`brainstorm.md` 8) | bajo | contrato literal (`brainstorm.md` 5, hecho) | medio: hoy el banco sintético no prueba 16'/8'/4' y dos columnas fingen cobertura |
| 18.19.8 | Banco local en ctest (`scripts/test_local_bank.py`) (`brainstorm.md` 9) **[HECHO: script, `add_test` y test en `HEAD`; CI ejecuta `ctest -L local-bank` en J-6]** | bajo | ctest ya existe (T1, hecho) | medio: ya se ejecuta en ctest; sigue siendo la barrera contra apuntar `JUNO6_PATCHES_PATH` a un volcado falso |
| 18.19.9 | Cross-model 60↔6 sobre el mismo patch (`brainstorm.md` 10) | medio | líneas base del 60 y del 6 (hechas) | medio: alarma barata de un `getValueForModel` filtrándose donde no debe |
| 18.19.10 | Barrido aleatorio acotado con semilla fija (`brainstorm.md` 11) | medio | 18.19.16 (arnés de finitud) | medio: cubre combinaciones extremas (resonancia alta + `envAmount` alto + coro II) que los patches curados evitan |
| 18.19.11 | Regeneración asistida de líneas base con `--check` (`brainstorm.md` 12) | bajo | — | medio-alto: es el paso donde un cambio se cuela como «nueva verdad»; convierte el copiar-pegar en un diff revisable |
| 18.19.12 | Detalles menores del fixture (`brainstorm.md` 13) | bajo | 18.19.5 si se tocan envolventes | bajo: polaridad I, `vcaMode` G, ruido audible y ventana de 0,9 s para pads lentos |
| 18.19.13 | Salida JUnit/XML y código de salida con el número de fallos (T2) | medio | ctest (T1, hecho) | alto: hoy un fallo es «exit 1» entre miles de checks; con XML cada fallo es una anotación del PR |
| 18.19.14 | Contratos de cabecera para J6 y KR-106 (T4) | bajo | — | alto: el 60 valida sus 28 etiquetas y los otros dos no; `getFloatValue()` convierte basura en 0, así que una columna desordenada carga datos falsos sin protestar |
| 18.19.15 | Auditoría de tiempo real por motor (T9) | medio | — | medio-alto: el arpegiador ya cuenta alojamientos; extenderlo a LFO, ADSR, VCF, coro y cinta caza el pecado clásico de audio sin oír nada |
| 18.19.16 | Guardas de NaN/Inf y denormales con semilla fija (T10) | bajo | — | medio: barrido por los extremos (attack 0,001, curvas ±1, `timeScale` 0) con 10⁶ muestras y aserción de finitud |
| 18.19.17 | Property tests con semilla fija (T11) | medio | `--only=` (T3, hecho) | medio: monotonía de attack/decay, `|H| ≤ 1` del VCF en todo el barrido y round-trip de presets, sin flakiness |
| 18.19.18 | Invariantes por modelo en `JunoUnitTests` (T12) | bajo | 18.18.2 (fila del modelo 0 en la matrix) | medio: convierte las tres compilaciones de CI en cobertura de nombre de producto, routing y rangos |
| 18.19.19 | Golden hashes en vez de CSV grandes (T13) | medio | 18.17.9 (paridad Linux↔Windows) | medio: SHA-256 de los primeros N samples por caso; detecta deriva por compilador o `/arch` sin mantener megabytes |
| 18.19.20 | Un solo motor de configure+build en los scripts (T14) | medio | 18.18.7 (runner local) | medio: el esqueleto está copiado en seis `.bat`; con `--dry-run` se prueban los flujos en vez de clonarlos a mano |
| 18.19.21 | Caché de build en CI y captura del log cuando `CL.exe` sale 1 sin diagnóstico (T16) | bajo | — | medio: ~20 min por runner y tres modelos; el fallo mudo con `--parallel` ya apareció dos veces |
| 18.19.22 | Cobertura acotada y mutación limitada a `EnvelopeAnalog`/`LfoAnalog` (T18) | alto | suite rápida (`--only=`) | medio-bajo: dirige el esfuerzo donde ya se vio que un cambio numérico se cuela o revienta tres checks a la vez |
| 18.19.23 | Smoke de arranque automatizado de los Standalone (T19) | medio | pipeline CDP actual | medio-bajo: cierra el hueco entre «compila» y «arranca»; hoy la prueba de humo de los dos binarios es manual |
| 18.19.24 | Presupuesto de warnings en CI (T20) | bajo | — | medio-alto: 11 warnings en el build limpio de `build_j60` (5 `C4100`, 4 `C4244`, 1 `C4456`, 1 `C4458`); sin contador que falle al subir, la limpieza se deshace en dos semanas |

*Ya tienen sitio o están hechos (no reabrir)*: T1 y T3 (ctest y `--only=`, 17-nov), T5 ≈ 18.15.4,
T6 ≈ 18.15.5, T7 (`ParameterEffectTests`), T8 = 18.16.3, T15 = 18.18.1, T17 = 18.19.11, y 18.16.1
no está cerrado: `Source/Core/Tests/` tiene 35 ficheros y solo 26 están en `HEAD`; siguen sin
trackear `BaselineManifestTests.cpp`, `Juno6SensitivityTests.cpp` y `RenderRig.h`. Quedó cerrado
18.19.8 y también 18.19.6 (20/20 comprobaciones y auditoría de mutación 10/10).

**Orden recomendado**: 18.19.1 (un minuto) → 18.19.2 y 18.19.3 (que el informe deje de mentir y no
pueda volver a hacerlo) → 18.19.11 (hace revisable todo lo demás) → 18.19.5 → 18.19.7 → 18.19.9/10/12
→ el resto de T por valor (18.19.13, 18.19.14,
18.19.21, 18.19.16).

---

# Referencias DM12 y cobertura del panel — espejo de `roadmap.md` §18.20–§18.22

Estas tres secciones son espejo literal de `roadmap.md`. No estaban en ninguno de los dos
documentos: el inventario de lo que el 6/60 hereda del DeepMind 12, el plan de cobertura del
panel del 6 con su matriz de sensibilidad, y las decisiones que quedan abiertas (alcance de la
guarda del fade, el `4.20` del VCF y la procedencia de las líneas base). Igual que en 18.19,
si se toca una fila se toca en los dos ficheros. Nada de esto está implementado.

## 18.20 Inventario de referencias heredadas del DeepMind 12 [PENDIENTE]

El 6/60 comparte motores con otros proyectos de la suite vía `ABDShared/Code/SynthCore`, y uno de
ellos viene de la especificación del DeepMind 12 (ADR-007). Este es el inventario de lo que hoy
puede meter esa referencia en el audio del Juno-6, con su neutralización y su guarda. Lo que no sale
de aquí no es herencia DM12 y no debe tratarse como tal.

| # | Pieza | Dónde entra | Qué trae del DM12 | Neutralización hoy | Guarda | Decisión abierta |
|---|---|---|---|---|---|---|
| 18.20.1 | `abd::synth::LfoAnalog` (`SynthCore/LfoAnalog.h`) | `JunoLFO.h:8,103` (miembro `analog`) | reparto 40/60 de la rampa de delay y su forma de onda | `JunoLFO.cpp:218` `setDelay(0.0f)`; `:35` `setShape(kTriangle)`; `:217` `setRate(profile.rateHz(...))` | `JunoLfoAnalogFadeGuardTests` (`ModelRoutingTests.cpp:2313-2451`): RC del perfil en cinco puntos y `setDelay(0.0f)` antes de `nextSample()` | Si la guarda se queda en vigilar `analog.setDelay(` o pasa a «ningún setter de fade con argumento distinto de 0 en la rama analógica»; ADR-007 sigue descartando `setDelayShape` |
| 18.20.2 | `LfoAnalog` fase y trigger | `JunoLFO.cpp:99` (`analog.trigger()`, sólo en MAN) | rearme de fase por flanco | AUTO deja el LFO libre; MAN rearma por tecla | `RenderFingerprintTests.cpp:1606-1621` (AUTO y MAN dan huellas distintas) | ninguna |
| 18.20.3 | `abd::synth::EnvelopeAnalog` | no se incluye en este repo: de `SynthCore/` sólo entran `LfoAnalog`, `JunoLfoProfile`, `JunoDcoLfoDepth` y `ArpeggiatorJuno` | motor de envolvente genérico de la suite | no aplica, no está en la cadena de audio | ninguna | Si alguna vez se conecta al 6/60, decidir si su envolvente es la del 6 (RC más cuantización DAC) o heredada; hoy no hay evidencia de que sea DM12 |

**No son herencia DM12** (para que nadie los meta en el inventario): `JunoLfoProfile` (ley del
circuito del 6/60), `JunoDcoLfoDepth` (tabla medida del 6) y `ArpeggiatorJuno` (arpegiador del 60/6).
Los tres viven en `SynthCore` por la regla de promoción de ABDShared, no por venir del DM12.

## 18.21 Plan de cobertura de panel del J6 y matriz de sensibilidad [PARCIAL: 10 filas cubiertas]

Base: los controles del panel del 6 del informe §3 (`vcaLevel` es EXTRA del plugin y no cuenta como
control del panel), el fixture `Tests/fixtures/Juno6.csv` (14 filas, 28 columnas) y el contrato literal de
`Juno6PatchBenchTests`. **La matriz es de expectativas, no de números medidos**: su meta es que cada
control mueva al menos una métrica con signo conocido en un par de patches que sólo difieran en él,
que es la invariante de `brainstorm.md` 7 / 18.19.6.

Implementación: `Juno6SensitivityTests` (`Source/Core/Tests/Juno6SensitivityTests.cpp`), con el rig
compartido en `Source/Core/Tests/RenderRig.h`. El libro de cobertura y la auditoría de mutación
están en `Tests/fixtures/J6_SENSITIVITY_MATRIX.md`; las filas marcadas «cubierto» ya se ejecutan
y las pendientes siguen abiertas.

**Cobertura hoy** (valores distintos en las 14 filas). `SENS_COVERAGE_RESUMEN` emite **10 cubiertas, 13 pendientes y 2 fuera del panel**: 8 de los 21 controles de panel, más `poly` y `clicks`, que no son barridos de un control.

| Control del panel | id / columna | En el fixture | Guarda que lo fija | Hueco |
|---|---|---|---|---|
| RANGE 16'/8'/4' | `dcoRange` / `octaveTranspose` | constante `2.0` y el mapper la ignora | `range`: f0 en cents (16'/8'/4') | el fixture no ejerce el mapeo (18.19.7) |
| SUB on/off y nivel | `subEnabled`, `sub` | 2 / 7 valores | contrato de sub on/off | — |
| PWM (anchura) | `dcoPwm` | 4 valores (0 / 0,30 / 0,45 / 0,60) | `kContract` | — |
| MODE PWM | `pwmMode` | 3 valores (0, 1, 2) | `kContract` (modo, profundidad, pulso y sierra por fila) | — |
| PULSE y SAW | `pulse`, `saw` | 2 / 2 valores | `kContract` | — |
| LFO RATE | `lfoRate` | 11 valores | huellas distintas y tasa del perfil | — |
| LFO DELAY | `lfoDelay` | 10 valores | `JunoLfoDelayCapTests` en el motor | el banco no mide el fade, sólo la huella |
| LFO AUTO/MAN | `lfoMode` / `lfoTrig` | constante `0` | `RenderFingerprintTests.cpp:1606-1621` | el fixture no ejerce MAN |
| LFO→DCO | `dcoLfo` | 8 valores | huellas | el banco no prueba profundidad por modelo (`JunoDcoLfoDepthTests` sí) |
| HPF escalón y fracción | `hpf` | 10 valores, 4 bandas | `kContract` (banda por fila) | — |
| VCF FREQ | `vcfFreq` | 12 valores | huellas | — |
| VCF RES | `vcfRes` | 7 valores | huellas | sin invariante de resonancia |
| VCF ENV ± | `vcfPolarity` | constante `0` | — | sin cobertura (18.19.12) |
| VCF ENV | `vcfEnv` | 7 valores | huellas | — |
| VCF LFO | `vcfLfo` | 8 valores | huellas | — |
| VCF KYBD | `vcfKey` | 7 valores | huellas | el rig usa siempre C4: sin escenario por nota |
| VCA ENV/GATE | `vcaMode` | constante `0` | — | sin cobertura |
| VCA LEVEL | `vcaLevel` | no está en el CSV | — | EXTRA del plugin, fuera del panel |
| ENV ATTACK | `attack` | 11 valores | `env_attack`: `attackRms` (RMS de ataque 10–40 ms) | decay, sustain y release siguen pendientes |
| CHORUS I/II | `chorus` | 3 valores | contrato de coro | sin métrica de anchura estéreo |
| NOISE | `noise` | 5 valores, todos ≤ 0,06 | — | nunca audible (18.19.12) |
| VOLUME | `volume` | constante `0.8` y el mapper la ignora | — | columna muerta (18.19.7) |
| OCTAVE TRANSPOSE | — | no existe parámetro | — | falta en el motor (informe §3) |

**Matriz de sensibilidad** (par de patches que sólo difieren en el control; la métrica debe moverse
como se dice, o el control está muerto para el banco):

Los umbrales de `vcfFreq` y `envAmount` no son estimaciones: salen de la tabla de corte de
`Tests/fixtures/VCF_CUTOFF_MAP.md`, derivada de `JunoVCF.cpp:78-146` y de la tabla DAC V4.

| Control | Métrica que debe moverse | Signo esperado | Estado |
|---|---|---|---|
| HPF | `centroid` | sube al subir el corte, monótono | cubierto: `hpf` (`J6_SENSITIVITY_MATRIX.md`) |
| SUB (nivel) | banda de 130,8 Hz (C3) y RMS | sube | cubierto: `sub`; la sonda nueva está en `RenderRig.h` |
| PWM (MAN) | `zcr` y `centroid` | sin signo fijo, pero distinto al 0 % y al 100 % | cubierto: `pwm` |
| MODE PWM | huella completa | L, M y E deben diferir entre sí | cubierto en el mapeo (`kContract`) y en audio (`pwm_mode`) |
| PULSE con PWM 0 | `zcr` y `centroid` | `zcr` sube con el pulso; signo del centroide pendiente (ver auditoría) | cubierto: `pulse` |
| LFO RATE | `zcr` y `centroid` en ventana de 1,5 s | la varianza crece con la tasa | a implementar |
| LFO DELAY | RMS de los primeros 100 ms | baja al subir el delay | cubierto en el motor, no en el banco |
| LFO→DCO | dispersión de `zcr` | crece | — |
| VCF FREQ | `centroid` | sube (tabla: 3,5 octavas de corte entre 0,25 y 0,75) | umbral en `VCF_CUTOFF_MAP.md` |
| VCF RES | `peak` | sube | a implementar |
| VCF ENV | `centroid` dentro del ataque | sube con ataque corto (tabla: +7 octavas con `envAmount` 0,5 desde 0,25) | umbral en `VCF_CUTOFF_MAP.md`; el render depende de `impulse` (18.19.5) |
| VCF KYBD | `zcr` | depende de la nota | falta escenario con nota distinta de C4 |
| VCA GATE frente a ENV | RMS de la cola | GATE no deja cola | — |
| ATTACK | `attackRms` (RMS 10–40 ms) | baja al subir el ataque | cubierto: `env_attack`; `impulse` no ordena (18.19.5) |
| DECAY, SUSTAIN, RELEASE | RMS de la cola | sube | a implementar |
| CHORUS I/II | energía y anchura | distinta en los tres modos | falta métrica estéreo |
| NOISE | RMS y `centroid` | suben | hoy el nivel máximo es 0,06 |
| RANGE 16'/8'/4' | f0 en cents | 440 Hz temperado y una octava exacta entre rangos | cubierto: `range`; el fixture no ejerce el mapeo (18.19.7) |

## 18.22 Decisiones abiertas y cerradas que tocan estas listas [PENDIENTE]

1. **Guarda del fade (18.19.4 y 18.20.1).** Implementada y en verde en el árbol; la decisión abierta
   es su alcance: hoy vigila que exista un único `analog.setDelay(` con argumento `0.0f` antes de
   `nextSample()`. Ampliarla a «ningún setter de fade de `LfoAnalog` con argumento distinto de 0»
   exige conocer la API completa de `LfoAnalog` en ABDShared, que no se versiona en este repo.
2. **`4.20` del VCF (`vcfFbScale`) — *cerrada el 2026-11-17*: se elimina el mando y se queda el literal.**
   No está muerto, como dice el informe del 106: `JunoVCF.cpp:196` lo lee, `:209` lo sanea (≤ 0 → 4,20)
   y `:289-290` lo usa como pre-ganancia del saturador con división de vuelta
   (`OTASat(S·kFbScale·mDrive)/kFbScale`). El cociente anula la ganancia: el parámetro sólo mueve el codo
   de `OTASat` —lo que ya gobierna `vcfSaturation` vía `mDrive` (`:205`)— y nunca escala la
   realimentación `k` que prometen su nombre y su descripción (`CALIBRATION_PARAMETERS.md:166`).
   Se va el parámetro, no el número: aplicarlo «de verdad» exigiría inventar el comportamiento del
   BA662 (no hay medida del 4,20 en el repo, a diferencia de la tabla DAC) y con rango 1–10 sobre `k`
   el filtro se autooscila mucho antes de llegar arriba; además, a valores ≠ 4,20 el efecto que hoy da
   ya lo cubre `vcfSaturation`. Quitar el mando es **neutro en audio**: el literal se queda, no se
   regenera ninguna línea base y ningún `calibration.json` del árbol lo fija.
   Pasos (6 ficheros, sin compilar todavía):
   - `CalibrationSettings.cpp:191`: borrar el `regTriple`. Con eso desaparecen la fila de la tabla de
     calibración (la UI se genera con `getAllParams()`, `BridgeActions.cpp:58`) y la clave al siguiente
     guardado (`save()` recorre el registro).
   - `SynthParams.h:104`, `ParameterManager.h:174` y `ProcessorState.cpp:333`: quitar el campo, la copia
     y el id de la lista que los presets no deben pisar.
   - `JunoVCF.cpp:196` y `:207-209`: borrar la lectura y la guarda; `mFbScale` (`JunoVCF.h:278`) pasa a
     constante con el mismo 4,20, así que la cuenta de `:289-290` no cambia.
   - `CALIBRATION_PARAMETERS.md:166`: quitar la fila.
   - `INFORME_AUDITORIA_J106.md:112` y `brainstorm.md:188`: cambiar las dos afirmaciones opuestas
     («MUERTO» / «ya se aplica») por el hallazgo real, en la segunda pasada del informe (18.19.2).
   Test que lo cierra: `ParameterEffectTests` no sirve (barre los 84 IDs del APVTS y éste es de
   calibración). Es un test de migración: cargar un `calibration.json` con `vcfFbScale` y comprobar que
   `load()` lo ignora sin error y que no llega a `SynthParams`. `load()` recorre el registro
   (`CalibrationSettings.cpp:493-499`), así que el caso ya se cumple; el test lo fija y evita que un
   `regTriple` futuro lo reviva. Rastro que queda en ficheros viejos: una clave huérfana hasta el
   siguiente guardado, inocua.
   Si algún día se mide el BA662, el 4,20 vuelve como constante documentada con su medida, no como mando.
3. **Procedencia de las líneas base (18.15.4 y T5).** Falta decidir los campos (build del motor,
   fecha, compilador, hash del fixture, modelo), dónde viven —bloque `provenance` del
   `baseline_manifest.json` o cabecera de cada CSV— y si `Tests/fixtures/KR106_Presets.h`, hoy en el
   índice como `A`, se versiona como procedencia del banco KR o se deja fuera.

El libro de cobertura ya tiene diez filas cubiertas (HPF, sub, PWM MAN, MODE PWM, CHORUS, pulso,
RANGE, ENV ATTACK, polifonía y clics) en `Juno6SensitivityTests`; quedan 13 pendientes y 2 fuera
del panel, y el resto del inventario y las demás ideas siguen sin ejecutar (la 2 está decidida y sus
pasos listados).

---

# Baselines y manifiesto — seguimiento (18-nov-2026)

Origen: revisión del manifiesto, del generador y de la comprobación de procedencia. El manifiesto
ya declara `generation.buildVersion` (`"4"`, la de los commits que introdujeron las baselines) y la
build actual es `"9"`; por eso los seis bancos fallan por procedencia. A47 se resolvió el
18-nov-2026 actualizando su fila obsoleta en ambas líneas base, sin tocar la tolerancia. Ninguna
de estas ideas está empezada.

| Orden | Idea | Por qué en una línea | Esfuerzo |
|---|---|---|---|
| 1 | Tolerancia por columna, en su unidad, calibrada con repeticiones | El 2 % universal es el que deja a A47 en tierra de nadie: 177,778 contra 182,222 es un 2,44 % de una cuenta entera, no de una magnitud continua | medio |
| 2 | Guarda de determinismo del render | Antes de culpar al motor o a la baseline hay que demostrar que la misma build da la misma huella; si no, se compara ruido | bajo |
| 3 | Excepción por fila (`known_drift`) con issue y caducidad | A47 no puede estar rojo para siempre ni regenerarse para que calle: una excepción explícita, acotada y con fecha lo mantiene visible sin normalizar el fallo | bajo-medio |
| 4 | Huella del árbol del motor y del toolchain, no solo `BuildVersion` | `4`→`9` cazó esta deriva, pero una versión manual no ve cambios dentro de la misma versión ni distingue compilador, flags o plataforma | medio |
| 5 | Fail-fast de procedencia | Hoy, tras fallar `buildVersion`, se siguen renderizando y comparando cientos de filas; el fallo de causa se pierde entre los secundarios | bajo |
| 6 | Informe de deriva por fila | Una línea `expected/actual` no permite revisar una regeneración de 128 filas ni ver qué fila se movió más de lo presupuestado | bajo-medio |
| 7 | Política explícita de plataforma y compilador | Las huellas son coma flotante; una sola baseline para Windows/MSVC y Linux/GCC o falla por toolchain o esconde la diferencia | medio-alto |
| 8 | Comparador de dos builds sobre el mismo fixture | Para A47 hace falta saber qué cambio movió la fila, no solo que la fila se movió; dos binarios y un diff por fila lo aíslan sin tocar baselines | medio |

## 1. Tolerancia por columna, en su unidad, calibrada con repeticiones

**Por qué merece la pena.** El banco compara `zcr` como porcentaje, pero `zcr` es un número de
cruces por cero: 177,778 contra 182,222 son 4,444 cruces, y el 2 % se queda a 0,44 puntos de
aceptarlo. RMS, pico y centroide son magnitudes continuas y no tienen por qué compartir umbral. Un
porcentaje único mezcla cuantización, ruido de coma flotante y deriva real, así que o tapa cambios
pequeños o falla por un cambio de una sola cuenta.

**Propuesta.** Medir la dispersión de la misma build repitiendo el render (N=3 o 5) y separar el
ruido de repetición de la cuantización de cada columna. Guardar la tolerancia por columna y su
unidad: `zcr` en `±N` cruces, RMS y pico en valor absoluto o dB, centroide en porcentaje. El
manifiesto puede llevar el presupuesto medido y la fecha de la calibración; el comparador solo
falla si se sale del presupuesto. T6 pide nombres y motivos para las tolerancias; esto añade el
número que las justifica.

## 2. Guarda de determinismo del render

**Por qué merece la pena.** Toda la lógica de la baseline asume que la misma build, el mismo
fixture y el mismo rig producen la misma huella. No hay ningún test que lo compruebe. Si una
segunda pasada cambia `zcr` o el centroide, el fallo contra la baseline no es deriva del motor: es
ruido, estado que se filtra entre casos o una semilla. Sin esta guarda, A47 y cualquier futura
deriva se diagnostican en el sitio equivocado.

**Propuesta.** Renderizar dos veces un subconjunto barato (A47, `init` y un patch cualquiera por
modelo) y comparar la huella exacta o con una épsilon de máquina. Si no coincide, fallar con «no
determinista» antes de comparar contra la baseline. No hace falta repetir las 406 filas.

## 3. Excepción por fila (`known_drift`) con issue y caducidad

**Por qué merece la pena.** A47 es una deriva conocida del 2,44 % en `zcr`. Dejarla roja para
siempre enseña a ignorar el rojo; regenerar la baseline para que pase convierte una regresión en
«nueva verdad» y borra la evidencia. Una excepción explícita mantiene el caso visible, impide que
se cuele cualquier otra fila y obliga a cerrarlo o renovarlo con una fecha.

**Propuesta.** Una lista `known_drift` por entrada del manifiesto: clave de fila, columna, ventana
esperada, motivo, issue y fecha de caducidad. El test acepta solo esa fila y esa columna dentro de
la ventana; falla si el desvío crece, si aparece otra fila o si la excepción caduca. A47 sería la
primera entrada, con su issue y una fecha de revisión. Nada de comodines por banco.

## 4. Huella del árbol del motor y del toolchain, no solo `BuildVersion`

**Por qué merece la pena.** `BuildVersion` es un número que se cambia a mano; A47 se coló porque la
build pasó de `4` a `9`, pero un cambio de motor dentro de la misma versión seguiría siendo
silencioso. Además, la huella es coma flotante: el mismo código con otro compilador, otro `/arch`
o otra plataforma puede mover las últimas cifras sin que cambie ninguna versión.

**Propuesta.** Ampliar la procedencia con el hash del árbol de fuentes del motor (no solo el
commit), el flag de árbol sucio, el compilador y su versión, flags de optimización/SIMD, sistema y
arquitectura, y la versión de JUCE. `BuildVersion` queda como etiqueta humana; la comparación usa
la huella completa. Si cambia el toolchain, se falla o se declara una baseline de esa plataforma,
pero no se compara en silencio. T5 y 18.22.3 ya enumeran campos de procedencia; lo que falta es
convertirlos en una huella comparable y exigible.

## 5. Fail-fast de procedencia

**Por qué merece la pena.** En la tirada actual, el banco del 106 avisa de `buildVersion 4 != 9` y
después sigue renderizando las 128 filas y reportando A47 como si fuera un fallo independiente. El
mensaje de causa queda enterrado y se gastan segundos por banco en una comparación que ya se sabe
inválida. La suite debe decir «esta baseline no es comparable con esta build» una vez y pasar al
siguiente banco.

**Propuesta.** Si falla la procedencia, no ejecutar cobertura ni comparación de huellas de esa
baseline; reportar un único fallo con la build declarada y la actual, y seguir con el resto de la
suite. A47 seguiría visible por su excepción o por su propio banco cuando la build coincida.

## 6. Informe de deriva por fila

**Por qué merece la pena.** Cuando una regeneración mueve 20 de 128 filas, el log actual da una
línea por fallo y ninguna visión de conjunto. Revisar si el cambio es el buscado exige ordenar por
deriva, ver el margen que queda hasta la tolerancia y distinguir filas nuevas de las ya conocidas.

**Propuesta.** Acumular por fila el valor esperado, el actual, el delta, la tolerancia y el margen
restante; imprimir un top-N y emitir un JSON para el resumen de CI. Las filas `known_drift` se
marcan aparte. Es complementario a la salida JUnit (18.19.13): aquella dice qué test falló, esta
dice qué fila y cuánto.

## 7. Política explícita de plataforma y compilador

**Por qué merece la pena.** Si Windows/MSVC y Linux/GCC no dan exactamente la misma huella, una
baseline única obliga a elegir: o se ensancha la tolerancia hasta que cualquier deriva quepa, o se
falla en la plataforma que no la generó. Ninguna de las dos opciones distingue motor de toolchain.

**Propuesta.** Ejecutar un subconjunto pequeño en ambas plataformas y en Release (y al menos una
vez en Debug), medir la diferencia y decidir: baseline por plataforma o baseline compartida con un
presupuesto cruzado documentado. La plataforma y el compilador entran en la huella de procedencia
del punto 4. T13/18.19.19 ya habla de hashes para detectar deriva entre compiladores; aquí la
pregunta es qué se considera aceptable y dónde vive esa decisión.

## 8. Comparador de dos builds sobre el mismo fixture

**Por qué merece la pena.** Para A47 no basta con saber que la baseline vieja y la build nueva
discrepan: hay que saber qué cambio movió `zcr`. Un comparador que ejecute dos binarios sobre el
mismo CSV y reste las huellas por fila aísla el efecto del motor sin regenerar nada ni tocar el
manifiesto; sirve para triaje y para decidir si toca corregir o aceptar.

**Propuesta.** Un script que reciba dos ejecutables y un fixture, produzca la tabla de huellas de
cada uno y muestre las filas ordenadas por delta y por columnas. No necesita baseline ni build
coincidente; su salida es el material con el que se decide una regeneración o una excepción.

# Trazabilidad de fixtures, baselines y volcados locales — 18-nov-2026

Origen: revisión de `baseline_manifest.json`, `BaselineManifestTests`, `FixturePolicyTests`,
`Juno6LocalPatchBenchTests` y del episodio A47 (182,222 esperado frente a 177,778 actual). No
repite T5, 18.22.3 ni los puntos 1–8 de la sección «Baselines y manifiesto»: cada idea añade un
mecanismo que hoy no existe. **Ninguna está empezada**; esta sección no toca código, CSV ni
baselines.

Criterio de orden: primero lo que hace identificable el origen de un valor; después lo que impide
confundir una regeneración con una regresión; al final, lo que hace visible y reproducible lo que
realmente se ejecutó.

| # | Idea | Valor | Coste | Hueco que cubre |
|---|---|---|---|---|
| 1 | Libro de procedencia por lote y por fila | alto | medio | una baseline puede mezclar ejecuciones y hoy no se ve |
| 2 | Identidad estable de fila y de preset, no el índice | alto | medio | reordenar el fixture cambia qué patch compara la fila |
| 3 | Procedencia de los fixtures compilados | alto | bajo-medio | `kind: compiled` no tiene hash ni lista de patches |
| 4 | Baseline canónica con hash semántico | alto | bajo-medio | el manifiesto valida filas/escenarios, no los valores |
| 5 | Contrato de movimiento esperado por cambio | alto | medio | no hay forma de distinguir regeneración intencionada y regresión |
| 6 | Sobre de procedencia del volcado local | alto | bajo-medio | `juno6.patches` solo se identifica dentro de su baseline local |
| 7 | Matriz de trazabilidad fixture → baseline → test | medio-alto | bajo-medio | los consumidores de un patch están dispersos y no hay mapa |
| 8 | Guarda de artefactos no declarados y staging de regeneraciones | medio-alto | bajo | un CSV o un volcado nuevo puede entrar sin ficha |
| 9 | Cápsula de evidencia de cada ejecución | medio-alto | medio | los logs no dicen de forma verificable qué binario/entrada/baseline corrió |
| 10 | Resolvedor único de entradas y detección de sombreado | medio | bajo | dos rutas pueden resolver el mismo input sin que se sepa cuál ganó |

## 1. Libro de procedencia por lote y por fila

**Por qué merece la pena.** El manifiesto declara una `generation.buildVersion` por fichero. Eso
basta para una baseline generada de una vez, pero no para una baseline editada o regenerada por
partes. A47 lo ilustra: los logs dan 182,222 el 15-nov y 177,778 el 17-nov, la baseline se commiteó
el 17-nov con el valor viejo y el manifiesto solo puede decir «build 4». La pregunta que hoy no se
puede responder sin arqueología es: *¿de qué ejecución salió esta fila concreta?* Una baseline
mezclada es peor que una desfasada, porque parte de sus filas parecen válidas y otras no.

**Propuesta.** Un registro append-only, por ejemplo `Tests/baseline/provenance.jsonl`, con una
entrada por lote de generación: `batch_id`, baseline, `row_ids` generados, SHA-256 del fixture y del
volcado local, huella del motor y del toolchain, hash de la configuración del rig, versión del
generador, fecha, motivo e issue. Cada fila del manifiesto (o un sidecar `row_provenance`) referencia
su `batch_id`. El test exige que toda fila tenga exactamente un lote, que el lote exista y que una
baseline no mezcle lotes salvo que se declare explícitamente como `mixed` con una razón. Regenerar
crea un lote nuevo; nunca se reescribe el anterior. El `--check` falla si una fila apunta a un lote
que ya no coincide con el CSV.

**No solapa con T5/18.22.3**, que piden *qué campos* de procedencia guardar. Aquí la procedencia es
por fila y el histórico es inmutable; el manifiesto deja de ser una foto sin memoria.

## 2. Identidad estable de fila y de preset, no el índice

**Por qué merece la pena.** En `j106_patches_baseline.csv` el manifiesto declara escenarios `"0"` a
`"127"` y la clave de la baseline es el índice. Si se reordena `junoFactoryPatches`, la fila 30 sigue
existiendo, pero ya no es A47: el test compara otro patch y el diagnóstico habla de «fila 30» sin
saber que cambió de identidad. Lo mismo pasó con el banco del 6 al crecer de 10 a 14 filas: los
índices no son una identidad, son una posición. Los nombres tampoco bastan: pueden repetirse o
renombrarse.

**Propuesta.** Un `row_id` inmutable por caso (`j106.a47-funky-i`, `j6.hpf-00`, etc.) y, para los
presets compilados, un `patch_id` estable independiente del nombre visible. El manifiesto guarda el
mapa `escenario -> row_id`; la baseline puede llevar una columna `row_id` o un sidecar de mapa. Los
tests hacen *join* por `row_id`, no por índice ni por nombre, y fallan si falta, se repite o cambia
de nombre sin una entrada de renombrado. La serialización ordena por `row_id`, así que insertar una
fila no renumera las demás.

**No solapa con el contrato literal del punto 5**: aquel fija los valores acordados de las filas del
6; este fija que una fila siga siendo la misma fila aunque cambie de posición.

## 3. Procedencia de los fixtures compilados

**Por qué merece la pena.** `j106_patches_baseline.csv` declara `fixture.kind: "compiled"`, con
`path`, `sha256` y `rows` sin contenido de entrada: solo cuenta 128 filas. El corpus real está en
`junoFactoryPatches`, compilado desde el código; un cambio en `FactoryPresets.h` puede alterar los
128 patches sin que el manifiesto vea nada hasta que la comparación de audio falle. A47 es
precisamente un preset compilado: su baseline puede quedar asociada a una tabla que ya no es la que
la generó y el manifiesto seguiría diciendo «128 filas, build 4».

**Propuesta.** Extender `fixture` para el caso `compiled` con la ruta de la fuente, el SHA-256 de esa
fuente (o del objeto/tabla generada), un hash de la tabla real calculado por el test (nombres, IDs y
campos de los 128 patches) y la lista de `patch_id`. El manifiesto guarda un `compiled_fixture_id`;
el test recalcula el hash desde `junoFactoryPatches` y falla antes de renderizar si no coincide. El
script de regeneración del manifiesto deriva esos campos, igual que hoy deriva el SHA del CSV.

**No solapa con T5**: T5 habla de fixtures CSV con origen y fecha. Este caso no tiene fichero de
entrada; su identidad está en el binario y hoy no se registra.

## 4. Baseline canónica con hash semántico

**Por qué merece la pena.** `BaselineManifestTests` comprueba que el CSV tiene las filas y escenarios
declarados y que el fixture no cambió, pero no comprueba los **valores** de la baseline. Una edición
manual de un `zcr` puede pasar el manifiesto sin dejar rastro; el README ya avisa de que el hash del
fichero en disco no identifica la versión porque Windows usa CRLF y el blob LF. A47 demuestra que el
valor es la parte que importa: la baseline puede ser sintácticamente perfecta y numéricamente vieja.

**Propuesta.** Un escritor/lector canónico para las baselines: columnas en orden fijo, filas
ordenadas por `row_id`, precisión decimal fija, LF, sin timestamps ni metadatos volátiles, comentarios
solo en cabecera. El manifiesto guarda un `baseline_sha256` calculado sobre esa forma canónica (o
sobre una representación semántica de `row_id + valores`). El test serializa de nuevo lo leído y
compara; `--check` falla si el fichero no es canónico o si el hash no coincide. Cualquier cambio de
valor exige el lote del punto 1 y el contrato del punto 5, no solo un `git add`.

**No solapa con el hash del fixture**: el manifiesto ya fija la entrada; esto fija la salida y hace
que una baseline editada a mano sea detectable sin depender de la tolerancia.

## 5. Contrato de movimiento esperado por cambio

**Por qué merece la pena.** La política actual («regenerar solo cuando el cambio de sonido es el
buscado») vive en prosa. En la práctica, una regeneración de 128 filas se revisa a ojo: no hay una
lista previa de qué filas deberían moverse ni de cuáles no. A47 es el caso límite: una fila se movió
un 2,44 % y no había ningún contrato que dijera si ese movimiento era parte del cambio o una
regresión. Sin eso, regenerar es la forma más rápida de convertir un fallo en «nueva verdad».

**Propuesta.** Un `change_id` con issue/commit/motivo y un conjunto de `expected_movements`: `row_id`,
columna, dirección y umbral permitido; puede incluir filas que **no** deben moverse. Antes de aceptar
una regeneración, el comparador calcula el conjunto real de filas movidas y falla si aparece una fila
no declarada o si una declarada no se movió. El contrato y el lote de generación se referencian entre
sí; una baseline no se promociona sin contrato cumplido. Las excepciones (`known_drift`) siguen
siendo otra cosa: aquí hablamos de cambios intencionados, no de deuda conocida.

**No solapa con `known_drift`**: aquella tolera una deriva que no se quiere arreglar todavía; esta
declara qué debe moverse antes de regenerar y verifica que el movimiento observado coincide.

## 6. Sobre de procedencia del volcado local

**Por qué merece la pena.** `juno6.patches` es opcional y no se puede redistribuir. Hoy su identidad
viaja en la primera línea de la baseline local (`# juno6.patches,bytes=28000,sha256=...`); si esa
baseline se pierde o se copia sin el volcado, no queda ningún registro en el repo de qué binario se
midió. Además, un SHA-256 del fichero completo solo dice «es otro»: con 100 patches no dice **cuál**
cambió, y no registra el esquema (tamaño de registro, offsets, swap sustain/release) ni la versión de
UltraMaster que lo produjo.

**Propuesta.** Una sección `local_inputs` en el manifiesto (o un `Tests/baseline/local_inputs.json`
versionado) con: `id`, `bytes`, `sha256`, `record_size`, `record_count`, `schema_id` con offsets y
dominios, `source` (aplicación/versión, fecha y operador si se conocen), `license: local-only` y un
`merkle_root` por registro (hash del vector de parámetros, no del audio crudo). La baseline local
referencia ese `local_input_id`; el test compara el volcado del `JUNO6_PATCHES_PATH` contra el sobre y,
si cambia, informa de los índices de patch afectados comparando las hojas del Merkle. Sin fichero, el
banco sigue siendo un skip explícito y no cuenta como cobertura. El `.patches` nunca se versiona ni
se empaqueta.

**No solapa con el hash de la baseline local**: la línea `# juno6.patches,...` se queda como
autocontenido; el sobre es el registro durable, por registro y con esquema, que hoy no existe.

## 7. Matriz de trazabilidad fixture → baseline → test

**Por qué merece la pena.** A47 aparece en dos baselines (`j106_patches_baseline.csv` y
`j106_kr_patches_baseline.csv`) y lo consumen bancos distintos. `declaredArtifacts()` es una tabla de
rutas, no un mapa de consumidores; no hay una vista única que diga qué fixture alimenta qué baseline,
qué test la compara y qué entrada del manifiesto la declara. Eso hace invisible un fixture huérfano,
una baseline sin banco o dos tests midiendo la misma fila con nombres distintos.

**Propuesta.** Generar `Tests/baseline/traceability.json` y su vista Markdown con nodos y aristas:
fila de fixture (`row_id`), fila de baseline, banco/test, entrada del manifiesto y, si aplica, sobre
local. `--check` falla si hay un nodo huérfano, un `row_id` duplicado, una baseline sin consumidor o
un fixture sin baseline. El mapa usa las identidades estables del punto 2; sin ellas sería otra lista
de índices.

**No solapa con la cobertura del runner**: la cobertura dice cuántas filas se midieron; esto dice
qué artefacto alimenta a cuál y quién lo consume.

## 8. Guarda de artefactos no declarados y staging de regeneraciones

**Por qué merece la pena.** `requireFixture()` rechaza un artefacto no declarado cuando alguien lo
pide, pero nadie recorre `Tests/fixtures` ni `Tests/baseline` para detectar ficheros nuevos que aún
no consume nadie. Un CSV de una ejecución o un `juno6.patches` copiado dentro del repo puede quedarse
ahí; el aviso actual de «no lo commitees» solo aparece si el banco local se ejecuta y detecta que la
ruta está dentro del árbol. Además, regenerar escribe directamente sobre la baseline: el valor viejo
desaparece antes de que nadie haya revisado el diff.

**Propuesta.** Una guarda en CI/pre-commit que recorra los directorios de artefactos y los patrones
`*.patches`, `*_baseline.csv` y `Tests/capture/raw/*`: todo fichero nuevo debe tener una entrada en
la tabla o en el manifiesto, con política (`repo`/`local`), licencia y origen; los volcados locales se
rechazan por patrón. Las regeneraciones escriben en `Tests/baseline/_candidates/<batch_id>/` y solo
se promocionan con un comando explícito tras revisar el diff y actualizar el manifiesto; el staging
nunca cuenta como baseline válida.

**No solapa con la política de ausentes**: aquella evita que falte un fichero declarado; esta evita
que sobre uno no declarado y que una regeneración pise la referencia antes de revisarse.

## 9. Cápsula de evidencia de cada ejecución

**Por qué merece la pena.** Para reconstruir A47 hubo que cruzar logs de 13, 14, 15 y 17-nov, mirar
fechas de ficheros y distinguir `build_j106` de `build_j6`. Los logs no son una prueba verificable:
no llevan el hash del binario, del manifiesto ni del volcado, y una línea `J106PATCH` no dice qué
baseline se estaba usando. En una deriva, esa falta de contexto obliga a repetir el trabajo.

**Propuesta.** Por ejecución, un `evidence/run-<id>.json` con hash del binario de test, huella del
motor/toolchain, hash del manifiesto y de cada baseline, hash de fixtures y del sobre local, la
configuración del rig, el resultado por banco y, por cada fallo, `row_id`, esperado, actual,
tolerancia y margen. Incluye el comando exacto y, opcionalmente, la ruta a un WAV del caso fallido;
nunca copia el volcado local. CI lo adjunta al run; un `--replay` puede repetir el comando con las
mismas entradas. Es complementario a JUnit (dice qué test falló) y al informe de deriva (dice qué
fila), pero añade **con qué** se ejecutó.

**No solapa con el informe de deriva ni con JUnit**: ambos describen el resultado; la cápsula
identifica los artefactos y permite reproducirlo.

## 10. Resolvedor único de entradas y detección de sombreado

**Por qué merece la pena.** Cada banco resuelve sus ficheros de una forma: `findRepoFile`, la raíz
anclada, una variable de entorno para el volcado local. En este mismo episodio convivieron varios
`kV4Hz.bin` en directorios de build y el banco local puede apuntar a cualquier ruta externa. Si dos
candidatos existen, hoy no hay un punto único que diga cuál se usó, con qué prioridad y con qué hash;
la trazabilidad empieza por saber qué fichero se leyó de verdad.

**Propuesta.** Un `InputResolver` para fixtures, baselines y volcados locales con prioridad
explícita, que devuelva `id`, ruta absoluta, origen (repo, env, docs, temporal), SHA-256, tamaño y
política declarada. Falla si hay dos candidatos no equivalentes, si un volcado licenciado resuelve
dentro del repo o si una baseline local no está junto a su volcado. Imprime una sola tabla al inicio
y la incluye en la cápsula del punto 9. Las pruebas dejan de construir rutas por su cuenta.

**No solapa con `findRepoFile`**: centraliza la resolución que hoy está repartida y añade el reporte
de sombreado, que es justo lo que faltó para no confundir bins y builds en el A/B de A47.

## Relación con lo ya escrito

T5 y 18.22.3 enumeran campos de procedencia; los puntos 1, 3, 4 y 6 los convierten en algo
verificable por fila, por tabla compilada y por volcado. El punto 12/18.19.11 pide una regeneración
asistida; el punto 5 añade el contrato que decide si el diff es aceptable. 18.19.8 pide ejecutar el
banco local (ya está en ctest); el punto 6 cubre su identidad y el 10 la ruta que realmente se leyó.
18.19.13/14 cubren salida y contratos; los puntos 7 y 9 cubren el mapa y la evidencia y ya están
cerrados. Las demás ideas de esta sección siguen sin empezar.

# Siguiente tanda del banco del 6 y sus guardas — 18-nov-2026

Origen: estado real después de cerrar las invariantes de HPF, SUB, CHORUS y PULSO en
`Juno6SensitivityTests`. La columna `impulse` que se probó en `J6PATCH`/`J6FROMJ60PATCH` se
revirtió después (§2). La matriz tiene hoy **10 cubiertas, 13 pendientes y 2 fuera del panel** y la
suite completa sigue roja por cuatro fallos de LFO delay, cuatro `buildVersion 4 != 9`
y un desacuerdo de política de artefactos. Las dos filas de A47 se resolvieron el
18-nov-2026 actualizando su línea base obsoleta, sin tocar la tolerancia general.

Esta sección no repite los puntos 1–13 ni las listas T1–T20: ordena lo que queda por
**valor para detectar un fallo que hoy pasaría**, no por número de comprobaciones.
Las propuestas marcadas `[nueva]` no aparecen en las listas anteriores de este
documento ni en `roadmap.md` §18.21/§18.22; si alguna se solapa en el síntoma, el
mecanismo que se propone aquí no está escrito. **Ninguna está empezada.** Este
documento no toca código, CSV ni líneas base.

## Resumen y orden

| # | Mejora | Tipo | Valor | Coste |
|---|---|---|---|---|
| 1 | Dejar verde la procedencia de las líneas base y A47 | deuda P0 | muy alto | bajo-medio |
| 2 | Completar los controles del panel sin invariante | cobertura | muy alto | medio-alto |
| 3 | Barrido denso y suelo de efecto por métrica | `[nueva]` | alto | medio |
| 4 | Controles negativos y no-op en cada fila | `[nueva]` | alto | bajo-medio |
| 5 | Medir el chorus en estéreo, no solo en mono | `[nueva]` | alto | medio |
| 6 | Matriz a 44,1/48/96 kHz y bloques distintos | `[nueva]` | alto | medio |
| 7 | Equivalencia CSV → parámetros y mutantes del mapper | `[nueva]` | alto | bajo-medio |
| 8 | Cierre estructural libro ↔ mutantes ↔ documento | `[nueva]` | medio-alto | bajo |
| 9 | Interacciones 2×2 de controles que se enmascaran | `[nueva]` | medio-alto | medio-alto |
| 10 | Métrica de modulación por tercios, no solo promedio | `[nueva]` | medio | bajo-medio |

## 1. Dejar verde la procedencia de las líneas base y A47 — deuda P0

> **Actualización 18-nov-2026:** A47 se resolvió actualizando la fila obsoleta en ambas
> líneas base del 106; quedan la procedencia, la RC del fade del LFO y la política de
> artefactos. La propuesta de `known_drift` ya no es necesaria para A47.

**Por qué merece la pena.** La suite completa sigue fallando por la RC del fade del LFO,
porque las líneas base se declaran generadas con la build 4 y la build actual es la 9, y
porque cuatro CSV están declarados `local` pero trackeados. Un banco que no distingue «la
baseline no es comparable» de «el motor cambió» no puede usar sus rojos para tomar
decisiones. Añadir invariantes encima de ese ruido hace que un fallo nuevo se lea como
otro fallo viejo.

**Propuesta.** Cerrar la decisión, no maquillarla: `known_drift` por fila y columna
para A47, con issue y caducidad; fail-fast de procedencia para que un `buildVersion`
distinto produzca un solo fallo y no 128 comparaciones secundarias; y una política
única para los CSV locales/trackeados (declararlos `repo` o sacarlos del índice).
Regenerar solo si el movimiento se revisa y se justifica; nunca para que el rojo
desaparezca. Es deuda ya escrita en la sección «Baselines y manifiesto», pero sigue
siendo la primera mejora porque condiciona el valor de todas las demás.

## 2. Completar los controles del panel sin invariante

**Por qué merece la pena.** La matriz cubre HPF, SUB, PWM, MODE PWM, CHORUS, PULSO,
RANGE y ENV ATTACK (además de polifonía y clics), pero deja fuera controles que el
usuario del 6 toca y que pueden estar muertos sin que ninguna fila lo note: VCF RES,
VCF ENV ±, VCA ENV/GATE, LFO RATE, LFO DELAY, LFO→DCO y NOISE. Son justamente los
que separan al 6 de un banco de huellas: una resonancia que no resuena, un `GATE` que
deja cola o un ataque que no cambia el impulso pueden pasar la comparación de CSV si
el cambio es estable.

**Propuesta.** Terminar el libro por familias, no por orden alfabético:

- **VCF:** RES con `peak`; ENV ± con el signo del centroide en el ataque; KYBD con
  una segunda nota (el rig actual solo usa C4).
- **VCA y envolventes:** GATE frente a ENV por RMS de la cola; en ENV, el ataque
  ya está cubierto con `attackRms`, y quedan decay/sustain/release por RMS de la cola,
  con una ventana suficiente para los pads lentos.
- **LFO:** RATE por varianza o profundidad de modulación; DELAY por RMS de los
  primeros 100 ms; LFO→DCO por dispersión de `zcr`.
- **NOISE:** necesita un nivel audible, porque el máximo actual del fixture (0,06) no
  prueba el generador; RANGE ya está cubierto por `range` (f0 en cents), aunque el
  fixture sigue sin ejercer `octaveTranspose`.

**Coste real.** Es la propuesta más cara en filas, pero se puede entregar en tres
lotes revisables (VCF+VCA, ENV+LFO, RANGE+NOISE) y cada lote actualiza el libro y el
documento de la matriz. Sin esto, el libro seguirá en 10 cubiertas, 13 pendientes y 2
fuera del panel, aunque las filas actuales sean perfectas.

## 3. Barrido denso y suelo de efecto por métrica — `[nueva]`

**Por qué merece la pena.** Las filas actuales comparan dos, tres o cuatro puntos y
exigen una desigualdad estricta. Eso deja pasar dos fallos: una meseta que solo se
mueve en el último punto y un cambio numéricamente positivo pero inaudible. El caso
más claro es CHORUS: la diferencia de RMS entre I y II es de 0,2 %, apenas por encima
del 0,1 % de `kDistinct`; una prueba que solo diga «II > I» no distingue una modulación
real de una variación de coma flotante.

**Propuesta.** Para cada control continuo, un barrido de 9 o 17 puntos (no solo los
extremos), y por cada métrica un `minEffect` calibrado con repeticiones del mismo
render. La fila falla si el movimiento entre puntos consecutivos no supera el suelo,
si el signo se invierte o si el efecto total queda por debajo del mínimo. Para `zcr`,
el suelo se expresa en cruces enteros; para RMS y centroide, en porcentaje o dB. El
log `SENS_ROW` debe incluir el efecto medido y el margen, no solo `ok`.

**Por qué no basta con `kDistinct`.** `kDistinct` evita confundir identidad con ruido
de coma flotante, pero no es un presupuesto de audibilidad ni de calidad de la ley.
Un `minEffect` obliga a decidir el margen una vez, con datos, y a revisarlo cuando
cambie el motor. Es barato y protege todas las filas futuras.

## 4. Controles negativos y no-op en cada fila — `[nueva]`

**Por qué merece la pena.** Una fila puede pasar porque el setup cambió algo distinto
del control que dice medir. Si `neutral()` deja de poner el coro a 0, o si el LFO
tiene profundidad distinta de 0, el centroide se mueve y la desigualdad se cumple por
la razón equivocada. La matriz actual no tiene una prueba de **especificidad**: solo
comprueba que la métrica se mueve, no que se mueva por el control objetivo.

**Propuesta.** Añadir a cada fila dos controles:

1. **Duplicado exacto:** dos renders con los mismos parámetros deben dar la misma
   huella (o una diferencia dentro del ruido de ejecución). Si no, el problema es de
   estado compartido o de no determinismo, no del control.
2. **No-op:** una mutación que no debería afectar a la métrica (por ejemplo, cambiar
   `lfoRate` con profundidad 0, `subOscLevel` ya en 0, o `chorusMode` ya en off) debe
   dejar la métrica dentro del mismo suelo. Si la mueve, el parámetro está cableado
   donde no debe o el render filtra estado entre casos.

La tabla de filas gana un `nullMutator` y un `expectNoMovement`; el fallo dice qué
parámetro «inocente» movió la métrica. Es la contraparte barata del punto 3.

## 5. Medir el chorus en estéreo, no solo en mono — `[nueva]`

**Por qué merece la pena.** `RenderRig::render` procesa dos canales pero devuelve
`0,5 * (L + R)`: toda la matriz es mono. El chorus BBD del 6 procesa L y R por
separado, y la anchura/phase es parte de su firma. Con la medida actual, un chorus
que colapse ambos canales o que invierta la fase puede seguir dando tres huellas
mono distintas y pasar. El propio documento de la matriz admite que falta la métrica
de anchura estéreo.

**Propuesta.** Exponer `renderStereo` en el rig y una huella estéreo mínima: RMS de
L y R, correlación L/R, anchura `rms(L−R) / rms(L+R)` y energía de lado. Aplicarla a
CHORUS 0/I/II: off debe tener anchura ~0, I y II deben superar el umbral y ser
distintas entre sí; además, comprobar que no hay inversión de fase ni un canal en
silencio. Es una guarda de un efecto icónico del 6, no un detalle de presentación.

## 6. Matriz a 44,1/48/96 kHz y bloques distintos — `[nueva]`

**Por qué merece la pena.** El rig fija `kSampleRate = 48000` y `kBlock = 512`; todas
las sondas (`goertzelMagnitude`, `lowBandRms`, centroide) usan esa constante. Los
coeficientes del VCF, del chorus BBD y del LFO dependen de la frecuencia de muestreo
y del bloque. Una ley que es monótona a 48 kHz puede quedarse plana, invertirse o
volverse inestable a 44,1 o 96 kHz, y ninguna fila lo vería.

**Propuesta.** Parametrizar `RenderRig` y las sondas por frecuencia de muestreo y
bloque; ejecutar una matriz reducida (HPF, SUB, CHORUS y VCF FREQ/RES) a 44,1, 48 y
96 kHz, y al menos con bloques 64 y 512. La invariante no exige el mismo número de
centroide: exige el mismo signo, ausencia de NaN/Inf, pico dentro del techo y que la
diferencia entre variantes no se colapse. Si una combinación falla, el mensaje debe
decir tasa y bloque. El coste es medio, pero cubre una clase de fallo que el rig
actual no puede ver.

## 7. Equivalencia CSV → parámetros y mutantes del mapper — `[nueva]`

**Por qué merece la pena.** El banco del 6 existe para proteger el mapeo de 28
columnas, pero `applyJ6Patch` ignora `octaveTranspose`, `volume` y `lfoMode`, y fija
`dcoRange = 1` a mano. El contrato literal comprueba HPF, sub, chorus, PWM y ondas,
no esas columnas. Una columna puede dejar de leerse y el banco seguir verde; de hecho,
ya hay tres columnas que solo son documentación. Ese es el mismo patrón que el punto 8
del backlog, pero con una guarda que lo hace visible hoy.

**Propuesta.** Construir un `SynthParams` directamente desde el contrato (sin pasar
por el CSV) y comparar su huella con la del mismo caso aplicado por `applyJ6Patch`;
deben coincidir. Además, mutar el mapper en modo test —ignorar una columna, leer la
columna vecina, devolver el default— y exigir que la comparación o el contrato fallen.
Cuando se implemente RANGE, el mismo patrón comprueba que `octaveTranspose` llega a
`dcoRange` en 16'/8'/4'. Es la forma más barata de convertir las columnas muertas en
cobertura real.

## 8. Cierre estructural libro ↔ mutantes ↔ documento — `[nueva]`

**Por qué merece la pena.** `checkLedger` comprueba que una fila declarada cubierta
se ejecuta y que no se ejecuta una fila fuera del libro, pero no relaciona el libro
con los mutantes ni con el documento. Se puede añadir una fila cubierta sin ningún
mutante, un mutante con un `block` que ya no existe o un `killedBy` que apunta a otra
fila, y la suite sigue verde. El libro es la fuente de verdad de la cobertura; los
mutantes y la documentación deberían serlo también de su calidad.

**Propuesta.** Un test de estructura, sin renderizar: ids de mutante únicos; cada
`block` y `killedBy` existe en `kLedger` y está cubierto; cada fila cubierta tiene al
menos un mutante que la ataca; cada fila pendiente tiene dueño, issue o motivo
explícito; y el resumen `SENS_COVERAGE` se genera desde la misma tabla que alimenta
el documento. Si una fila se renombra, el test falla antes de que el libro y el
documento se separen. Coste bajo, valor alto como guarda de las guardas.

## 9. Interacciones 2×2 de controles que se enmascaran — `[nueva]`

**Por qué merece la pena.** La matriz es de un control a la vez. En un patch real,
HPF y SUB compiten por la energía grave, la resonancia y la envolvente del VCF
interactúan, PWM y VCF deciden juntos el centroide, y el chorus cambia el espectro
que el HPF deja pasar. Un control puede funcionar aislado y quedar enmascarado —o
volverse inestable— en combinación. El barrido aleatorio del punto 11 cubre casos
extremos, pero no asegura que se hayan probado las parejas que el panel usa.

**Propuesta.** Una rejilla pequeña y fija de parejas, con cuatro esquinas por pareja:
HPF×SUB, VCF RES×VCF ENV, PWM×VCF FREQ y CHORUS×HPF. No guarda huellas: exige
finitud, pico dentro del techo, ausencia de silencio y que la dirección esperada del
control se mantenga en los dos niveles del otro. Es complementaria al barrido
aleatorio: aquel busca combos raros, esta fija las interacciones que el músico usa.

## 10. Métrica de modulación por tercios, no solo promedio — `[nueva]`

**Por qué merece la pena.** `measure` ya calcula RMS y centroide por tercios, pero la
matriz no los usa: promedia toda la ventana. Un chorus o un LFO pueden mover mucho la
señal dentro de la ventana y dejar el promedio casi igual; de hecho, la diferencia de
RMS entre CHORUS I y II es solo 0,2 %. La modulación —no el promedio— es lo que el
oído identifica como chorus o como vibrato.

**Propuesta.** Calcular `modulationDepth` como `max(third) − min(third)` para RMS y
centroide, y usarla en CHORUS, LFO RATE y PWM en modo LFO. Exigir que off < I/II y
que I y II no colapsen; para LFO RATE, que la profundidad crezca con la tasa en la
ventana de 1,5 s. Es una métrica barata que ya está a medio construir en
`Fingerprint` y que hace más fuerte la fila de chorus sin tocar el motor.

## Si solo hubiera tres

1. **#1**: sin una suite que distinga procedencia de regresión, las demás guardas no
   se pueden leer.
2. **#2**: la mayor parte del panel sigue sin invariante; es la deuda de cobertura
   que más fallos potenciales deja pasar.
3. **#3**: el barrido denso con suelo de efecto es la mejora nueva de mejor relación
   valor/coste y protege tanto las filas actuales como las que se añadan después.

Después: #4 y #8 (guardas baratas de especificidad y estructura), #5 (firma estéreo
del chorus), #7 (columnas muertas y RANGE), #6 (tasas de muestreo), #9 (interacciones)
y #10 (modulación por tercios).

# Tercera tanda: lo que sigue en el banco del 6 — 18-nov-2026

Esta tanda no repite las diez propuestas de la sección anterior. Aquellas atacaban la
procedencia, la cobertura del panel, la fuerza de las invariantes, el estéreo, la tasa de muestreo, el mapeo y la estructura del libro. Esta tanda mira lo que todavía no aparece en ninguna lista: **el comportamiento del instrumento como seis voces que reciben notas, no como un único render de C4**.

Estado de partida: la matriz cubre 10 entradas (8 de los 21 controles de panel, más polifonía y clics), con 13 pendientes y 2 fuera del panel; el banco sintético tiene 14 patches y `impulse` no está en J6/J6-from-J60 (revertido, §2). La suite completa sigue con la deuda de procedencia y A47 descrita en la sección anterior. Ninguna de estas ocho propuestas está empezada; este documento no toca código, fixtures ni líneas base.

### Qué revisó este punto y por qué

La revisión comparó las ocho propuestas de esta tanda con el resto del mismo documento (`brainstorm.md`) y con el backlog cruzado (`roadmap.md` §18.19) y el plan de panel (`roadmap.md` §18.21). El criterio fue: si dos ideas comparten el mismo síntoma pero proponen mecanismos distintos, se dejan separadas y se marca la relación; si una es un subconjunto genuino de otra ya planteada, se fusiona o se elimina; si una ya tiene su sitio con mejor detalle en otro fichero, se mantiene una referencia y no se duplica.

### Fusión/aclaración/eliminación entre tandas

- **#1 y #5 se consolidan, no se eliminan.** La polifonía (#1) y la identidad/crosstalk de voces (#5) son complementarias: una dice “seis voces se oyen”, la otra “las voces correctas suenan en el canal correcto”. Ninguna está en las listas anteriores. Se dejan las dos, pero ahora aparecen consecutivas —#1 y justo después #5, antes de #2— como un bloque de un solo tema (voz/índice/asignación), y la tabla de resumen respeta ese mismo orden: se aconseja ejecutarlas juntas, porque un bug de índice puede hacerse visible solo cuando ya se ejercita el robo. El análisis de crosstalk también cubre el `neighborCrosstalk` y el drift de calibración, que no tenían test dedicado ni en `SustainModeTests` ni en la matriz.

- **#2 queda donde estaba, pero ahora solo como afinación correcta, no como la cobertura de RANGE.** El punto 2 de la “siguiente tanda” (“Completar los controles del panel sin invariante”) ya pedía KYBD con una segunda nota y avisaba de que RANGE exige primero mapear `octaveTranspose` → `dcoRange`. La tercera tanda no lo repite: se reduce a una frase que le dice a qué se apoya — RANGE inicialmente sigue sin parámetro en el fixture, y al llegar `#1 del backlog cruzado` y el mapeo de `octaveTranspose` → `dcoRange` — y se mantiene #2 solo para la parte de afinación por nota que el mapeo no cubre: que la frecuencia que sale al pulsar una nota concreta es la correcta, no solo que el mando existe. La métrica de cents con Goertzel en C2/C4/C6 no viene de la tanda anterior: se concreta aquí como corolario natural del bloque de voces (sin notas distintas, la polifonía y el crosstalk son incompletos).

- **#3 (clicks/zipper) se mantiene como nueva.** Ninguna lista anterior proponía una guarda de discontinuidad de muestra a muestra normalizada por RMS local en las transiciones. El invariante de ganancia (#4) y la métrica de modulación por tercios (punto 10 de la “siguiente tanda”) hablan de señal estacionaria o de promedio; #3 habla de lo que esos promedios no ven. Se mantiene, con la nota de que el umbral se calibra sobre la rampa de gate de 32 muestras que ya existe en `JunoVoice`, no sobre un número nuevo.

- **#4 (invariantes de ganancia/headroom) se mantiene nueva y se contrasta con el test “el parámetro hace algo”.** El backlog T7 ya comprueba que un parámetro mueve la salida al 0 % y al 100 %; #4 va más allá: exige que el movimiento sea **solo** en amplitud (RMS/pico escalan en la proporción esperada, centroide/zcr no se mueven fuera de tolerancia pequeña, el pico no pasa el techo). El síntoma se solapa con T7, pero el mecanismo es distinto y más restrictivo. Se mantiene.

- **#6 (ciclo de vida / reset) se reduce a lo que no cubre la matriz cuando amplíe el banco a varias notas.** El punto 4 de la “siguiente tanda” (“Controles negativos y no-op en cada fila”) ya proponía el duplicado exacto: dos renders con los mismos parámetros deben dar la misma huella, y el determinismo ya vive además en «Baselines y manifiesto» §2 («Guarda de determinismo del render»); y la idea de reinicio del LFO/chorus/vcf se menciona en el backlog de auditoría del 106 como parte del estado residual. #6 se mantiene, pero ahora se formula explícitamente como la contraparte de la polifonía: si el test de voz (#1) reutiliza un mismo motor para varias notas, entonces tiene sentido preguntar si la segunda nota da lo mismo que la primera tras un note-off. Si el banco nunca reutiliza el motor (como ahora), #6 es futuro trabajo condicionado a #1. No se elimina, pero sí se dice dónde queda pendiente del bloque de voces.

- **#7 (aliasing en notas altas) se mantiene nueva, pero se relaciona con el punto 6 de la “siguiente tanda”.** Ese punto ya proponía variar tasa de muestreo y bloques, pero su objetivo era la **estabilidad de la ley** (monotonía, ausencia de NaN/Inf, pico dentro del techo), no la energía espuria. #7 va a la vez: mide C6/C7, compara 44,1/48/96 kHz y exige que la energía en bins que no son armónicos no crezca más de un presupuesto. Es un agregado distinto al barrido de tasas, y se deja solo porque el plan de tasas no lo incluía.

- **#8 (ruido audible, determinista, con espectro) se mantiene, pero no como idea nueva.** El banco del 6 nunca pasa de `noise = 0,06`, y el backlog #13 ya lo había notado como detalle menor. Que el ruido sea audible ya lo pedían el 18.19.12 («NOISE: nunca audible»), la fila NOISE de §18.21 («hoy el nivel máximo es 0,06») y el punto 2 de la “siguiente tanda” («NOISE necesita un nivel audible»); lo único nuevo de esta tanda es el criterio de aceptación: que el generador tenga espectro (el noise no es DC ni tono), que la media sea ~0 y que sea determinista. Se mantiene solo por eso.

### Lo que la revisión descarta como redundante para esta tanda

- **No se repite lo ya entendido sobre procedencia y regeneración asistida.** Ya está en el bloque “baselines y manifiesto”, en “trazabilidad” y en el backlog 18.19.11/18.19.14/etc. Esta tanda se queda en el banco del 6 y sus guardas; procedencia es tema de artefactos, no de polifonía.

- **No se repite el cierre estructural del libro.** El punto 8 de la “siguiente tanda” (#8 de esa sección) ya lo tiene con detalle y a menor coste. No se repite aquí.

- **No se repite la métrica de modulación por tercios.** Esa métrica ya estaba como punto 10 de la “siguiente tanda” y se aplicaba a chorus/LFO/PWM en LFO. Aquí no se vuelve a plantear porque la tercera tanda se centra en comportamiento de voz, no en métrica de una señal mono estacionaria.

- **No se repite el estéreo del chorus.** Ya está en la “siguiente tanda” como punto 5, y esta tanda se mueve al bloque de voces. El estéreo del chorus sigue ahí, no aquí.

- **No se repite el barrido denso con minEffect.** Ese es punto 3 de la “siguiente tanda” y ya tiene su justificación cruzada con CHORUS 0,2 %. No se repite aquí.

### Qué queda como valor propio de esta tanda

Tras los recortes, el núcleo que **solo** esta tanda aporta es: comportamiento de seis voces (asignación, robo, nota repetida, reset), afinación por nota real (no de control), click/zipper como invariante de transición, ganancia/headroom como invariante de amplitud pura, aliasing de notas altas como calidad de señal, y ruido como señal con espectro y determinismo. El resto son relaciones cruzadas con ideas ya planteadas en otro lugar.

| # | Mejora | Tipo | Valor | Coste |
|---|---|---|---|---|
| 1 | Polifonía, asignación y robo de voz | `[nueva]` | muy alto | medio |
| 5 | Identidad y crosstalk de las seis voces | `[nueva]` | medio-alto | medio |
| 2 | Afinación por nota y rango 16'/8'/4' | `[nueva]` | muy alto | medio |
| 3 | Clics y zipper en transiciones | `[nueva]` | alto | medio |
| 4 | Invariantes de ganancia y headroom | `[nueva]` | alto | bajo-medio |
| 6 | Ciclo de vida de nota y reset de estado | `[nueva]` | medio | bajo-medio |
| 7 | Aliasing en notas altas | `[nueva]` | medio | medio |
| 8 | Ruido audible, determinista y con espectro | `[nueva]` | medio | bajo-medio |

## 1. Polifonía, asignación y robo de voz — `[nueva]`

**Por qué merece la pena.** `RenderRig` dispara una sola nota y los bancos
comparan una huella por patch. El motor tiene seis voces, `numVoices`,
`stealPending`, `noteOff` y una cola de frases que ningún test del banco ejerce.
Un cambio en la asignación puede hacer que la séptima nota no suene, que se
robe la voz equivocada, que quede una voz colgada o que dos notas compartan
estado; con una sola nota, todo eso pasa desapercibido. `SustainModeTests`
prueba note-on/note-off, pero no la polifonía completa ni el robo.

**Propuesta.** Un bloque de voz con cuatro pasos: tocar 6 notas y comprobar que
las 6 están vivas y afinadas; tocar la séptima y comprobar que hay robo
determinista y que la nota robada deja de sonar; soltar una nota y comprobar
que su cola no corta las demás; repetir el mismo patrón y exigir la misma
huella de asignación. Medir energía total y fundamental por voz, no solo RMS
global. Sin línea base: la invariante es «6 voces se oyen, la séptima roba una
y ninguna queda colgada».

## 5. Identidad y crosstalk de las seis voces — `[nueva]`

**Por qué merece la pena.** La polifonía del punto 1 dice cuántas voces suenan;
esta dice **cuáles** suenan. `JunoVoice` tiene índice de voz, drift de
calibración, `voiceIndex` para el pan de unison y un `neighborCrosstalk` que
puede filtrar estado entre voces. Un bug de índice puede hacer que todas las
voces compartan la misma deriva o que la voz 0 aparezca en el canal de la voz 5
sin que el RMS total lo note.

**Propuesta.** Tocar cada nota por separado y comparar fundamental y nivel por
voz; después tocar una sola voz y comprobar que las otras no aportan energía.
Exigir que las seis estén dentro de una tolerancia de afinación y nivel, pero
que no sean bit a bit idénticas: la deriva de voz es parte del carácter del 6.
Es una guarda de identidad, no una comparación de línea base.

## 2. Afinación por nota y rango 16'/8'/4' — `[nueva]`

**Por qué merece la pena.** `DCOTests` prueba el DCO a 440 Hz y
`UnisonTests` mira el reparto de unison, pero el banco no comprueba que una
nota MIDI concrete la frecuencia correcta al pasar por `JunoVoice`, ni que las
tres posiciones de rango bajen/suben exactamente una octava. La tabla de
afinación, el `dcoRange` que hoy `applyJ6Patch` fija en 8', y el key tracking
del VCF pueden estar mal sin mover una huella de C4 de forma reconocible.

**Propuesta.** Medir la fundamental por Goertzel en C2, C4 y C6 y exigir un
error en cents dentro de un presupuesto; repetir en 16', 8' y 4' y comprobar
ratios 2:1 y 1:2. Añadir una nota distinta para VCF KYBD: el centroide debe
subir con la nota cuando `kybdTracking > 0` y quedarse quieto cuando es 0. Es
complementaria a RANGE: RANGE dice que el control existe, esta dice que la
afinación que produce es la correcta.

## 3. Clics y zipper en transiciones — `[nueva]`

**Por qué merece la pena.** Todas las huellas actuales miden una ventana
estacionaria de 0,9 o 1,5 s. Un click de note-on, un pop al cambiar el coro o
un salto de `masterVolume` puede ser perfectamente audible y dejar el RMS, el
centroide y el zcr casi iguales. `JunoVoice` ya tiene una rampa de gate de 32
muestras para evitar clicks, pero no hay ninguna guarda que lo demuestre en el
banco; el día que alguien la quite, la suite seguirá verde.

**Propuesta.** Medir la discontinuidad máxima entre muestras consecutivas en
las primeras y últimas muestras de una transición, normalizada por el RMS
local, para note-on, note-off, cambio de chorus 0↔I↔II y salto de VCF/volumen.
Un umbral calibrado con la rampa actual convierte «no hace clic» en una
invariante. No necesita baseline y caza justo lo que la comparación de huellas
no ve.

## 4. Invariantes de ganancia y headroom — `[nueva]`

**Por qué merece la pena.** `ParameterEffectTests` comprueba que mover
`masterVolume` o `vcaLevel` cambia la salida, pero no que la cambie **solo** en
amplitud. Si la ganancia se aplica antes del VCF, o dos veces, el nivel cambia
y el test pasa, pero el timbre y el headroom son otros. Es el fallo clásico de
una etapa de ganancia mal colocada: el parámetro «hace algo» y aun así está
mal.

**Propuesta.** Renderizar el mismo patch a dos niveles de `masterVolume` y de
`vcaLevel`; exigir que RMS y pico escalen en la proporción esperada (o en dB),
que el centroide y el zcr no se muevan fuera de una tolerancia pequeña, y que
el pico no supere el techo. Si el motor satura, el test debe decirlo con el
nivel exacto, no fallar por una diferencia de huella. Es barato y protege una
zona que hoy solo se mira de oído.

## 6. Ciclo de vida de nota y reset de estado — `[nueva]`

**Por qué merece la pena.** El rig crea un `RenderRig` nuevo por caso, así que
nunca prueba dos notas seguidas en el mismo motor. El LFO, el ADSR, el chorus
BBD y el VCF tienen estado; después de un note-off, una segunda nota con los
mismos parámetros debería dar la misma huella que la primera, salvo la cola de
release. Si queda una fase o un `stealPending` pegado, el banco no lo ve porque
nunca reutiliza el motor.

**Propuesta.** Renderizar note-on/note-off/note-on con los mismos parámetros y
comparar la huella de la segunda nota con la primera; separar la cola de
release para no confundirla con estado residual. Repetir con un cambio de
chorus entre ambas y con un note-off durante el ataque. La invariante es
«misma entrada, misma salida, sin memoria oculta», y no exige baseline.

## 7. Aliasing en notas altas — `[nueva]`

**Por qué merece la pena.** El banco mide C4. Un DCO o un PWM con PolyBLEP
puede estar bien en el centro del teclado y aliasar en C7, sobre todo con
pulso estrecho y VCF abierto. El centroide de C4 no lo ve; una línea base de
C4 tampoco. La tasa de muestreo del punto 6 de la sección anterior mide la
estabilidad de la ley, no la energía espuria.

**Propuesta.** Renderizar C6/C7 con pulso estrecho y sierra, y medir la energía
en bins que no correspondan a armónicos de la fundamental (por encima de
Nyquist o en una rejilla de alias). Comparar 44,1/48/96 kHz y exigir que la
energía espuria no crezca por encima de un presupuesto. Es una guarda de
calidad de señal, no de fidelidad histórica; el umbral se calibra una vez.

## 8. Ruido audible, determinista y con espectro — `[nueva]`

**Por qué merece la pena.** El fixture del 6 nunca pasa de `noise = 0,06` y la
matriz no tiene una fila de ruido. El generador puede estar muerto, sesgado o
cambiar de semilla entre builds y el banco no lo distingue de «noise bajo».
Además, el ruido del 6 no es solo nivel: su color es parte del sonido.

**Propuesta.** Una fila con `noise` audible y el resto neutro: comprobar que
RMS y banda alta suben, que el espectro no es un tono ni DC, que la media es
~0 y que dos renders con la misma semilla dan la misma huella. Si el motor usa
una semilla global, documentarla y fijarla; si no, el test debe fallar por no
determinista. Es la única señal del panel que hoy no tiene ni nivel ni espectro
en el banco.

## Si solo hubiera tres de esta tanda

1. **#1**: la polifonía es el comportamiento que el banco entero da por hecho y
   nunca ejerce; un fallo ahí invalida la lectura de cualquier patch.
2. **#2**: sin una guarda de afinación por nota, RANGE y VCF KYBD pueden estar
   mal aunque sus controles «hagan algo».
3. **#3**: un click o un zipper es audible y la huella estacionaria no lo ve;
   es la mejora nueva más barata que cierra un agujero real de calidad.

Después: #4 (ganancia), #5 (identidad de voces), #6 (reset), #7 (aliasing) y
#8 (ruido). Las tres primeras no necesitan regenerar ninguna línea base.

Nota de consistencia interna: esta tanda sigue la misma regla que las otras secciones
de `brainstorm.md` y que `roadmap.md` §18.19 — si se toca una fila, se toca en los dos
ficheros. Ninguna de estas ocho ideas está empezada; este documento no toca código,
fixtures ni líneas base.
