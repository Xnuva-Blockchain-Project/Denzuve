# Denzuve Profundus — current qualification correction, 4 December 2026

The dated preparation record below is retained as historical evidence, not current configuration. Approved production build includes native mining, RandomX and Quantum Shield. Mainnet RandomX and Quantum Shield activation is scheduled at height 6000; RandomX epoch 2048. Preserve existing chain history, monetary policy and wallet data. The previous corrective object compilation passed at 0a147699c62791b0a8d8c3cb1286246b81f51f9d; subsequent rebranding requires a fresh configuration/build. The active source directory is now `denzuve-core`, with neutral XNUVA library and executable targets and Denzuve public executable identity. Never overwrite production data or interrupt Aurzola. Run a single isolated T620 campaign against a reviewed exact source commit, with mining and Quantum Shield enabled, then establish live network, wallet, treasury, restart and sustained-operation evidence before release approval.

---

# Denzuve Profundus — T620 qualification handover

Status: preparation only, 3 December 2026. Owner direction: reuse applicable Aurzola evidence and run one comprehensive Denzuve campaign on T620 after the integrated build and implementation gates are ready. Do not interrupt the current Aurzola campaign.

## Candidate and evidence

Integrated source at preparation: 2d0c078f9b18bcfb89ab7c1b77cd431be3471047
Branch: development/denzuve-profundus-d7-integrated
Integrated workflow: https://github.com/Xnuva-Blockchain-Project/Denzuve/actions/runs/47091313625
Independent commonality workflow: https://github.com/Xnuva-Blockchain-Project/Denzuve/actions/runs/47090207974

Passed evidence as observed at preparation:
- Core and RandomX: 47087703855.
- Isolated mining/resilience: 47087770621.
- Native CPU mining compilation only: 47088332203.
- Shared PoW arithmetic native regressions: 47089149565.
- Quantum Shield laboratory: 47088709774; consolidated laboratory job in 47091313625 also passed.
- Identity mappings and localisation gitlink: 47090965549.

Evidence is scoped to the exact source and configuration tested. Commonality and consolidated native/GUI jobs were still running at preparation. Reuse matching independent module results; do not mistake a laboratory or compile pass for native runtime or production qualification. The final source must be selected after reviewed corrections and implementation decisions; the preparation branch is not a release candidate.

## Readiness before allocating the T620

1. Review the completed integrated native/GUI job and commonality evidence; correct genuine failures only.
2. Finish native mining control/lifecycle and accepted-block accounting qualification; complete operational resilience integration without importing Aurzola recovery permissions. Resolve the remaining required internal identity dispositions.
3. Decide and document the intended Quantum Shield release scope. The current candidate contains an isolated contract, not production wallet, mempool, relay or protected-spend enforcement. If these are required for Profundus, complete their integration before final release qualification; reuse applicable Aurzola implementations and evidence, adapting Denzuve chain identity and parameters. No production activation by implication.
4. Preserve Denzuve historical Scrypt validation, genesis, monetary parameters, address and database compatibility. RandomX mainnet activation stays disabled unless separately approved and qualified.
5. Freeze one exact source commit, resolved dependency revisions and configuration. Preserve the corrected Localisation gitlink e78d15a0db30585363ff8e4363e07c20d72c1c45; use PYTHONDONTWRITEBYTECODE=1 in the campaign, verify clean module trees, and do not conceal generated-file failures.
6. Confirm Aurzola T620 qualification is finished or explicitly approved resource separation, adequate disk/RAM, and a private staging location. No changes to active services or treasury.

## One campaign, one fresh build tree

Use an isolated checkout of the frozen commit, explicit absolute source/build/evidence/data paths outside live service directories, and a controlled job count based on T620 capacity. Record compiler, CMake, Qt, Python, OpenSSL, OS, resolved pins, CMake options and source cleanliness. Build daemon, CLI, GUI, wallet utilities and native diagnostics in one build tree; record SHA256 of exact operator binaries. No wholesale upstream rebase. Use the same compiled binaries for subsequent network staging and restart evidence where appropriate.

Use one recorded CTest inventory and one full applicable functional test inventory. Capture per-test exit/result/duration, logs, skips and missing tests. Run native mining and protected transaction lifecycle only where implementation exists and the isolated fixture is enabled. Add targeted tests for changed adapters, failure paths and Denzuve-specific rules. Do not execute an already-passed suite twice solely to create a new checkpoint. A failed or skipped mandatory gate remains open.

