"""Regenerates the derived fields of a baseline entry in the manifest.

The manifest repeats data that already lives in the baseline CSV and its
fixture: row count, scenario keys and fixture hash/rows. Editing those by hand
after regenerating a baseline is error-prone (hundreds of keys), so this script
derives them again.

Updated fields per entry:

  - rows           data rows in the baseline CSV
  - scenarios      key cells of each row, in file order
  - fixture.rows   data rows of the fixture CSV, or the baseline rows for
                   ``compiled``, or 0 for ``none``
  - fixture.sha256 SHA-256 of the fixture CSV (``csv`` only)
  - generation.buildVersion  JUNO_BUILD_VERSION of the repo (or --build-version)

``bench``, ``keyCells``, ``fixture.kind`` and ``fixture.path`` are left
untouched. ``generation.buildVersion`` is refreshed because a baseline
regenerated with another build cannot claim the old one.

Usage:

    python scripts/regenerate_baseline_manifest.py --all --check
    python scripts/regenerate_baseline_manifest.py --all --write
    python scripts/regenerate_baseline_manifest.py \\
        --baseline Tests/baseline/j106_patches_baseline.csv --write

``--check`` (the default) writes nothing and exits 1 if an entry is stale, so it
can be used in CI. ``--write`` rewrites the manifest in place.
"""
import argparse
import copy
import hashlib
import json
import re
import sys
from pathlib import Path, PurePosixPath

REPO = Path(__file__).resolve().parent.parent
DEFAULT_MANIFEST = "Tests/baseline/baseline_manifest.json"


class UserError(Exception):
    pass


def normalise_path(value):
    return value.replace("\\", "/")


def read_build_version(repo_root):
    path = repo_root / "Source" / "Core" / "BuildVersion.h"

    try:
        text = path.read_text(encoding="utf-8-sig")
    except FileNotFoundError:
        raise UserError("no existe %s" % path)

    match = re.search(r'#define\s+JUNO_BUILD_VERSION\s+"([^"]+)"', text)
    if not match:
        raise UserError("no se pudo leer JUNO_BUILD_VERSION de %s" % path)

    return match.group(1)


def repo_file(repo_root, relative, what):
    """Resolve a manifest path that must stay inside the repo root."""
    if not relative:
        raise UserError("%s: ruta vacia" % what)

    posix = normalise_path(relative)
    pure = PurePosixPath(posix)

    if posix.startswith("/") or ":" in pure.parts[0] or ".." in pure.parts:
        raise UserError("%s: ruta no relativa: %s" % (what, relative))

    return repo_root.joinpath(*pure.parts)


def meaningful_lines(path):
    """Non-empty, non-comment lines with their 1-based file numbers."""
    text = path.read_text(encoding="utf-8-sig")
    lines = []

    for number, raw in enumerate(text.splitlines(), 1):
        line = raw.strip()
        if not line or line.startswith("#"):
            continue
        lines.append((number, line))

    return lines


def count_csv_rows(path):
    """Data rows: every meaningful line after the first one (the header)."""
    return max(0, len(meaningful_lines(path)) - 1)


def baseline_keys(path, key_cells):
    if key_cells <= 0:
        raise UserError("%s: keyCells tiene que ser >= 1" % path)

    lines = meaningful_lines(path)
    if not lines:
        raise UserError("%s: no tiene cabecera" % path)

    keys = []
    seen = {}

    for number, line in lines[1:]:
        cells = [cell.strip() for cell in line.split(",")]

        if len(cells) < key_cells:
            raise UserError("%s:%d: la fila tiene %d celdas y keyCells es %d"
                            % (path, number, len(cells), key_cells))

        parts = cells[:key_cells]
        if any(not part for part in parts):
            raise UserError("%s:%d: clave vacia" % (path, number))

        key = ",".join(parts)
        if key in seen:
            raise UserError("%s: clave repetida '%s' en las lineas %d y %d"
                            % (path, key, seen[key], number))

        seen[key] = number
        keys.append(key)

    return keys


def sha256_file(path):
    digest = hashlib.sha256()
    with path.open("rb") as handle:
        for chunk in iter(lambda: handle.read(1024 * 1024), b""):
            digest.update(chunk)
    return digest.hexdigest()


def update_fixture(entry, repo_root, rows):
    fixture = entry.get("fixture")
    if not isinstance(fixture, dict):
        raise UserError("%s: falta 'fixture'" % entry["path"])

    kind = fixture.get("kind", "none")

    if kind == "none":
        fixture["path"] = None
        fixture["sha256"] = None
        fixture["rows"] = 0
    elif kind == "compiled":
        fixture["path"] = None
        fixture["sha256"] = None
        fixture["rows"] = rows
    elif kind == "csv":
        fixture_path = fixture.get("path")
        if not fixture_path:
            raise UserError("%s: fixture csv sin 'path'" % entry["path"])

        file = repo_file(repo_root, fixture_path, "%s: fixture" % entry["path"])
        if not file.is_file():
            raise UserError("%s: no existe el fixture %s" % (entry["path"], fixture_path))

        fixture["sha256"] = sha256_file(file)
        fixture["rows"] = count_csv_rows(file)
    else:
        raise UserError("%s: tipo de fixture desconocido '%s'"
                        % (entry["path"], kind))

    return fixture


