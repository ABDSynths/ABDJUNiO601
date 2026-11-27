#!/usr/bin/env bash
# check_clean_clone_gate0.sh
#
# Gate 0: checkout limpio de HEAD -> build de JunoUnitTests ahi -> contratos de log
# de la CI -> comparacion con el arbol actual -> que baselines/fixtures estan en HEAD.
#
# Nada mas. No clona JUCE, no descarga WebView2, no hace checkout de ABDShared por
# sha, no usa FetchContent y no sustituye el worktree por git archive: las
# dependencias externas se pasan como parametros y el arbol sale de git worktree.
#
# Alcance: un modelo por defecto (JUNO_TARGET_MODEL=1, Juno-106). El gate NO
# sustituye a la matriz de CI (J-106, J-60, J-6 por sistema y compilador), NO
# valida otras toolchains ni Linux, y NO comprueba ni respalda los cambios sin
# commitear del arbol actual: si los hay, la comparacion se omite diciendolo.
#
# Uso: .github/scripts/check_clean_clone_gate0.sh [opciones]
#   --juce DIR            JUCE con CMakeLists.txt. Default: $JUCE_DIR, $JUCE_PATH,
#                         o el JUCE/ del worktree.
#   --abdshared DIR       ABDShared con Code/CMakeLists.txt. Default: hermano
#                         ../ABDShared o ../ABDSharedCode.
#   --target-model N      Modelo a construir/comparar (0 SuperSix, 1 J106, 2 J60, 3 J6).
#                         Default 1. Tambien por entorno: MODEL o JUNO_TARGET_MODEL.
#   --external-build PATH JunoUnitTests ya compilado (fichero o directorio): omite la
#                         compilacion; el checkout limpio sigue siendo el de HEAD.
#   --export DIR          Donde exportar HEAD. Default: temporal.
#   --isolated-git-dir    Deja el dir git del export fuera del repo (temp + trap). No
#                         usa --separate-git-dir de worktree add, que no existe: hace
#                         git init --separate-git-dir y trae HEAD del repo local.
#   --keep                No borra el export al terminar.
#   -h | --help           Esta ayuda.
#
# Salidas: 0 contratos del checkout limpio OK; 2 uso o dependencia ausente; 3 HEAD no
# trae un fichero que el gate necesita; 4 no se produjo el binario; 5 fallo un contrato.

set -euo pipefail

die() { echo "ERROR: $*" >&2; exit 2; }
say() { printf '%s\n' "$*"; }
usage() { sed -n '2,33p' "${BASH_SOURCE[0]}" | sed 's/^# \{0,1\}//'; }

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"

# Sube por el arbol buscando la marca del repo. `git -C <ruta absoluta MSYS>` aborta
# con "dubious ownership", asi que la raiz se resuelve sin git.
find_repo_root() {
  local d="$1"
  while [[ -n "$d" && "$d" != "/" ]]; do
    # en un worktree .git es un fichero, no un directorio
    if [[ -f "$d/.repo-root" && ( -d "$d/.git" || -f "$d/.git" ) ]]; then
      printf '%s\n' "$d"; return 0
    fi
    d="$(dirname "$d")"
  done
  return 1
}
REPO_ROOT="$(find_repo_root "$SCRIPT_DIR" || true)"
[[ -n "$REPO_ROOT" ]] || die "no se encuentra la raiz del repo desde $SCRIPT_DIR"
cd "$REPO_ROOT"

# MODEL es el nombre corto; JUNO_TARGET_MODEL es el que entiende CMake.
JUNO_TARGET_MODEL="${MODEL:-${JUNO_TARGET_MODEL:-1}}"
EXTERNAL_BUILD_DIR="${EXTERNAL_BUILD_DIR:-}"
CLEAN_CLONE_DIR="${CLEAN_CLONE_DIR:-}"
JUCE_DIR="${JUCE_DIR:-}"
ABDSHARED_ROOT="${ABDSHARED_ROOT:-}"
KEEP=0
ISOLATED=0