## Currency-specific acceptance gates

| Gate | Required evidence |
|---|---|
| Identity | Denzuve executables, GUI and localisation, DZUV and Princeps display; unchanged compatibility identifiers where required; clean source and submodule trees |
| Consensus | Exact historical genesis and approved monetary parameters, historical Scrypt and contextual regtest RandomX, target/chainwork equivalence, block acceptance and rejection, seed rollover |
| Native mining | Isolated actual block acceptance, wallet credit and maturity, accurate rewards, stop/restart, stale work cancellation; no unapproved mainnet activation |
| Wallet | Disposable copy of historical wallet (never original), balance reconciliation at same verified tip, backup/restore, encryption and restart, spend only on isolated test network |
| Resilience | Sync/reorg, node loss/restart, correct readiness, no unauthorised recovery bypass, RPC continuity |
| Quantum Shield | Explicit scope, Denzuve-specific native and security evidence for enabled capabilities; otherwise accurately report inactive/laboratory status |
| Actual network | Separate wallet-disabled staging node, independently verified Denzuve mainnet genesis/anchor and trusted P2P peers, assumevalid=0, full historical verification, clean stop and offline restart; then separately authorised live-network acceptance |
| Treasury | Applicable accounting and reconciliation, no payments or live credentials in qualification |
| Sustained operation | 24–48 hours with evidence of actual stable operation, not just process uptime; recovery and rollback verified |

No use of Aurzola genesis, wallet secrets or activation parameters. Mainnet staging must use dedicated datadir, loopback-only RPC, explicit unique ports and no production service replacement. Obtain real anchor and peer evidence independently before starting. Any live mining or spending requires separate explicit approval and applicable qualification.

## Evidence and release decision

Capture immutable source and dependency identity, binary checksums, inventory, logs, chain anchors, wallet reconciliation (redacted), restart evidence and release-gate disposition. Retain all failures; distinguish candidate evidence from release approval. A single campaign can contain multiple sequential phases and use the same binaries; it does not remove the mandatory sustained operation gate.

The offline campaign runner is now staged as run_t620.py. It is not yet qualified or approved to run on T620. Once the implementation is frozen, verify the actual T620 toolchain, free RAM/disk and resource isolation, then use the exact frozen checkout as an unprivileged, non-service account. Example (substitute operator-approved variables, not live service paths):

```bash
python3 -B programme/qualification/denzuve-profundus/run_t620.py \
  --expected-commit "$FULL_SHA" --output "$NEW_EVIDENCE_DIR" \
  --jobs "$BUILD_JOBS" --test-jobs 1 --functional-jobs 1 --confirm-isolated
```

Native mining lifecycle fixtures have been staged from Aurzola with Denzuve-specific subsidy accounting and unconditional mainnet denial. Native tests are enabled only with the isolated adapter build option. The runner captures a single build, CTest inventory, JUnit results, standalone diagnostics, extended functional CSV and exact operator checksums. Skips require disposition, not automatic release approval. No actual network, legacy-wallet, production Quantum Shield, sustained-operation or treasury gate is closed by this runner. No local commands or live service changes were performed at preparation.

## D7b local readiness integration

The pinned shared resilience controller is now consumed by the optional native CPU mining adapter. Its projection is explicitly restricted to exact Denzuve regtest identity; the fixture retains the pre-existing exemptions from live connectivity, IBD and wall-clock freshness. It does not assert peer corroboration or authorise recovery. Actual local loading, script validity, active/best-header agreement and parent identity are checked. The integrated campaign verifies the resolved resilience pin. Native build/runtime evidence remains pending; production resilience and mining controls are not implemented by this change.

## D7c native Quantum Shield candidate

Native node adapter files are reused verbatim from Aurzola 115f276b3535cfc2cd03484bc41a53e94df1d31b. The four staged crypto libraries remain pinned to ce208f007423e7e5b3361796c6b9f96e65bb29df; use the existing core secp256k1 and require OpenSSL Crypto >=3.5. The opt-in DENZUVE_ENABLE_QUANTUMSHIELD build option does not activate consensus, wallet storage, mempool or RPC. The new native coins-view fixture uses Denzuve's exact regtest genesis in internal uint256 byte order, checks hybrid verification, bounded work, cross-network refusal and local-error disposition. The earlier standalone display-order fixture is not a production transcript format. No protected output is funded. Native compile and test evidence pending. The T620 runner now includes this option and checks the exact fetched reference revision. Complete connected-block admission, native wallet backup/recovery and read-only status before claiming those capabilities. No production activation.

