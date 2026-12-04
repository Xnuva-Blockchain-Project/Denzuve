#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""One isolated native and functional campaign. Not a production release gate."""
import argparse
import csv
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import time
import xml.etree.ElementTree as ET

ROOT = Path(__file__).resolve().parents[3]
PINS = {
    "xnuva_shared_randomx_foundation": "RANDOMX",
    "denzuve_shared_mining": "MINING",
    "denzuve_shared_resilience": "RESILIENCE",
    "denzuve_quantumshield_reference": "QUANTUMSHIELD_REFERENCE",
    "dzuv_transition": "POW_TRANSITION",
    "dzuv_retarget": "RETARGET",
    "dzuv_target_work": "TARGET_WORK",
    "dzuv_amount": "AMOUNT",
    "dzuv_fee_ratio": "FEE_RATIO",
    "dzuv_ancestry": "ANCESTRY",
    "dzuv_tx_structure": "TX_STRUCTURE",
    "dzuv_merkle": "MERKLE",
}
LOCALISATION = "e78d15a0db30585363ff8e4363e07c20d72c1c45"
REQUIRED = {"pow_tests", "amount_tests", "arith_uint256_tests", "feefrac_tests",
            "chain_tests", "skiplist_tests", "merkle_tests", "transaction_tests",
            "native_cpu_mining_tests", "native_mainnet_mining_gate_tests", "test_bitcoin-qt",
            "profundus_adapter_tests", "profundus_wallet_recovery_tests",
            "profundus_native_wallet_tests", "headers_sync_chainwork_tests", "miner_tests"}

def capture(args, cwd=ROOT):
    return subprocess.check_output(args, cwd=cwd, text=True).strip()

def digest(path):
    h = hashlib.sha256()
    with path.open("rb") as f:
        for chunk in iter(lambda: f.read(1024 * 1024), b""):
            h.update(chunk)
    return h.hexdigest()

