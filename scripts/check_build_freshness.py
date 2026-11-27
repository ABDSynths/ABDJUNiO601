"""Audita binarios obsoletos en los build dirs del repo.

Recorre build, build-ci, build_j6, build_verify, build_supersix y build_j106
(configurable con --build-dirs) y compara la fecha de cada .exe/.dll con la del
fichero mas reciente de Source/ (configurable con --source-dir). Un binario
anterior a esa referencia no puede reflejar el codigo actual.

No borra ni recompila nada: solo lee fechas y lista. Los build dirs que no
existen se saltan con [SKIP].

Codigos de salida: 0 si todos los binarios son posteriores a la referencia, 1
si queda alguno obsoleto y 2 si no se puede auditar (falta Source/ o la raiz).

Uso:
    python scripts/check_build_freshness.py
    python scripts/check_build_freshness.py --source-dir Tests/fixtures
    python scripts/check_build_freshness.py --build-dirs build_j106 build_supersix
"""
import argparse
import os
import sys
import time

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

DEFAULT_BUILD_DIRS = (
    "build",
    "build-ci",
    "build_j6",
    "build_verify",
    "build_supersix",
    "build_j106",
)
DEFAULT_EXTENSIONS = (".exe", ".dll")


def newest_source(source_dir):
    """(ruta, mtime) del fichero mas reciente bajo source_dir."""
    newest_path = None
    newest_mtime = None

    for dirpath, dirnames, filenames in os.walk(source_dir):
        dirnames[:] = sorted(dirnames)
        for name in filenames:
            full = os.path.join(dirpath, name)
            try:
                mtime = os.stat(full).st_mtime
            except OSError:
                continue
            if newest_mtime is None or mtime > newest_mtime:
                newest_path = full
                newest_mtime = mtime

    return newest_path, newest_mtime


def binaries_in(build_dir, extensions):
    """[(ruta, mtime)] de los binarios con esas extensiones bajo build_dir."""
    found = []

    for dirpath, dirnames, filenames in os.walk(build_dir):
        for name in filenames:
            extension = os.path.splitext(name)[1].lower()
            if extension not in extensions:
                continue
            full = os.path.join(dirpath, name)
            try:
                mtime = os.stat(full).st_mtime
            except OSError:
                continue
            found.append((full, mtime))

    return found


def format_time(epoch):
    return time.strftime("%Y-%m-%d %H:%M:%S", time.localtime(epoch))


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--root", default=REPO,
                        help="raiz del repositorio (por defecto, la del script)")
    parser.add_argument("--build-dirs", nargs="+", default=list(DEFAULT_BUILD_DIRS),
                        help="build dirs a auditar, relativos a la raiz")
    parser.add_argument("--source-dir", default="Source",
                        help="directorio de referencia (por defecto Source)")
    parser.add_argument("--extensions", nargs="+", default=list(DEFAULT_EXTENSIONS),
                        help="extensiones consideradas binarios (.exe .dll)")
    args = parser.parse_args()

    root = os.path.abspath(args.root)
    if not os.path.isdir(root):
        print("[ERROR] No existe la raiz del repositorio: %s" % root)
        return 2

    source_dir = args.source_dir
    if not os.path.isabs(source_dir):
        source_dir = os.path.join(root, source_dir)

    if not os.path.isdir(source_dir):
        print("[ERROR] No existe el directorio de referencia: %s" % source_dir)
        print("        Sin fuentes no hay fecha contra la que comparar los binarios.")
        return 2

    newest_path, cutoff = newest_source(source_dir)
    if newest_path is None:
        print("[ERROR] No hay ficheros en %s; no hay referencia de frescura." % source_dir)
        return 2

    extensions = {extension if extension.startswith(".")
                  else "." + extension
                  for extension in (ext.lower() for ext in args.extensions)}

    print("============================================================")
    print("AUDITORIA DE BUILD DIRS OBSOLETOS")
    print("Referencia: %s (%s)" % (os.path.relpath(newest_path, root), format_time(cutoff)))
    print("Solo lectura: no se borra ni se recompila nada.")
    print("============================================================")

    total_binaries = 0
    total_stale = 0
    checked_dirs = 0

    for name in args.build_dirs:
        build_dir = name if os.path.isabs(name) else os.path.join(root, name)
        if not os.path.isdir(build_dir):
            print("[SKIP] %s : no existe (nada que auditar)" % name)
            continue

        checked_dirs += 1
        found = binaries_in(build_dir, extensions)

        if not found:
            print("[OK]   %s : sin binarios (%s)" % (name, ", ".join(sorted(extensions))))
            continue

        stale = sorted((item for item in found if item[1] < cutoff), key=lambda item: item[1])
        total_binaries += len(found)
        total_stale += len(stale)

        if not stale:
            print("[OK]   %s : %d binarios, todos posteriores a la referencia"
                  % (name, len(found)))
            continue

        print("[STALE] %s : %d de %d binarios anteriores a la referencia"
              % (name, len(stale), len(found)))
        for full, mtime in stale:
            print("         %s  (modificado %s)"
                  % (os.path.relpath(full, root), format_time(mtime)))

    print()
    print("============================================================")
    print("Binarios revisados: %d en %d build dirs." % (total_binaries, checked_dirs))

    if total_stale > 0:
        print("[FAILURE] %d binarios anteriores a %s%s; reconstruye el build dir afectado."
              % (total_stale, args.source_dir, os.sep))
        print("          No se ha borrado nada.")
        return 1

    print("[SUCCESS] Ningun binario anterior a %s%s." % (args.source_dir, os.sep))
    return 0


if __name__ == "__main__":
    sys.exit(main())