def update_entry(entry, repo_root, build_version):
    before = copy.deepcopy(entry)

    generation = entry.get("generation")
    if not isinstance(generation, dict):
        raise UserError("%s: falta 'generation'" % entry["path"])

    key_cells = entry.get("keyCells", 1)
    if not isinstance(key_cells, int):
        raise UserError("%s: 'keyCells' no es un entero" % entry["path"])

    baseline = repo_file(repo_root, entry["path"], "linea base")
    if not baseline.is_file():
        raise UserError("no existe la linea base %s" % entry["path"])

    keys = baseline_keys(baseline, key_cells)
    entry["rows"] = len(keys)
    entry["scenarios"] = keys
    entry["fixture"] = update_fixture(entry, repo_root, len(keys))
    generation["buildVersion"] = build_version

    return entry != before


def select_entries(manifest, wanted):
    entries = manifest.get("baselines")
    if not isinstance(entries, list):
        raise UserError("el manifiesto no tiene un array 'baselines'")

    by_path = {}
    for entry in entries:
        if not isinstance(entry, dict) or not isinstance(entry.get("path"), str):
            raise UserError("una entrada del manifiesto no tiene 'path'")
        if entry["path"] in by_path:
            raise UserError("entrada repetida en el manifiesto: %s" % entry["path"])
        by_path[entry["path"]] = entry

    if wanted is None:
        return entries

    selected = []
    for path in wanted:
        key = normalise_path(path)
        if key not in by_path:
            raise UserError("el manifiesto no declara la linea base '%s'" % key)
        selected.append(by_path[key])

    return selected


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    target = parser.add_mutually_exclusive_group(required=True)
    target.add_argument("--all", action="store_true", help="regenera todas las entradas")
    target.add_argument("--baseline", action="append", metavar="PATH",
                        help="linea base concreta (repetible)")
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--check", action="store_true",
                      help="no escribe; sale con 1 si hay cambios (por defecto)")
    mode.add_argument("--write", action="store_true",
                      help="reescribe el manifiesto")
    parser.add_argument("--manifest", default=DEFAULT_MANIFEST,
                        help="manifiesto a actualizar (por defecto %(default)s)")
    parser.add_argument("--repo-root", default=str(REPO),
                        help="raiz del repo (por defecto la del script)")
    parser.add_argument("--build-version", default=None,
                        help="version a declarar (por defecto JUNO_BUILD_VERSION)")
    args = parser.parse_args()

    try:
        repo_root = Path(args.repo_root).resolve()
        manifest_path = Path(args.manifest)
        if not manifest_path.is_absolute():
            manifest_path = repo_file(repo_root, args.manifest, "manifiesto")

        try:
            manifest = json.loads(manifest_path.read_text(encoding="utf-8"))
        except FileNotFoundError:
            raise UserError("no existe el manifiesto %s" % manifest_path)
        except json.JSONDecodeError as error:
            raise UserError("JSON invalido en %s: %s" % (manifest_path, error))

        wanted = None if args.all else args.baseline
        entries = select_entries(manifest, wanted)
        build_version = args.build_version or read_build_version(repo_root)

        if not build_version:
            raise UserError("la version de la build esta vacia")

        print("buildVersion: %s" % build_version)

        changed = []
        for entry in entries:
            if update_entry(entry, repo_root, build_version):
                changed.append(entry["path"])

        for entry in entries:
            if entry["path"] not in changed:
                marker = "ok"
            else:
                marker = "update" if args.write else "stale"

            fixture = entry["fixture"]
            print("%-6s %s: %d filas, fixture %s (%d filas, %s), build %s"
                  % (marker, entry["path"], entry["rows"], fixture["kind"],
                     fixture["rows"], fixture["sha256"] or "-",
                     entry["generation"]["buildVersion"]))

        if args.write:
            if changed:
                text = json.dumps(manifest, indent=2, ensure_ascii=False) + "\n"
                with manifest_path.open("w", encoding="utf-8", newline="\n") as handle:
                    handle.write(text)
                print("\nactualizado %s (%d entradas)" % (manifest_path, len(changed)))
            else:
                print("\nsin cambios")
            return 0

        if changed:
            print("\n%d entrada(s) desactualizada(s); usa --write" % len(changed))
            return 1

        print("\nsin cambios")
        return 0
    except UserError as error:
        print("error: %s" % error, file=sys.stderr)
        return 2


if __name__ == "__main__":
    sys.exit(main())