while [[ $# -gt 0 ]]; do
  case "$1" in
    --juce)             JUCE_DIR="${2:-}"; shift 2 ;;
    --abdshared)        ABDSHARED_ROOT="${2:-}"; shift 2 ;;
    --target-model)     JUNO_TARGET_MODEL="${2:-}"; shift 2 ;;
    --external-build)   EXTERNAL_BUILD_DIR="${2:-}"; shift 2 ;;
    --export)           CLEAN_CLONE_DIR="${2:-}"; shift 2 ;;
    --isolated-git-dir) ISOLATED=1; shift ;;
    --keep)             KEEP=1; shift ;;
    -h|--help)          usage; exit 0 ;;
    *)                  die "opcion desconocida: $1 (usa --help)" ;;
  esac
done

# --- dependencias externas (solo si se compila) -------------------------------

WILL_BUILD=1
[[ -n "$EXTERNAL_BUILD_DIR" ]] && WILL_BUILD=0

if [[ "$WILL_BUILD" -eq 1 && -z "$JUCE_DIR" ]]; then
  if [[ -f "$REPO_ROOT/JUCE/CMakeLists.txt" ]]; then
    JUCE_DIR="$REPO_ROOT/JUCE"
  elif [[ -n "${JUCE_PATH:-}" && -f "$JUCE_PATH/CMakeLists.txt" ]]; then
    JUCE_DIR="$JUCE_PATH"
  fi
fi
if [[ "$WILL_BUILD" -eq 1 ]]; then
  [[ -n "$JUCE_DIR" && -f "$JUCE_DIR/CMakeLists.txt" ]] ||
    die "sin JUCE. Pasa --juce DIR (con CMakeLists.txt). No se clona."
fi
[[ -n "$JUCE_DIR" && -f "$JUCE_DIR/CMakeLists.txt" ]] && JUCE_DIR="$(cd "$JUCE_DIR" && pwd)"

if [[ "$WILL_BUILD" -eq 1 && -z "$ABDSHARED_ROOT" ]]; then
  for cand in "$REPO_ROOT/../ABDShared" "$REPO_ROOT/../ABDSharedCode"; do
    if [[ -f "$cand/Code/CMakeLists.txt" ]]; then ABDSHARED_ROOT="$cand"; break; fi
  done
fi
if [[ -n "$ABDSHARED_ROOT" && -f "$ABDSHARED_ROOT/Code/CMakeLists.txt" ]]; then
  ABDSHARED_ROOT="$(cd "$ABDSHARED_ROOT" && pwd)"
else
  [[ "$WILL_BUILD" -eq 1 ]] &&
    die "sin ABDShared. Pasa --abdshared DIR (con Code/CMakeLists.txt). No se descarga."
  ABDSHARED_ROOT=""
fi

# --- exportar HEAD ------------------------------------------------------------
#
# Modo por defecto: git worktree add --detach, que mantiene git y borra el trap. Si
# git worktree no existe se falla en duro: sin worktree no hay arbol que compilar, y
# git archive/checkout-index no dan un arbol usable para cmake+msbuild.
# Modo --isolated-git-dir: mismo arbol con el dir git en un temp, via
# git init --separate-git-dir + fetch local (worktree add no acepta esa opcion).

CREATED_JUNCTION=""
CREATED_EXPORT=0
CREATED_ROOT=0
GITDIR=""
EXPORT_ROOT=""

cleanup() {
  cd "$REPO_ROOT" 2>/dev/null || true
  if [[ -n "$CREATED_JUNCTION" && -e "$CREATED_JUNCTION" ]]; then
    rm -rf "$CREATED_JUNCTION" 2>/dev/null || true
  fi
  [[ "$KEEP" -eq 1 ]] && return 0
  if [[ "$ISOLATED" -eq 1 ]]; then
    [[ "$CREATED_EXPORT" -eq 1 && -d "$CLEAN_CLONE_DIR" ]] && rm -rf "$CLEAN_CLONE_DIR" 2>/dev/null || true
    [[ -n "$GITDIR" && -d "$GITDIR" ]] && rm -rf "$GITDIR" 2>/dev/null || true
  elif [[ "$CREATED_EXPORT" -eq 1 && -d "$CLEAN_CLONE_DIR" ]]; then
    git worktree remove --force "$CLEAN_CLONE_DIR" >/dev/null 2>&1 ||
      rm -rf "$CLEAN_CLONE_DIR" 2>/dev/null || true
    git worktree prune >/dev/null 2>&1 || true
  fi
  # el mktemp que contiene export y junction tambien se va
  if [[ "$CREATED_ROOT" -eq 1 && -d "$EXPORT_ROOT" ]]; then
    rmdir "$EXPORT_ROOT" 2>/dev/null || rm -rf "$EXPORT_ROOT" 2>/dev/null || true
  fi
}
trap cleanup EXIT

