#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Fail-fast configured candidate checks; no build or live network changes."""
import argparse
import json
from pathlib import Path
import re
import subprocess

from run_t620 import LOCALISATION, PINS, ROOT

REQUIRED_ON = (
    "XNUVA_ENABLE_RANDOMX", "DENZUVE_NATIVE_CPU_MINING",
    "DENZUVE_ENABLE_QUANTUMSHIELD", "ENABLE_WALLET",
    "BUILD_DAEMON", "BUILD_CLI", "BUILD_WALLET_TOOL", "BUILD_GUI",
    "BUILD_TESTS", "BUILD_GUI_TESTS", "XNUVA_SHARED_LOCALISATION",
)
REQUIRED_OFF = ("ENABLE_IPC", "XNUVA_LEGACY_ARCHIVE_NAMES")

def revision(path):
    return subprocess.check_output(
        ["git", "-C", str(path), "rev-parse", "HEAD"], text=True
    ).strip()

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("build", type=Path)
    args = parser.parse_args()
    cache = {}
    for line in (args.build / "CMakeCache.txt").read_text().splitlines():
        if not line.startswith(("//", "#")) and "=" in line:
            key, value = line.split("=", 1)
            cache[key.split(":", 1)[0]] = value
    expected = dict.fromkeys(REQUIRED_ON, "ON")
    expected.update(dict.fromkeys(REQUIRED_OFF, "OFF"))
    expected["CMAKE_BUILD_TYPE"] = "Release"
    bad = {key: cache.get(key) for key, value in expected.items()
           if cache.get(key) != value}
    if cache.get("PROFUNDUS_TEST_QUEUED_IMPORT_FAULT", "OFF") not in ("OFF", "FALSE", "0"):
        bad["PROFUNDUS_TEST_QUEUED_IMPORT_FAULT"] = cache["PROFUNDUS_TEST_QUEUED_IMPORT_FAULT"]
    if bad:
        raise SystemExit("Candidate feature mismatch: " + json.dumps(bad, sort_keys=True))
    pin_text = (ROOT / "denzuve-core/cmake/XnuvaModulePins.cmake").read_text()
    pins = dict(re.findall(r'^set\(XNUVA_([A-Z_]+)_REVISION "([0-9a-f]{40})"\)$', pin_text, re.M))
    verified = {}
    for folder, key in PINS.items():
        actual = revision(args.build / "_deps" / (folder + "-src"))
        if actual != pins.get(key):
            raise SystemExit("Dependency mismatch: " + folder)
        verified[key] = actual
    if revision(ROOT / "modules/localisation") != LOCALISATION:
        raise SystemExit("Localisation dependency mismatch")
    verified["LOCALISATION"] = LOCALISATION
    print(json.dumps({"features": expected, "verified_pins": verified,
                      "result": "PASS", "scope": "configured candidate only"}, indent=2))

if __name__ == "__main__":
    main()
