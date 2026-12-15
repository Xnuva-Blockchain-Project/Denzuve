#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Audit/apply only the already-approved Profundus internal identity cleanup.

Run on a fresh, clean corrective-branch checkout. No build, commit, push,
dependency update or live service operation is performed.
"""
import argparse
from pathlib import Path
import re
import subprocess

ROOT = Path(__file__).resolve().parents[3]
CORE = "denzuve-core/src/"
CM = CORE + "CMakeLists.txt"
WRAPPERS = {
    CORE + "tao/consensus/" + name: "consensus/pow/" + name
    for name in (
        "pow_algorithm.h", "pow_batch_validation.h", "pow_contextual_hash.h",
        "pow_hash_dispatch.h", "pow_seed_tracker.h")
}
WRAPPERS.update({
    CORE + "tao/consensus/" + name: "test/pow/" + name
    for name in ("pow_bridge_experimental.h", "pow_seed_resolver_experimental.h",
                 "pow_transition_policy_experimental.h")
})
WRAPPERS.update({
    CORE + "tao/crypto/randomx.h": "crypto/pow/randomx.h",
    CORE + "tao/crypto/scrypt.h": "crypto/pow/scrypt.h",
    CORE + "tao/subsidy.h": "denzuve/subsidy.h",
})
ALIAS_BLOCKS = {
    CORE + "crypto/pow/randomx.h": """namespace tao { namespace experimental {
using xnuva::pow::RandomXLightHasher;
using xnuva::pow::RandomXFullHasher;
using xnuva::pow::MiningPreparationCancelled;
using xnuva::pow::RandomXHashV2;
using xnuva::pow::RandomXHeaderHashV2;
} }
""",
    CORE + "crypto/pow/scrypt.h": """namespace tao {
using xnuva::pow::SCRYPT_SCRATCHPAD_SIZE;
using xnuva::pow::PBKDF2_SHA256;
using xnuva::pow::Scrypt1024_1_1_256;
}
""",
    CORE + "denzuve/subsidy.h":
        "namespace tao { using denzuve::monetary::GetBlockSubsidy; }\n",
    CORE + "consensus/pow/pow_algorithm.h":
        "namespace taox { namespace consensus = ::xnuva::consensus_pow; }\n",
}
TARGETS = {
    "tao-randomx-wrong-seed-test": "xnuva-randomx-wrong-seed-test",
    "tao-randomx-selftest": "xnuva-randomx-selftest",
    "taox-headerssync-regression": "xnuva-headerssync-regression",
}
CPP_REPLACEMENTS = {
    "tao::experimental": "xnuva::pow",
    "taox::consensus": "xnuva::consensus_pow",
    "toax::test_only": "xnuva::pow_test",
    "tao::Scrypt1024_1_1_256": "xnuva::pow::Scrypt1024_1_1_256",
    "tao::PBKDF2_SHA256": "xnuva::pow::PBKDF2_SHA256",
    "tao::SCRYPT_SCRATCHPAD_SIZE": "xnuva::pow::SCRYPT_SCRATCHPAD_SIZE",
    "tao::GetBlockSubsidy": "denzuve::monetary::GetBlockSubsidy",
}
CODE_SUFFIX = {".c", ".cc", ".cpp", ".h", ".hpp", ".hh", ".ipp", ".mm", ".m"}
BUILD_SUFFIX = {".cmake", ".py", ".sh", ".yml", ".yaml", ".json", ".in"}
SELF = Path(__file__).relative_to(ROOT).as_posix()
PREFIXES = ("denzuve-core/", ".github/", "programme/qualification/")
VENDOR = ("denzuve-core/src/secp256k1/", "denzuve-core/src/leveldb/",
          "denzuve-core/src/univalue/", "denzuve-core/src/crc32c/",
          "denzuve-core/src/minisketch/", "denzuve-core/src/ipc/libmultiprocess/")

def git(*args):
    return subprocess.check_output(["git", "-C", str(ROOT), *args])

def replace_once(text, before, after=""):
    if text.count(before) != 1:
        raise SystemExit("Unexpected source context: " + repr(before))
    return text.replace(before, after, 1)

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--apply", action="store_true",
                        help="write reviewed mechanical replacements")
    args = parser.parse_args()
    if git("status", "--porcelain", "--untracked-files=all"):
        raise SystemExit("Require a clean checkout before auditing")
    names = [p.decode() for p in git("ls-files", "-z").split(b"\0") if p]
    tracked = set(names)
    if not set(WRAPPERS).issubset(tracked):
        raise SystemExit("Expected transitional headers not found; inspect checkout")
    for name, dest in WRAPPERS.items():
        current = (ROOT / name).read_text()
        if current != ("// SPDX-License-Identifier: MIT\n"
                       "// Transitional compatibility during the Profundus identity migration.\n"
                       "#pragma once\n#include <" + dest + ">\n"):
            raise SystemExit("Not a pure compatibility wrapper: " + name)
        if CORE + dest not in tracked:
            raise SystemExit("Canonical destination absent: " + dest)

    proposed = {}
    remaining = []
    for name in names:
        if (name == SELF or not name.startswith(PREFIXES)
                or name.startswith(VENDOR) or name in WRAPPERS):
            continue
        path = ROOT / name
        suffix = path.suffix
        is_cpp = suffix in CODE_SUFFIX
        is_build = suffix in BUILD_SUFFIX or path.name == "CMakeLists.txt"
        if not (is_cpp or is_build) or not path.is_file() or path.is_symlink():
            continue
        try:
            raw = path.read_bytes()
            text = raw.decode("utf-8")
        except UnicodeDecodeError:
            raise SystemExit("Cannot audit tracked source as UTF-8: " + name)
        new = text
        if name in ALIAS_BLOCKS:
            new = replace_once(new,
                "// Transitional source compatibility until all consumers are audited.\n"
                + ALIAS_BLOCKS[name] + "\n")
        if name == CM:
            new = replace_once(new, "  add_library(tao_randomx ALIAS xnuva_randomx_adapter)\n")
            new = replace_once(new, "  if(XNUVA_LEGACY_ARCHIVE_NAMES)\n"
                "    set_target_properties(xnuva_randomx_adapter PROPERTIES OUTPUT_NAME tao_randomx)\n"
                "  endif()\n")
            for old in TARGETS:
                target = TARGETS[old].replace("-", "_")
                new = replace_once(new, "  # Transitional target for existing qualification callers.\n"
                    "  add_custom_target(" + old + ")\n"
                    "  add_dependencies(" + old + " " + target + ")\n")
        if is_cpp:
            for old, dest in WRAPPERS.items():
                rel = old.removeprefix(CORE)
                # Only exact include paths; never rewrite prose or consensus values.
                new = re.sub(r'(?m)^(\s*#\s*include\s*[<"])' + re.escape(rel)
                             + r'([>"])', lambda m: m[1] + dest + m[2], new)
            for old, dest in CPP_REPLACEMENTS.items():
                new = re.sub(r"\b" + re.escape(old) + r"\b", dest, new)
        if is_build:
            for old, dest in TARGETS.items():
                new = re.sub(r"(?<![\w-])" + re.escape(old) + r"(?![\w-])", dest, new)
            new = re.sub(r"\btao_randomx\b", "xnuva_randomx_adapter", new)
        # Preserve external tao::security, historical text, and Aurzola's
        # intentional test-only namespace alias. Flag unrecognised old consumers.
        for i, line in enumerate(new.splitlines(), 1):
            if is_cpp and (re.search(r'^\s*#\s*include.*tao/(?:crypto/|consensus/|subsidy\.h)', line)
                           or re.search(r"\b(?:taox\s*::\s*consensus|tao\s*::\s*experimental|toax\s*::\s*test_only)\b", line)
                           or re.search(r"\busing\s+namespace\s+tao\b", line)
                           or re.search(r"\btao\s*::\s*(?!security\b)[A-Za-z_]\w*", line)):
                remaining.append(f"{name}:{i}: {line.strip()}")
            if is_build and re.search(r"\btao_randomx\b|tao-randomx-|taox-headerssync-regression", line):
                remaining.append(f"{name}:{i}: {line.strip()}")
        if new != text:
            proposed[name] = new.encode("utf-8")
    if remaining:
        print("\n".join(remaining))
        raise SystemExit("Unresolved legacy consumers; no files changed")
    print("Mechanical updates:", len(proposed))
    for name in sorted(proposed):
        print("UPDATE", name)
    for name in sorted(WRAPPERS):
        print("REMOVE", name)
    if not args.apply:
        print("AUDIT PASS: proposed cleanup only; use --apply on clean checkout")
        return
    for name, data in proposed.items():
        (ROOT / name).write_bytes(data)
    for name in WRAPPERS:
        (ROOT / name).unlink()
    subprocess.run(["git", "-C", str(ROOT), "diff", "--check"], check=True)
    print("CLEANUP APPLIED: review git diff before commit; compilation still required")

if __name__ == "__main__":
    main()