if [[ -z "$CLEAN_CLONE_DIR" ]]; then
  EXPORT_ROOT="$(mktemp -d "${TMPDIR:-/tmp}/gate0_cleanclone.XXXXXX")"
  CLEAN_CLONE_DIR="$EXPORT_ROOT/repo"
  CREATED_EXPORT=1
  CREATED_ROOT=1
else
  mkdir -p "$(dirname "$CLEAN_CLONE_DIR")"
  EXPORT_ROOT="$(cd "$(dirname "$CLEAN_CLONE_DIR")" && pwd)"
  rm -rf "$CLEAN_CLONE_DIR"
fi

HEAD_REV="$(git rev-parse --short HEAD)"

if [[ "$ISOLATED" -eq 1 ]]; then
  GITDIR="$(mktemp -d "${TMPDIR:-/tmp}/gate0_gitdir.XXXXXX")"
  rmdir "$GITDIR"
  git init --quiet --separate-git-dir="$GITDIR" "$CLEAN_CLONE_DIR" >/dev/null 2>&1 ||
    die "git init --separate-git-dir no disponible en $(git --version)"
  ( cd "$CLEAN_CLONE_DIR" &&
      git fetch --quiet --no-tags "$REPO_ROOT" HEAD &&
      git checkout --quiet --detach FETCH_HEAD ) >/dev/null 2>&1 ||
    die "no se pudo materializar HEAD con git dir separado en $CLEAN_CLONE_DIR"
else
  git worktree add -h >/dev/null 2>&1 ||
    die "git worktree add no disponible en $(git --version); sin worktree no hay arbol compilable. Actualiza git o usa --isolated-git-dir."
  git worktree add --detach "$CLEAN_CLONE_DIR" HEAD >/dev/null 2>&1 ||
    die "no se pudo exportar HEAD con git worktree add en $CLEAN_CLONE_DIR"
fi

say "exportado HEAD en $CLEAN_CLONE_DIR ($HEAD_REV, modo $( [[ "$ISOLATED" -eq 1 ]] && echo isolated-git-dir || echo worktree ))"

for f in .repo-root Tests/baseline/baseline_manifest.json J106_Factory_Bank.csv; do
  [[ -f "$CLEAN_CLONE_DIR/$f" ]] || { echo "ERROR: el checkout de HEAD no trae $f" >&2; exit 3; }
done

# CMakeLists.txt busca ABDShared en ../ABDShared/Code respecto del arbol fuente: se
# enlaza el directorio real como hermano del export. Nada se copia ni se baja.
LINK="$EXPORT_ROOT/ABDShared"
if [[ -n "$ABDSHARED_ROOT" ]]; then
  if [[ ! -e "$LINK" ]]; then
    if [[ "${OS:-}" == "Windows_NT" ]] && command -v cmd >/dev/null 2>&1; then
      cmd //c mklink /J "$(cygpath -w "$LINK")" "$(cygpath -w "$ABDSHARED_ROOT")" >/dev/null
    else
      ln -s "$ABDSHARED_ROOT" "$LINK"
    fi
    CREATED_JUNCTION="$LINK"
  fi
  [[ -f "$LINK/Code/CMakeLists.txt" ]] ||
    die "no se pudo exponer ABDShared junto al checkout limpio"
fi

# --- compilar y ejecutar ------------------------------------------------------

