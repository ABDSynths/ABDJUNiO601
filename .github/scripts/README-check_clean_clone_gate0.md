# check_clean_clone_gate0.sh

Gate 0 sobre un checkout limpio de HEAD, independiente del worktree actual.
Un modelo por defecto: **Juno-106** (`MODEL=1` / `JUNO_TARGET_MODEL=1`).

## Qué hace

1. Exporta HEAD a un directorio temporal con `git worktree add --detach` (sin red,
   sin copiar nada del worktree). El worktree lo mantiene git y el trap lo borra con
   `git worktree remove` + `git worktree prune`. **Si `git worktree` no está
   disponible, falla en duro** (código 2): `git archive` o `checkout-index` no dan
   un árbol usable para cmake+msbuild, así que no se usan como sustituto.
2. Compila `JunoUnitTests` dentro de ese checkout con CMake y lo ejecuta con
   `JUNO_REQUIRE_FIXTURES=1` y `JUNO_REPO_ROOT` apuntando al checkout exportado.
3. Comprueba **los mismos contratos de log que la CI** (los mismos `grep -qE` que
   `.github/workflows/`: líneas `DRIFT,` y `DRIFT_BAND,`, los seis bancos con
   `[BANCO]: N filas`, `Filas comparadas contra linea base: N`, la frase
   `No reproducible en este clon: ninguno` y ausencia de `Linea base ausente`).
4. Compara con una ejecución del árbol actual hecha con **el mismo modelo**: solo
   el código de salida y las líneas de contrato (número de `DRIFT,`, de
   `DRIFT_BAND,`, `Filas comparadas contra linea base: N`, presencia de
   `No reproducible en este clon: ninguno` y qué bancos declararon filas).
5. Informa qué baselines y fixtures están en `HEAD` (`HEAD`), cuáles están
   modificados en el worktree (`MODIFICADO`, que el checkout limpio no usa) y cuáles
   existen solo aquí (`SIN TRACK`). No repite la lista de `TestRepoFile.h`: solo los
   tres ficheros que este gate necesita se exigen de verdad, al exportar.

## Alcance: lo que este gate no cubre

- **No sustituye a la matriz de CI.** La CI construye J-106, J-60 y J-6 en Linux y
  Windows, con sus jobs por compilador; esto corre **un** modelo, en esta máquina,
  contra un checkout de HEAD. Un verde aquí no implica un verde en la matriz.
- **No valida otras toolchains ni Linux.** No hay cross-compiler, ni clang, ni
  `workflow` de CI ejecutado: usa el compilador por defecto de CMake aquí.
- **No comprueba los cambios sin commitear del árbol actual.** No los aplica, no los
  valida y no responde por ellos: si existen en las entradas del binario, la
  comparación se omite con `worktree_run=skipped_dirty`.

## Qué no hace

- **No clona JUCE.** Se pasa con `--juce DIR` (o `$JUCE_DIR`, o `$JUCE_PATH`, o se
  usa el `JUCE/` del worktree); si no aparece, falla diciendo qué pasar.
- **No descarga WebView2.** `JunoUnitTests` solo enlaza `juce_audio_basics`,
  `juce_audio_processors`, `juce_audio_formats` y `juce_core`: no toca el módulo web.
- **No hace checkout de ABDShared por sha ni deja que CMake caiga en
  `FetchContent`.** Se pasa con `--abdshared DIR` (el directorio que contiene
  `Code/CMakeLists.txt`) y se expone como hermano del export con una junction,
  que es donde `CMakeLists.txt` lo busca.
- No copia artefactos del worktree al checkout limpio.
- No compara logs completos, ni líneas `!!!`, ni bytes de binario: dos binarios
  distintos pueden cumplir los mismos contratos, y comparar `.exe` no dice nada
  sobre las baselines.

## Cuándo se omite la comparación

La comparación no se simula. Se omite, diciendo el motivo, si el árbol actual no
es comparable:

| Salida | Motivo |
| --- | --- |
| `worktree_run=skipped_no_executable` | no hay `JunoUnitTests` construido (o `WORKTREE_EXE` no apunta a uno) |
| `worktree_run=skipped_status_failed` | `git status` falló: no se puede demostrar que el árbol esté limpio |
| `worktree_run=skipped_dirty` | hay cambios sin commitear en `Source`, `CMakeLists.txt`, `CMake`, `DspSources.cmake`, `Tests` o `scripts`: no se sabe qué código mide ese binario |
| `worktree_run=skipped_unknown_model` | no hay `CMakeCache.txt` cerca del binario: sin modelo confirmado no se compara |
| `worktree_run=skipped_model_mismatch` | el `CMakeCache.txt` del binario declara otro `JUNO_TARGET_MODEL` que el del checkout limpio |

Un árbol no comparable **nunca** produce `comparison_same=true`: la tabla solo se
imprime cuando el árbol está limpio, tiene modelo confirmado y coincide.

Con el árbol limpio sale `comparison_same=true|false` y, si difieren, la clave
(`comparison_differs=exit,rows,...`).

Replicar aquí el clon de JUCE, la descarga de WebView2 o el checkout de ABDShared
sería una segunda fuente de verdad frente a la CI, y se desincronizaría.

## Uso

```bash
.github/scripts/check_clean_clone_gate0.sh \
  --juce  D:/desarrollos/juce \
  --abdshared D:/desarrollos/ABDSynth/ABDShared
```

| Opción | Efecto |
| --- | --- |
| `--juce DIR` | Directorio de JUCE con `CMakeLists.txt`. Default: `$JUCE_DIR`, `$JUCE_PATH` o `JUCE/` del worktree. |
| `--abdshared DIR` | Directorio ABDShared con `Code/CMakeLists.txt`. Default: hermano `../ABDShared` o `../ABDSharedCode`. |
| `--target-model N` | Modelo a construir y comparar (0 SuperSix, 1 J106, 2 J60, 3 J6). Default `1`. También por entorno: `MODEL` o `JUNO_TARGET_MODEL`. |
| `--external-build PATH` | Binario (o directorio) ya compilado: omite la compilación. Las baselines siguen saliendo del checkout limpio. |
| `--export DIR` | Directorio de exportación. Default: temporal, borrado al salir. |
| `--isolated-git-dir` | Deja el directorio git del export fuera del repo, en un temp borrado por el trap. `git worktree add` no acepta `--separate-git-dir` (esa opción es de `git init`/`git clone`), así que este modo inicializa con `git init --separate-git-dir` y trae HEAD desde el repo local, sin red. |
| `--keep` | Conserva el checkout exportado (queda `run.log` dentro). |

Variables de entorno equivalentes: `MODEL`, `JUNO_TARGET_MODEL`, `EXTERNAL_BUILD_DIR`,
`CLEAN_CLONE_DIR`, `JUCE_DIR`, `ABDSHARED_ROOT`, `WORKTREE_EXE`.

## Salida

Líneas clave: `clean_exit`, `clean_contracts_ok`, `clean_rows` (número),
`worktree_exit`, `worktree_run` o la tabla `clave clean worktree` con `exit`,
`drift`, `drift_band`, `rows`, `ninguno`, `sin_base` y `banks`; después
`comparison_same` y `comparison_differs`.

Códigos de salida: `0` contratos del checkout limpio OK; `2` uso o dependencia
ausente; `3` HEAD no trae un fichero obligatorio; `4` no se produjo el binario;
`5` falló un contrato de log.
