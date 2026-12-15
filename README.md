# Denzuve Profundus (DZUV)

**Christmas 2026 Alpha — v1.0.0-alpha.1 · 15 December 2026**

Denzuve is an independent decentralised cryptocurrency and the continuation of the historical TAO Revival blockchain. Part of the XNUVA Blockchain Project, it preserves its historical ledger, ownership and monetary rules while adopting shared modular engineering.

[Download the Christmas Alpha](https://github.com/Xnuva-Blockchain-Project/Denzuve/releases/tag/v1.0.0-alpha.1) · [Project website](https://europazeus.org/denzuve.html) · [Report an issue](https://github.com/Xnuva-Blockchain-Project/Denzuve/issues)

## Release status — public experimental alpha

This release is available for public mainnet testing and community CPU mining. It is **not production-qualified**. Real DZUV is involved and defects can cause permanent loss. Back up existing wallets securely and retain the originals. Never disclose private keys, wallet files or recovery phrases.

## Downloads

| Platform | Package |
| --- | --- |
| Ubuntu x86-64 | [TAR.GZ](https://github.com/Xnuva-Blockchain-Project/Denzuve/releases/download/v1.0.0-alpha.1/denzuve-v1.0.0-alpha.1-ubuntu-x86_64.tar.gz) |
| Windows x86-64 | [TAR.GZ](https://github.com/Xnuva-Blockchain-Project/Denzuve/releases/download/v1.0.0-alpha.1/denzuve-v1.0.0-alpha.1-windows-x86_64.tar.gz) |
| macOS Apple Silicon ARM64 | [Portable ZIP](https://github.com/Xnuva-Blockchain-Project/Denzuve/releases/download/v1.0.0-alpha.1/denzuve-v1.0.0-alpha.1-macos-arm64-portable.zip) |

Verify [SHA256SUMS](https://github.com/Xnuva-Blockchain-Project/Denzuve/releases/download/v1.0.0-alpha.1/SHA256SUMS) before extraction. Consult the [release notes](https://github.com/Xnuva-Blockchain-Project/Denzuve/releases/tag/v1.0.0-alpha.1) and [build provenance](https://github.com/Xnuva-Blockchain-Project/Denzuve/releases/download/v1.0.0-alpha.1/BUILD-PROVENANCE.txt).

Ubuntu and Windows archives contain the graphical wallet, daemon, CLI and wallet utility in the qualification directory. Windows compilation has passed; native Windows startup qualification remains outstanding. The macOS application has passed portable native startup checks and is ad-hoc signed, not Apple-notarised.

## Community CPU mining and activation

The graphical wallet supports native multicore CPU mining. Create or load a wallet with private keys, allow the node to synchronise, open CPU Mining, select an appropriate worker count and start mining. Community miners are encouraged to participate. Mining rewards are not guaranteed.

| Mainnet feature | Activation profile |
| --- | --- |
| Historical Scrypt proof of work | Through block 2,565 |
| RandomX proof of work | Block 2,566 |
| SegWit | Block 2,566 |
| Quantum Shield | Block 2,566 |

At publication, live activation and protected receipt/spend acceptance had not yet been independently confirmed. These are forward-only consensus parameters, not a claim of active protection. Quantum Shield requires SegWit but does not depend on RandomX. Follow the [operator coordination notice](https://github.com/Xnuva-Blockchain-Project/Denzuve/issues/1) for activation updates.

## Project identity

- Cryptocurrency: Denzuve
- Ticker: DZUV
- Historical network: TAO Revival
- Roman heritage: Denarius
- Smallest monetary unit: Princeps
- Atomic units per DZUV: 100,000,000

Princeps is named in memory of Prince, a beloved companion of the project founder.

## Blockchain continuity and technology

Denzuve continues TAO Revival without a blockchain reset or compulsory coin swap. Historical chain preservation and legacy wallet migration have been qualified; operational wallet and mining-credit reconciliation continues during the alpha programme.

- Modernised Bitcoin Core 31.1-derived independent foundation
- Historical Scrypt proof-of-work compatibility
- Modular XNUVA RandomX Engine and native multicore CPU mining
- SegWit and Quantum Shield integration
- Qt graphical wallet and descriptor wallet infrastructure
- Decentralised peer discovery and independent network operation
- Selective upstream security updates with preserved attribution

The network is independent of any compulsory project-operated validator or central authority.

## Repository and release provenance

The modernised application source is under `denzuve-core/`. The main branch contains the published Christmas alpha source with documentation reconciliation.

- Consensus source: `4576d2e11de12934f556bfdb91ed9f6f9d234416`
- Tagged release and portable packaging source: [`7b5ce216abba8ebfc0af8bda6c1a51d32dda59ec`](https://github.com/Xnuva-Blockchain-Project/Denzuve/tree/v1.0.0-alpha.1)
- Ubuntu/Windows build run: [49561299099](https://github.com/Xnuva-Blockchain-Project/Denzuve/actions/runs/49561299099)
- macOS portable build run: [49583391654](https://github.com/Xnuva-Blockchain-Project/Denzuve/actions/runs/49583391654)

The preceding [v0.9.0-alpha](https://github.com/Xnuva-Blockchain-Project/Denzuve/releases/tag/v0.9.0-alpha) remains a preserved historical development milestone. Previous development branches and evidence remain retained. The published alpha binaries retain their internal development version identifiers.

## Engineering standards and outstanding qualification

Development follows the [Golden Standard Cryptocurrency Modernisation Handbook](https://github.com/Xnuva-Blockchain-Project/Golden-Standard-Modernisation). Reliability first. Release second.

Public alpha publication was owner-authorised before completion of live activation qualification. Outstanding work includes independently accepted activation and successor blocks, protected receive/spend, mining credit and operational wallet reconciliation, remaining native runtime and bootstrap qualification, sustained operation and final independent acceptance. No production release has been authorised.

## Historical repository

The original [TAO Revival repository](https://github.com/Xnuva-Blockchain-Project/Tao) and [preserved development source before repository transfer](https://github.com/Xnuva-Blockchain-Project/Tao/commit/df98de7b8d23420d37d358cdd5e7bc3fda200821) remain available.

## Licence and attribution

Distributed under the applicable MIT software licence. Existing upstream copyright notices, third-party licences and Git development ancestry are preserved.

## Historical project announcement — 8 December 2026

The following is retained for historical context; its original development status has been superseded by the public alpha described above.

> [!IMPORTANT]
> **XNUVA Blockchain Project — Resumption of Currency Modernisation (8 December 2026)**
>
> Following the successful establishment of the [Uminta](https://github.com/Xnuva-Blockchain-Project/Uminta) mainnet and significant advances in the Profundus engineering architecture, the XNUVA Blockchain Project has decided to resume the independent modernisation programmes of its six existing cryptocurrencies: Aurzola, Denzuve, Duprezo, Asveru, Sestovi and Numoneta. This decision supersedes the development freeze announced on 6 December 2026.
>
> **A common technological foundation.** Uminta represents an important milestone in the development of our blockchain technology, bringing together native RandomX CPU mining, integrated Proof of Stake, Quantum Shield and a modular engineering architecture. The experience and technology gained through Uminta will provide a reference foundation for the continued modernisation of our six existing currencies, subject to their individual consensus, historical and monetary requirements.
>
> **Preservation and continuity.** Each currency will retain its independent identity, blockchain history, ownership and established monetary policies. Previously agreed modernisation objectives will resume from their preserved development checkpoints. Existing engineering work and qualification evidence will be retained. Development will proceed methodically, one currency at a time after completion of Uminta, with independent technical review and rigorous [Golden Standard qualification](https://github.com/Xnuva-Blockchain-Project/Golden-Standard-Modernisation). Reliability, security and long-term sustainability will take precedence over release deadlines.
>
> **Voluntary migration and historical restitution.** Uminta will continue to serve as a planned permanent voluntary inbound migration option for holders of the six currencies. Holders who prefer not to await the completion of their currency's modernisation will be able to request migration once the applicable swap mechanisms have been qualified and activated, subject to verified deposits and entitlements, reserve availability and reconciliation. Existing historical restitution commitments, particularly those associated with Numoneta, remain preserved. Appropriate reconciliation safeguards will prevent duplicate claims or compensation. Migration will remain entirely voluntary; no holder will be required to surrender or convert their existing cryptocurrency.
>
> **Development status.** All six currency modernisation programmes are restored to development status. This announcement does not constitute a production software release, activation of new consensus rules or commencement of live currency swaps. No conversion rates, guaranteed redemption or release dates are being announced.
>
> **No action is presently required from holders. Do not send coins, wallet files, private keys or recovery phrases in anticipation of a swap.** Any future migration procedure will be announced separately through official project channels after qualification.
>
> The XNUVA Blockchain Project remains committed to preserving its blockchain heritage while developing secure, independent and sustainable cryptocurrency technology.
>
> **Seven currencies. One technological foundation. A shared commitment to engineering excellence.**
>
> *XNUVA Blockchain Project*