if [[ -n "$EXTERNAL_BUILD_DIR" ]]; then
  if [[ -f "$EXTERNAL_BUILD_DIR" ]]; then
    JUNO_EXE="$EXTERNAL_BUILD_DIR"
  else
    JUNO_EXE="$(find "$EXTERNAL_BUILD_DIR" -maxdepth 4 -name 'JunoUnitTests*' -type f 2>/dev/null | head -n 1)"
  fi
  [[ -n "$JUNO_EXE" && -f "$JUNO_EXE" ]] ||
    die "--external-build no tiene JunoUnitTests: $EXTERNAL_BUILD_DIR"
  # absoluto: el binario se ejecuta desde el checkout limpio
  JUNO_EXE="$(cd "$(dirname "$JUNO_EXE")" && pwd)/$(basename "$JUNO_EXE")"
  say "binario reutilizado: $JUNO_EXE (compilacion omitida)"
else
  BUILD_DIR="$CLEAN_CLONE_DIR/build"
  mkdir -p "$BUILD_DIR"
  say "configurando (JUCE_PATH=$JUCE_DIR, modelo=$JUNO_TARGET_MODEL)..."
  cmake -S "$CLEAN_CLONE_DIR" -B "$BUILD_DIR" \
        -DCMAKE_BUILD_TYPE=Release \
        -DJUNO_TARGET_MODEL="$JUNO_TARGET_MODEL" \
        -DJUCE_PATH="$JUCE_DIR" > "$BUILD_DIR/cmake.log" 2>&1 ||
    { echo "--- cmake.log (tail) ---" >&2; tail -n 60 "$BUILD_DIR/cmake.log" >&2; exit 4; }
  say "compilando JunoUnitTests..."
  cmake --build "$BUILD_DIR" --config Release --target JunoUnitTests > "$BUILD_DIR/build.log" 2>&1 ||
    { echo "--- build.log (tail) ---" >&2; tail -n 80 "$BUILD_DIR/build.log" >&2; exit 4; }
  JUNO_EXE="$(find "$BUILD_DIR" -name 'JunoUnitTests*' -type f 2>/dev/null | head -n 1)"
  [[ -n "$JUNO_EXE" && -f "$JUNO_EXE" ]] || { echo "ERROR: no se produjo JunoUnitTests" >&2; exit 4; }
fi

RUN_LOG="$CLEAN_CLONE_DIR/run.log"
say "ejecutando en el checkout limpio (JUNO_REQUIRE_FIXTURES=1)..."
CLEAN_EXIT=0
( cd "$CLEAN_CLONE_DIR" && JUNO_REQUIRE_FIXTURES=1 JUNO_REPO_ROOT="$CLEAN_CLONE_DIR" \
    "$JUNO_EXE" > "$RUN_LOG" 2>&1 ) || CLEAN_EXIT=$?
say "clean_exit=$CLEAN_EXIT"

# --- contratos de log: una sola implementacion -------------------------------
#
# Los mismos grep que .github/workflows. Se calculan como datos (snapshot) y de ahi
# salen tanto el veredicto del checkout limpio como la comparacion, para que no haya
# dos listas que se puedan desincronizar.

BANKS=(render_baseline J60PATCH J106PATCH J106KRPATCH J6PATCH J6FROMJ60PATCH)

snapshot() {  # $1 = log, $2 = exit -> lineas clave=valor
  local log="$1" bank banks=""
  for bank in "${BANKS[@]}"; do
    grep -qE "^  .+ \[$bank\]: [1-9][0-9]* filas" "$log" && banks+="$bank,"
  done
  printf 'exit=%s\n'       "$2"
  printf 'drift=%s\n'      "$(grep -cE '^DRIFT,[0-9]+,' "$log" || true)"
  printf 'drift_band=%s\n' "$(grep -cE '^DRIFT_BAND,' "$log" || true)"
  printf 'rows=%s\n'       "$(grep -E 'Filas comparadas contra linea base' "$log" | tail -n 1 | sed 's/.*: *//' || true)"
  printf 'ninguno=%s\n'    "$(grep -cF 'No reproducible en este clon: ninguno' "$log" || true)"
  printf 'sin_base=%s\n'   "$(grep -c 'Linea base ausente' "$log" || true)"
  printf 'banks=%s\n'      "${banks:-none}"
}