## D7d — encrypted records and disposable wallet database recovery

Reuse the first, database-only portion of the Aurzola native record adapter from 115f276b3535cfc2cd03484bc41a53e94df1d31b, including bounded candidate spend preview and approval. The adapter and its recovery fixture are compiled exclusively into test_bitcoin when wallet and the native Quantum Shield candidate are enabled. No production wallet loader, record schema, automatic migration, balances, fundable addresses or RPC changes. The recovery fixture binds the native transaction and encrypted envelope to exact Denzuve regtest identity. It exercises a separate disposable SQLite database, transactional non-overwrite/rollback, backup and reopen, native passphrase-based wrapping, rejection of wrong passwords and modified records, and fee/tip/transaction-bound approval before complete hybrid signing. No live funds, connected protected block, or separate-process recovery claim. Source is staged; native compilation and execution pending. The final campaign requires profundus_wallet_recovery_tests in its native inventory. Full encrypted CWallet bridge, connected-block enforcement, admission and operator status remain separate implementation gates.

## D7e — actual protected block connection and admission candidate

The earlier unified baseline 2d0c078f passed both integrated jobs in run 47091313625; commonality run 47090207974 passed. These results do not cover later preparation commits. Denzuve ordinary regtest disables SegWit, unlike Aurzola; therefore a test-framework-only copy of exact Denzuve regtest parameters enables witness validation for an explicit disposable in-memory fixture. No ordinary regtest or mainnet chainparams file is modified. The manager rejects fixture activation without the opt-in compiled adapter, exact regtest genesis and witness-enabled fixture parameters. There is no CLI or RPC enabling option. Reuse Aurzola protected-session block checks, policy admission and cumulative template work limits with native Denzuve inputs and legacy script checks. A new connected fixture exercises rejection of corrupt witness, valid preview/admission/template, invalid block rejection, successful valid block connection and UTXO/mempool reconciliation. The normal mainnet mining interlock is preserved. All new source requires compilation and runtime qualification; no connected-block success, production protection, real wallet balance or production activation is claimed. Full native encrypted CWallet bridge and operator status remain open.

## D7f — native encrypted wallet bridge and operator status

Ported the detached CWallet/sidecar candidate bridge and connected migration/ownership/backup/reorg fixture from Aurzola 115f276b, preserving exact Denzuve regtest identity and test-only linkage. The shared crypto header blobs match the earlier pinned reference. The ordinary deterministic fixture tip assertion is retained; the explicitly witness-enabled fixture cannot reuse that historical tip because witness commitments change the blocks. Its independent deterministic tip reference must be recorded after qualification. Added read-only getquantumshieldinfo with truthful inactive production flags and candidate_wallet_built=false for daemon builds (bridge is linked only into test_bitcoin). No changes to live wallet loading, on-chain balances, production consensus or activation. Source and required inventory staged; not yet compiled or run. Separate-process wallet recovery and native provider-fault injection are not yet imported. Before final source freeze audit build/test interfaces, source/dependency cleanliness and operator diagnostics; complete or explicitly disposition outstanding production requirements. No T620 or live services touched.

## D7g — pre-freeze audit

The historical Denzuve GetBlockScriptFlags deliberately returns P2SH only. The protected witness-enabled fixture now explicitly adds SCRIPT_VERIFY_WITNESS only when the internal enforcement option, exact regtest identity and SegwitHeight=0 are all present. Ordinary regtest and mainnet script flags remain unchanged. The Quantum Shield reference fetch excludes unrelated submodules. The next CI preflight compiles changed native translation units and checks the runner syntax rather than repeating the earlier complete native baseline; it is not a link or runtime pass. Source freeze is conditional on the preflight and resolution of new failures. Before allocating the T620 verify host/toolchain capacity and resource isolation from Aurzola, freeze the exact commit and dependencies, record the approved Quantum Shield scope, and run the staged offline campaign. Production activation, separate-process wallet recovery/provider-fault evidence, live-network readiness and full historical/wallet/sustained qualification remain open; no production eligibility is implied.
