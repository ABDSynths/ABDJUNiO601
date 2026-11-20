"""Automated checks for the optional local Juno-6 bank (Juno6LocalPatchBenchTests).

Without JUNO6_PATCHES_PATH the script prints a SKIP notice and exits 0, so
normal test runs and ctest do not need a local bank. That skip is the "no file"
case; with the variable present the script runs the three scenarios below, each
in its own process:

  1. Wrong size -> the bank rejects the dump.
  2. Valid 28 000-byte bank -> the bank writes the temporary baseline with the
     rows of that same pass, compares its 100 patches and requires 100 distinct
     fingerprints.
  3. Fake dump (all zeros) -> passes size and shape, but the 100 fingerprints
     are identical, so the bank fails.

Record shape and the sustain/release swap of the source struct (fields 31/30)
are covered by J6LocalDumpShapeTests, which runs without a dump, so this script
does not reassert them: it stays on the dump size, the 100 distinct
fingerprints and the two failure paths (wrong size and fake dump). The dump and
the baseline live in a temporary directory and are never committed (both are
gitignored anyway).

Usage:
    python scripts/test_local_bank.py [path/to/JunoUnitTests.exe]
"""
import os
import struct
import subprocess
import sys
import tempfile

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DEFAULT_EXE = os.path.join(REPO, "build_supersix", "JunoUnitTests_artefacts",
                           "Release", "JunoUnitTests.exe")

# One record: 8 bytes of header, then 34 doubles (offset 8, 280 bytes).
FIELD_COUNT = 34
RECORD_COUNT = 100


def valid_record(i):
    """A record the bank accepts: valid and varied, nothing more.

    Shape validation and the sustain/release swap are already pinned by
    J6LocalDumpShapeTests, so this only needs values inside the domains and
    enough variation in the fields the fingerprint sees (VCF, envelope, PWM
    mode, chorus) for the 100 renders to differ, the way a real bank does.
    """
    v = [0.0] * FIELD_COUNT
    v[3] = 0.5 + (i % 5) * 0.05        # volume
    v[4] = 2.0                         # octava
    v[9] = (i % 10) / 10.0             # lfoRate
    v[10] = (i % 4) / 4.0              # lfoDelay
    v[11] = float(i % 2)               # lfoMode
    v[12] = (i % 7) / 7.0              # dcoLfo
    v[13] = (i % 6) / 6.0              # dcoPwm
    v[14] = float([-1, 0, 1][i % 3])   # pwmMode
    v[15] = float(i % 2)               # pulse
    v[16] = 1.0                        # saw
    v[17] = float((i // 3) % 2)        # subEnabled
    v[18] = (i % 5) / 5.0              # sub
    v[19] = (i % 3) / 3.0              # noise
    v[20] = (i % 4) / 4.0              # hpf
    v[21] = 0.05 + i * 0.009           # vcfFreq
    v[22] = (i % 7) / 7.0              # vcfRes
    v[23] = 0.0                        # vcfPolarity
    v[24] = (i % 5) / 5.0              # vcfEnv
    v[25] = (i % 3) / 3.0              # vcfLfo
    v[26] = (i % 4) / 4.0              # vcfKey
    v[27] = float((i // 4) % 2)        # vcaMode
    v[28] = 0.01 + (i % 6) * 0.05      # attack
    v[29] = 0.2 + (i % 4) * 0.1        # decay
    v[30] = 0.1 + (i % 4) * 0.2        # release (swap: va antes que sustain)
    v[31] = 0.2 + (i % 5) * 0.15       # sustain (swap)
    v[32] = float(i % 2)               # coro I
    v[33] = float((i // 2) % 2)        # coro II
    return v


def write_dump(path, records):
    with open(path, "wb") as f:
        for v in records:
            f.write(b"\x00" * 8)
            f.write(struct.pack("<34d", *v))


def run_case(exe, name, env, ok_when, *markers):
    """Runs the bench once and checks its exit code and output markers.

    `ok_when` is the exit status the case expects: False for the dumps the bank
    has to reject. A failing case prints its own tail, so a red ctest entry says
    which gate broke without opening the log.
    """
    e = os.environ.copy()
    # Start from a clean slate for the two variables we control.
    e.pop("JUNO6_PATCHES_PATH", None)
    e.pop("JUNO6_PATCHES_BASELINE", None)
    e.update(env)

    r = subprocess.run([exe, "--only=Juno6LocalPatchBench"],
                       capture_output=True, text=True, env=e)
    out = r.stdout + r.stderr
    ok = (r.returncode == 0) == ok_when and all(m in out for m in markers)

    print(name + ":", "PASS" if ok else "FAIL")
    if not ok:
        print(out[-800:])
    return ok


def main():
    # The local bank is optional: without a dump there is nothing to exercise,
    # and normal test runs must still succeed. Keep this before the binary
    # check so a clean checkout can run the test without building it.
    if not os.environ.get("JUNO6_PATCHES_PATH"):
        print("SKIP: JUNO6_PATCHES_PATH is not set; local Juno-6 bank not exercised.")
        print("      Set it to a 28,000-byte juno6.patches dump to run the scenarios.")
        return 0

    exe = os.path.abspath(sys.argv[1] if len(sys.argv) > 1 else DEFAULT_EXE)
    if not os.path.isfile(exe):
        print("binary not found:", exe)
        print("build it first: cmake --build build_supersix --config Release --target JunoUnitTests")
        return 2

    with tempfile.TemporaryDirectory() as tmp:
        bad = os.path.join(tmp, "bad.patches")
        with open(bad, "wb") as f:
            f.write(b"\x00" * 100)

        valid = os.path.join(tmp, "juno6.patches")
        write_dump(valid, [valid_record(i) for i in range(RECORD_COUNT)])

        fake = os.path.join(tmp, "fake.patches")
        write_dump(fake, [[0.0] * FIELD_COUNT for _ in range(RECORD_COUNT)])

        # One process per case and one temp baseline for the valid bank: the
        # bench writes it with what it emits and compares it in the same pass.
        results = [
            run_case(exe, "scenario 1 (wrong size)", {"JUNO6_PATCHES_PATH": bad},
                     False, "debe medir"),
            run_case(exe, "scenario 2 (valid)",
                     {"JUNO6_PATCHES_PATH": valid,
                      "JUNO6_PATCHES_BASELINE": os.path.join(tmp, "juno6_patches_baseline.csv")},
                     True, "Comparados 100 patches", "Huellas distintas: 100/100"),
            run_case(exe, "scenario 3 (fake dump)", {"JUNO6_PATCHES_PATH": fake},
                     False, "no puede repetir huellas"),
        ]

    print()
    print("ALL PASS" if all(results) else "SOME FAILED")
    return 0 if all(results) else 1


if __name__ == "__main__":
    sys.exit(main())