contract_failures() {  # $1 = snapshot -> imprime un FAIL por contrato incumplido
  local snap="$1" key val bank failures=0
  if [[ "$(sed -n 's/^drift=//p' <<< "$snap")" -eq 0 ]]; then
    echo "FAIL: sin lineas DRIFT: el banco de escenarios no corrio." >&2; failures=1
  fi
  if [[ "$(sed -n 's/^drift_band=//p' <<< "$snap")" -eq 0 ]]; then
    echo "FAIL: sin DRIFT_BAND: no se comparo contra la linea base de render." >&2; failures=1
  fi
  for bank in "${BANKS[@]}"; do
    [[ "$(sed -n 's/^banks=//p' <<< "$snap")" == *"$bank,"* ]] ||
      { echo "FAIL: el banco $bank no declaro filas." >&2; failures=1; }
  done
  if [[ -z "$(sed -n 's/^rows=//p' <<< "$snap")" ]]; then
    echo "FAIL: sin recuento de filas comparadas." >&2; failures=1
  fi
  if [[ "$(sed -n 's/^ninguno=//p' <<< "$snap")" -eq 0 ]]; then
    echo "FAIL: no declara 'No reproducible en este clon: ninguno'." >&2; failures=1
  fi
  if [[ "$(sed -n 's/^sin_base=//p' <<< "$snap")" -ne 0 ]]; then
    echo "FAIL: se ejecuto sin linea base de render." >&2; failures=1
  fi
  return "$failures"
}

CLEAN_SNAP="$(snapshot "$RUN_LOG" "$CLEAN_EXIT")"
CLEAN_CONTRACTS_OK=true
contract_failures "$CLEAN_SNAP" || CLEAN_CONTRACTS_OK=false
say "clean_contracts_ok=$CLEAN_CONTRACTS_OK"
say "clean_rows=$(sed -n 's/^rows=//p' <<< "$CLEAN_SNAP")"

# --- comparar con el arbol actual --------------------------------------------
#
# Comparar = mismo modelo, mismo binario o no, y solo codigo de salida + lineas de
# contrato. No se comparan bytes de binario, ni logs completos, ni lineas '!!!'.
#
# La comparacion NO se hace a ciegas: cada motivo por el que el arbol actual no es
# comparable produce skipped_<motivo>, y el resultado no se imprime como verde.

detect_model() {  # $1 = exe -> JUNO_TARGET_MODEL del CMakeCache que lo construyo
  local d
  d="$(cd "$(dirname "$1")" && pwd)"
  while [[ -n "$d" && "$d" != "/" ]]; do
    if [[ -f "$d/CMakeCache.txt" ]]; then
      sed -n 's/^JUNO_TARGET_MODEL[^=]*=//p' "$d/CMakeCache.txt" | head -n 1
      return 0
    fi
    d="$(dirname "$d")"
  done
  return 1
}

WORKTREE_EXE="${WORKTREE_EXE:-}"
if [[ -z "$WORKTREE_EXE" ]]; then
  for cand in \
    "$REPO_ROOT/build_supersix/JunoUnitTests_artefacts/Release/JunoUnitTests.exe" \
    "$REPO_ROOT/build/JunoUnitTests_artefacts/Release/JunoUnitTests.exe" \
    "$REPO_ROOT/build/JunoUnitTests/JunoUnitTests"; do
    [[ -f "$cand" ]] && { WORKTREE_EXE="$cand"; break; }
  done
fi

SOURCE_INPUTS=(Source CMakeLists.txt CMake DspSources.cmake Tests scripts)

say ""
say "--- arbol actual ---"

SKIP_REASON=""
if [[ -z "$WORKTREE_EXE" || ! -f "$WORKTREE_EXE" ]]; then
  SKIP_REASON=no_executable
else
  WORKTREE_EXE="$(cd "$(dirname "$WORKTREE_EXE")" && pwd)/$(basename "$WORKTREE_EXE")"
  say "worktree_exe=$WORKTREE_EXE"
  WT_MODEL="$(detect_model "$WORKTREE_EXE" || true)"
  if ! DIRTY="$(git status --porcelain --untracked-files=all -- "${SOURCE_INPUTS[@]}" 2>&1)"; then
    SKIP_REASON=status_failed
  elif [[ -n "$DIRTY" ]]; then
    SKIP_REASON=dirty
  elif [[ -z "$WT_MODEL" ]]; then
    SKIP_REASON=unknown_model
  elif [[ "$WT_MODEL" != "$JUNO_TARGET_MODEL" ]]; then
    SKIP_REASON=model_mismatch
  fi
