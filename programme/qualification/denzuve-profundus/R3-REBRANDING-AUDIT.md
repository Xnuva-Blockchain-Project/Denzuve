# Profundus R3 — Denzuve rebranding and production preflight

Static audit date: 2026-12-04. Rebranding checkpoint: 90b18eb95f33857ba96d99d57e586ddaad240a20.
Approved pre-rebranding corrective checkpoint: 0a147699c62791b0a8d8c3cb1286246b81f51f9d.
Aurzola reference: 20fb6063a59fafa989847276bceb522b8d6c82af.

## Evidence
- Recursive Git tree comparison, normalising the former taox-core directory: 46 protected files/gitlinks compared, zero blob changes across the rebranding batches. Scope: chain parameters, consensus headers, PoW, subsidy, validation, specified wallet implementation, primitive block/transaction files, currency identity and module pins/submodules.
- Mainnet genesis: 41de2a4b7018115eae4a3e7e82189b551aaf871af66929fa28a49ee852abb67e; network magic b3 3d dc 92; P2P port 31137.
- Existing corrective source activates RandomX, witness and Quantum Shield at height 6000; RandomX seed epoch 2048 and first target compact 0x1e0fffff. No activation or monetary changes in R3.
- Historical genesis contextual validation already contains the pinned genesis identity and transaction witness-hash checks from the Aurzola import correction. No duplicate fix applied.
- RandomX, native CPU mining, Quantum Shield and shared localisation default ON. Wallet default ON; GUI default OFF for generic configuration (also true in Aurzola); explicitly ON in candidate workflow and T620 runner. Isolated monolithic candidate uses IPC OFF.
- Corrective workflow now checks actual CMake cache and the 12 pinned fetched repositories plus Localisation, before compiling. The existing T620 runner already checks configured feature and dependency evidence.

## Remaining naming parity before source freeze
The active legacy tao/ consensus/crypto/subsidy paths, taox_ regression filenames and TAO_ENABLE_RANDOMX / taox_shared_randomx_foundation build handles still differ from Aurzola. Audit their exact reference migration and all consumers before changing; preserve consensus semantics and dependency pins. Historical compatibility names are not cosmetic deletion targets. This checkpoint does not certify complete deep rebranding.

## Qualification status
Static evidence only. No candidate compilation, linking, GUI run, real-network block acceptance, wallet accounting, treasury, restart/recovery or sustained-operation evidence is claimed. Full release qualification remains pending. No live service changes.
