#!/usr/bin/env python3
"""Fail Linux QA packaging on ELF ABI requirements above the chosen baseline."""
import argparse
import pathlib
import re
import subprocess
import sys

BASELINE = {
    "GLIBC": (2, 39),
    "GLIBCXX": (3, 4, 32),
    "CXXABI": (1, 3, 14),
}

def check(path):
    path = pathlib.Path(path)
    with path.open("rb") as stream:
        header = stream.read(20)
    if (len(header) < 20 or header[:4] != b"\x7fELF" or
            header[4:6] != b"\x02\x01" or int.from_bytes(header[18:20], "little") != 62):
        raise ValueError("expected ELF64 little-endian x86-64")
    result = subprocess.run(["readelf", "--wide", "--version-info", str(path.resolve())],
                            check=True, text=True, capture_output=True)
    _, sep, needs = result.stdout.partition("Version needs section")
    if not sep:
        raise ValueError("no ELF version needs section")
    names = re.findall(r"\bName:\s+(\S+)", needs)
    required = {k: [] for k in BASELINE}
    errors = []
    for name in names:
        prefix, _, suffix = name.partition("_")
        if prefix not in BASELINE:
            continue
        if not re.fullmatch(r"[0-9]+(?:\.[0-9]+)+", suffix):
            errors.append(f"unreviewed version tag {name}")
            continue
        value = tuple(map(int, suffix.split(".")))
        required[prefix].append(value)
        if value > BASELINE[prefix]:
            errors.append(f"{name} exceeds {prefix}_{'.'.join(map(str, BASELINE[prefix]))}")
    if not required["GLIBC"]:
        errors.append("no numeric GLIBC requirement found")
    maxima = ["%s_%s" % (name, ".".join(map(str, max(values))))
              for name, values in required.items() if values]
    print(f"{path}: {', '.join(maxima)}")
    for error in sorted(set(errors)):
        print(f"  ERROR: {error}", file=sys.stderr)
    return not errors

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("binaries", nargs="+", type=pathlib.Path)
    args = parser.parse_args()
    success = True
    for path in args.binaries:
        try:
            success = check(path) and success
        except (OSError, ValueError, subprocess.CalledProcessError) as exc:
            print(f"{path}: ERROR: {exc}", file=sys.stderr)
            success = False
    return 0 if success else 1

if __name__ == "__main__":
    raise SystemExit(main())