fi

case "$SKIP_REASON" in
  no_executable)  say "worktree_run=skipped_no_executable"
                  say "motivo: no hay JunoUnitTests construido; pasa WORKTREE_EXE." ;;
  status_failed)  say "worktree_run=skipped_status_failed"
                  say "motivo: 'git status' fallo, asi que no se puede demostrar que el arbol este limpio." ;;
  dirty)          say "worktree_run=skipped_dirty"
                  say "motivo: cambios sin commitear en las entradas del binario; no se sabe que codigo mide."
                  say "worktree_dirty_entries=$(printf '%s\n' "$DIRTY" | wc -l | tr -d ' ')"
                  printf '%s\n' "$DIRTY" | head -n 8 | sed 's/^/  /'
                  say "        (completo: git status --porcelain -- ${SOURCE_INPUTS[*]})" ;;
  unknown_model)  say "worktree_run=skipped_unknown_model"
                  say "motivo: no hay CMakeCache cerca del binario; sin modelo confirmado no se compara." ;;
  model_mismatch) say "worktree_run=skipped_model_mismatch"
                  say "motivo: el binario es del modelo $WT_MODEL y el checkout limpio usa $JUNO_TARGET_MODEL."
                  say "        Recompila o pasa --target-model $WT_MODEL." ;;
  "")             WT_LOG="$(mktemp "${TMPDIR:-/tmp}/gate0_worktree.XXXXXX.log")"
                  WT_EXIT=0
                  ( cd "$REPO_ROOT" && JUNO_REQUIRE_FIXTURES=1 JUNO_REPO_ROOT="$REPO_ROOT" \
                      "$WORKTREE_EXE" > "$WT_LOG" 2>&1 ) || WT_EXIT=$?
                  say "worktree_exit=$WT_EXIT"
                  WT_SNAP="$(snapshot "$WT_LOG" "$WT_EXIT")"
                  SAME=true
                  DIFFERS=""
                  printf '%-11s %-8s %s\n' clave clean worktree
                  while IFS='=' read -r key cval; do
                    wval="$(sed -n "s/^$key=//p" <<< "$WT_SNAP")"
                    mark=""
                    if [[ "$cval" != "$wval" ]]; then SAME=false; DIFFERS+="$key,"; mark="  <-"; fi
                    printf '%-11s %-8s %s%s\n' "$key" "${cval:-–}" "${wval:-–}" "$mark"
                  done <<< "$CLEAN_SNAP"
                  say "comparison_same=$SAME"
                  [[ -n "$DIFFERS" ]] && say "comparison_differs=${DIFFERS%,}"
                  rm -f "$WT_LOG" ;;
esac

# --- que baselines/fixtures estan versionados en HEAD ------------------------
#
# No repite la politica repo/local de TestRepoFile.h: solo informa de lo que hay en
# HEAD y de lo que existe unicamente en el worktree. Los tres ficheros que este gate
# necesita ya se comprobaron al exportar.

say ""
say "--- versionado en HEAD: Tests/baseline, Tests/fixtures, J106_Factory_Bank.csv ---"
git ls-tree -r --name-only HEAD -- Tests/baseline Tests/fixtures | sed 's/^/  HEAD        /'
for f in .repo-root J106_Factory_Bank.csv; do
  git cat-file -e "HEAD:$f" 2>/dev/null && say "  HEAD        $f"
done

MODIFIED="$(git diff --name-only -- Tests/baseline Tests/fixtures || true)"
UNTRACKED="$(git ls-files --others --exclude-standard -- Tests/baseline Tests/fixtures || true)"
if [[ -n "$MODIFIED" ]]; then
  say "  MODIFICADO  (el checkout limpio usa HEAD, no esto)"
  printf '%s\n' "$MODIFIED" | sed 's/^/  MODIFICADO  /'
fi
if [[ -n "$UNTRACKED" ]]; then
  say "  SIN TRACK   (no viajan al checkout limpio)"
  printf '%s\n' "$UNTRACKED" | sed 's/^/  SIN TRACK   /'
fi

[[ "$CLEAN_CONTRACTS_OK" == "true" ]] || exit 5
exit "$CLEAN_EXIT"
