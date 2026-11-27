"""Checks the strict fixture mode (`JUNO_REQUIRE_FIXTURES=1`).

A clean checkout without `Tests/fixtures` must not come out green. The strict
mode turns the authorised skip into a failure, so the suite has to report the
missing file instead of skipping the bench.

Three runs of `JunoUnitTests` against temporary repo roots:

  1. No `Tests/fixtures`, lenient (`JUNO_ALLOW_MISSING_FIXTURES=1`): the
     benches skip with `SKIP ...`.
  2. No `Tests/fixtures`, strict (`JUNO_REQUIRE_FIXTURES=1` plus the lenient
     flag): the missing required files are reported as failed tests naming
     `JUNO_REQUIRE_FIXTURES`.
  3. All fixtures present except `Tests/fixtures/Juno6.csv`, strict: every
     missing-file failure names that file, so the gate does not depend on
     the whole directory being absent.

The present-file branch is covered by `FixturePolicyTests`; running a whole
real checkout here would depend on the local checkout and would duplicate
that check.

The no-fixture roots keep the files the suite reads from the repo, except
`Tests/fixtures`; the third root copies them and removes only `Juno6.csv`. The
suite has other pre-existing failures (the 106 corpus, the
untracked manifest, git checks that need a repository), so the script filters
the lines about fixtures instead of expecting a zero exit code.

Usage:
    python scripts/check_strict_fixtures.py [path/to/JunoUnitTests.exe]
"""
import os
import shutil
import subprocess
import sys
import tempfile

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DEFAULT_EXE = os.path.join(REPO, "build_j106", "JunoUnitTests_artefacts",
                           "Release", "JunoUnitTests.exe")

FINISHED = "--- JUNO UNIT TESTS FINISHED ---"
MISSING = "falta el fichero requerido"
STRICT = "JUNO_REQUIRE_FIXTURES"
LENIENT = "JUNO_ALLOW_MISSING_FIXTURES"
PARTIAL_FIXTURE = "Tests/fixtures/Juno6.csv"


def output(r):
    return r.stdout + r.stderr


def run(exe, env):
    e = os.environ.copy()
    for name in ("JUNO_REPO_ROOT", LENIENT, STRICT):
        e.pop(name, None)
    e.update(env)
    return subprocess.run([exe], capture_output=True, text=True, env=e, cwd=REPO)


def failure_lines(r):
    return [line for line in output(r).splitlines() if line.startswith("!!!")]


def build_fake_root(dst, omit_fixture=None):
    """Repo root with everything the suite reads, optionally without one fixture.

    Without `omit_fixture` the root has no `Tests/fixtures` at all. With it,
    all fixtures and the root-level bank are copied first, then only that
    relative path is removed.
    """
    with open(os.path.join(dst, ".repo-root"), "w", encoding="utf-8") as f:
        f.write("marcador de raiz para check_strict_fixtures.py\n")

    shutil.copy2(os.path.join(REPO, "CMakeLists.txt"),
                 os.path.join(dst, "CMakeLists.txt"))
    shutil.copytree(os.path.join(REPO, "Tests", "baseline"),
                    os.path.join(dst, "Tests", "baseline"))

    if omit_fixture is None:
        return

    shutil.copytree(os.path.join(REPO, "Tests", "fixtures"),
                    os.path.join(dst, "Tests", "fixtures"))
    shutil.copy2(os.path.join(REPO, "J106_Factory_Bank.csv"),
                 os.path.join(dst, "J106_Factory_Bank.csv"))
    os.remove(os.path.join(dst, omit_fixture))


def scenario_lenient_skips(exe, root):
    r = run(exe, {"JUNO_REPO_ROOT": root, LENIENT: "1"})
    out = output(r)
    # The policy tests also print messages with "falta el fichero requerido"; the
    # marker of the strict mode is what has to be absent here.
    ok = (FINISHED in out
          and "SKIP " in out
          and LENIENT + "=1" in out
          and not any("no permite omitir" in line for line in failure_lines(r)))
    print("scenario 1 (lenient, no fixtures):", "PASS" if ok else "FAIL")
    if not ok:
        print(out[-1200:])
    return ok


def scenario_strict_fails(exe, root):
    r = run(exe, {"JUNO_REPO_ROOT": root, LENIENT: "1", STRICT: "1"})
    out = output(r)
    missing = [line for line in failure_lines(r) if MISSING in line]
    ok = (FINISHED in out
          and len(missing) > 0
          and any(STRICT in line for line in missing))
    print("scenario 2 (strict, no fixtures):", "PASS" if ok else "FAIL",
          "(%d ficheros requeridos que fallan)" % len(missing))
    if not ok:
        print(out[-1200:])
    return ok


def scenario_strict_names_missing_fixture(exe, root):
    r = run(exe, {"JUNO_REPO_ROOT": root, STRICT: "1"})
    out = output(r)
    missing = [line for line in failure_lines(r) if MISSING in line]
    ok = (FINISHED in out
          and len(missing) > 0
          and all(PARTIAL_FIXTURE in line for line in missing)
          and any(STRICT in line for line in missing))
    print("scenario 3 (strict, one missing fixture):", "PASS" if ok else "FAIL",
          "(%d fallos de fichero, todos de %s)" % (len(missing), PARTIAL_FIXTURE))
    if not ok:
        print(out[-1200:])
    return ok


def main():
    exe = sys.argv[1] if len(sys.argv) > 1 else DEFAULT_EXE
    if not os.path.isfile(exe):
        print("binary not found:", exe)
        print("build it first: cmake --build build_j106 --config Release --target JunoUnitTests")
        return 2

    with tempfile.TemporaryDirectory() as tmp:
        root = os.path.join(tmp, "repo")
        os.makedirs(root)
        build_fake_root(root)

        partial_root = os.path.join(tmp, "repo_one_missing")
        os.makedirs(partial_root)
        build_fake_root(partial_root, omit_fixture=PARTIAL_FIXTURE)

        results = [
            scenario_lenient_skips(exe, root),
            scenario_strict_fails(exe, root),
            scenario_strict_names_missing_fixture(exe, partial_root),
        ]

    print()
    print("ALL PASS" if all(results) else "SOME FAILED")
    return 0 if all(results) else 1


if __name__ == "__main__":
    sys.exit(main())