def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--expected-commit", required=True)
    p.add_argument("--output", required=True, type=Path)
    p.add_argument("--jobs", required=True, type=int, help="operator-approved build parallelism")
    p.add_argument("--test-jobs", type=int, default=1, help="native tests; default serial to bound RandomX RAM")
    p.add_argument("--functional-jobs", type=int, default=1)
    p.add_argument("--openssl-root", type=Path, help="optional reviewed OpenSSL installation")
    p.add_argument("--confirm-isolated", action="store_true", required=True)
    a = p.parse_args()
    if os.geteuid() == 0:
        p.error("run unprivileged, never as the live service owner")
    if not re.fullmatch(r"[0-9a-f]{40}", a.expected_commit) or min(a.jobs,a.test_jobs,a.functional_jobs) < 1:
        p.error("exact source commit and positive job counts required")
    out = a.output.resolve()
    if out == ROOT or ROOT in out.parents or out in ROOT.parents:
        p.error("use a new evidence directory outside the checkout")
    if capture(["git","rev-parse","HEAD"]) != a.expected_commit:
        p.error("wrong source revision")
    if capture(["git","status","--porcelain","--untracked-files=all"]):
        p.error("source checkout must be clean")
    os.umask(0o077)
    out.mkdir(mode=0o700, parents=True, exist_ok=False)
    build = out/"core-build"
    home = out/"home"
    tmp = out/"tmp"
    for path in (home,tmp):
        path.mkdir(mode=0o700)
    env = dict(os.environ, PYTHONDONTWRITEBYTECODE="1", QT_QPA_PLATFORM="offscreen",
               HOME=str(home), TMPDIR=str(tmp), XDG_CONFIG_HOME=str(home/"config"),
               XDG_DATA_HOME=str(home/"data"), XDG_CACHE_HOME=str(home/"cache"))
    # Never inherit explicit test executable overrides.
    for key in ("BITCOIND","BITCOINCLI","BITCOINQT","BITCOINUTIL","BITCOINWALLET","BITCOINTX"):
        env.pop(key,None)
    report = {"campaign":"denzuve_integrated_core","source_commit":a.expected_commit,
              "status":"FAILED","production_release_eligible":False,
              "network_tests":"NOT_RUN","production_gates_passed":[],"steps":{}}
    def run(name, args):
        print("=== "+name+" ===", flush=True)
        print("Log:", out/(name+".log"), flush=True)
        start=time.monotonic()
        with (out/(name+".log")).open("x") as log:
            code=subprocess.run([str(x) for x in args],cwd=ROOT,env=env,
                                stdout=log,stderr=subprocess.STDOUT).returncode
        report["steps"][name]={"exit":code,"seconds":round(time.monotonic()-start,2)}
        return code
    def require(name,args):
        if run(name,args):
            raise RuntimeError(name+" failed; see evidence log")
    def clean_localisation():
        loc=ROOT/"modules/localisation"
        if capture(["git","rev-parse","HEAD"],loc)!=LOCALISATION:
            raise RuntimeError("incorrect localisation revision")
        if capture(["git","status","--porcelain","--untracked-files=all"],loc):
            raise RuntimeError("localisation source tree dirty")
    try:
        require("localisation-init",["git","submodule","update","--init","modules/localisation"])
        clean_localisation()
        for name,cmd in (("compiler",["c++","--version"]),("cmake",["cmake","--version"]),
                         ("python",[sys.executable,"--version"]),("openssl",["openssl","version","-a"]),
                         ("os",["uname","-a"])):
            require(name,cmd)
        require("identity",["cmake","-P",ROOT/"programme/qualification/denzuve-profundus/identity_contract.cmake"])
        options=["-DCMAKE_BUILD_TYPE=Release","-DXNUVA_ENABLE_RANDOMX=ON",
                 "-DDENZUVE_NATIVE_CPU_MINING=ON","-DDENZUVE_ENABLE_QUANTUMSHIELD=ON",
                 "-DENABLE_IPC=OFF","-DENABLE_WALLET=ON",
                 "-DBUILD_TESTS=ON","-DBUILD_GUI=ON","-DBUILD_GUI_TESTS=ON","-DXNUVA_SHARED_LOCALISATION=ON",
                 "-DBUILD_BITCOIN_BIN=ON","-DBUILD_DAEMON=ON","-DBUILD_CLI=ON","-DBUILD_TX=ON",
                 "-DBUILD_UTIL=ON","-DBUILD_WALLET_TOOL=ON","-DXNUVA_LEGACY_ARCHIVE_NAMES=OFF",
                 "-DINSTALL_MAN=OFF","-DWITH_CCACHE=OFF"]
        if a.openssl_root:
            options.append("-DOPENSSL_ROOT_DIR="+str(a.openssl_root.resolve(strict=True)))
        report["configure_options"]=options
        require("configure",["cmake","-S",ROOT/"denzuve-core","-B",build,*options])
        require("production-preflight",[sys.executable,"-B",ROOT/"programme/qualification/denzuve-profundus/production_preflight.py",build])
        cache = {}
        for line in (build / "CMakeCache.txt").read_text().splitlines():
            if line.startswith(("//", "#")) or "=" not in line:
                continue
            key_type, value = line.split("=", 1)
            cache[key_type.split(":", 1)[0]] = value
        required_on = ["XNUVA_ENABLE_RANDOMX","DENZUVE_NATIVE_CPU_MINING","DENZUVE_ENABLE_QUANTUMSHIELD","BUILD_GUI","BUILD_GUI_TESTS","BUILD_TESTS","ENABLE_WALLET","XNUVA_SHARED_LOCALISATION"]
        bad = {key: cache.get(key) for key in required_on if cache.get(key) != "ON"}
        for key in ("ENABLE_IPC", "PROFUNDUS_TEST_QUEUED_IMPORT_FAULT"):
            if key in cache and cache[key] not in ("OFF", "FALSE", "0"):
                bad[key] = cache[key]
        report["configured_feature_preflight"] = {
            "required": {key: cache.get(key) for key in required_on},
            "unexpected": bad,
            "pass": not bool(bad),
        }
        if bad:
            raise RuntimeError("Production feature configuration mismatch: " + str(bad))
        pin_text=(ROOT/"denzuve-core/cmake/XnuvaModulePins.cmake").read_text()
        pins=dict(re.findall(r'^set\(XNUVA_([A-Z_]+)_REVISION "([0-9a-f]{40})"\)$',pin_text,re.M))
        report["configured_native_pins"]={}
        for folder,key in PINS.items():
            actual=capture(["git","rev-parse","HEAD"],build/"_deps"/(folder+"-src"))
            if actual!=pins.get(key):
                raise RuntimeError("dependency mismatch: "+folder)
            report["configured_native_pins"][key]=actual
        # Build the configured default target once, including registered test executables.
        require("core-build",["cmake","--build",build,"--parallel",str(a.jobs)])
        clean_localisation()
        report["operator_identity"]={"binaries":[]}
        for name in ("denzuve","denzuved","denzuve-cli","denzuve-qt","denzuve-wallet","denzuve-tx","denzuve-util"):
            binary=build/"bin"/name
            if not binary.is_file() or not os.access(binary,os.X_OK):
                raise RuntimeError("missing operator binary: "+name)
            report["operator_identity"]["binaries"].append({"name":name,"sha256":digest(binary)})
        require("daemon-version",[build/"bin/denzuved","--version"])
        if "0.9.0-profundus-dev" not in (out/"daemon-version.log").read_text():
            raise RuntimeError("unexpected release identity")
        packaging=out/"packaging"
        packaging.mkdir()
        packaging_ok=True
        for name,cmd in (
            ("config-reference",[sys.executable,"-B",ROOT/"denzuve-core/contrib/devtools/generate-config-reference.py","--daemon",build/"bin/denzuved","--output",packaging/"denzuve.conf.example"]),
            ("manual-reference",[sys.executable,"-B",ROOT/"denzuve-core/contrib/devtools/generate-manuals.py","--manifest",ROOT/"denzuve-core/localisation/identity/denzuve.json","--bin-dir",build/"bin","--output-dir",packaging/"manuals"]),
            ("desktop-install",["cmake","--install",build,"--prefix",packaging/"install","--component","bitcoin-qt"]),
        ):
            packaging_ok=(run(name,cmd)==0) and packaging_ok
        desktop=packaging/"install/share/applications/denzuve.desktop"
        icon=packaging/"install/share/pixmaps/denzuve.png"
        packaging_ok=(packaging_ok and len(list((packaging/"manuals").glob("*.1")))==7
                      and os.access(packaging/"install/bin/denzuve-qt",os.X_OK)
                      and desktop.is_file() and icon.is_file()
                      and "Exec=denzuve-qt" in desktop.read_text().splitlines())
        report["packaging_pass"]=packaging_ok
        inventory=json.loads(capture(["ctest","--test-dir",str(build),"--show-only=json-v1"]))
        (out/"ctest-inventory.json").write_text(json.dumps(inventory,indent=2)+"\n")
        names=[t["name"] for t in inventory["tests"]]
        if not REQUIRED.issubset(names) or len(names)!=len(set(names)):
            raise RuntimeError("missing or duplicate mandatory native tests")
        native_code=run("native-tests",["ctest","--test-dir",build,"--parallel",str(a.test_jobs),
                        "--verbose","--output-on-failure","--no-tests=error","--output-junit",out/"native-results.xml"])
        cases=ET.parse(out/"native-results.xml").getroot().iter("testcase")
        results={case.attrib["name"]:("SKIP" if case.find("skipped") is not None else
                 "FAIL" if case.find("failure") is not None or case.find("error") is not None else "PASS")
                 for case in cases}
        report["native_results"]=results
        diagnostics_ok=True
        for name in ("xnuva-randomx-selftest","xnuva-randomx-wrong-seed-test"):
            candidates=[x for x in build.rglob(name) if x.is_file() and os.access(x,os.X_OK)]
            if len(candidates)!=1:
                raise RuntimeError("missing or ambiguous diagnostic: "+name)
            diagnostics_ok = (run(name,[candidates[0]])==0) and diagnostics_ok
        functional_code=run("functional-tests",[sys.executable,"-B",build/"test/functional/test_runner.py",
                    "--extended","--jobs="+str(a.functional_jobs),"--tmpdirprefix="+str(tmp),
                    "--resultsfile="+str(out/"functional-results.csv")])
        with (out/"functional-results.csv").open(newline="") as f:
            rows=list(csv.DictReader(f))
        report["functional_results"]=rows
        functional_ok=(len(rows)>1 and rows[-1]["test"]=="ALL" and
                       all(r["status"]=="Passed" for r in rows))
        clean_localisation()
        if capture(["git","status","--porcelain","--untracked-files=all"]):
            raise RuntimeError("source checkout changed during campaign")
        if (native_code or set(results)!=set(names) or any(v!="PASS" for v in results.values())
                or not diagnostics_ok or functional_code or not functional_ok or not packaging_ok):
            raise RuntimeError("one or more tests failed, skipped or lacked evidence; review before release")
        report["status"]="OFFLINE_NATIVE_FUNCTIONAL_PASSED"
    except Exception as exc:
        report["error"]=str(exc)
    finally:
        (out/"summary.json").write_text(json.dumps(report,indent=2,sort_keys=True)+"\n")
        print("Evidence:",out/"summary.json",flush=True)
    return 0 if report["status"]=="OFFLINE_NATIVE_FUNCTIONAL_PASSED" else 1

if __name__=="__main__":
    sys.exit(main())
