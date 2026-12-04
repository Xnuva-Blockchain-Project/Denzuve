# Denzuve Core modernised application source

Development source for Denzuve Profundus (DZUV).

Active source path: `denzuve-core/`.

**NOT APPROVED FOR PRODUCTION DEPLOYMENT.**

## Historical chain and foundation

Denzuve preserves the original TAO Revival blockchain, not a new chain.
The historical Revival source reference is branch `tao-revival`, commit
`74216f33f634f5dde37e96805c72c63c181c52df`.
The Bitcoin Core 31.1 migration foundation is
`9be056a8a72b624dae9623b2f7bded92c2a21c91`.

Preserve original genesis, network identifiers, ports, block IDs, Scrypt
proof-of-work, legacy address/key compatibility and monetary rules.
Historical 50 DZUV subsidy, 210,000-block halvings, 21 million ceiling
and 20-block coinbase maturity remain subject to historical-chain qualification.

The corrective candidate contains the approved forward-only RandomX,
witness and Quantum Shield activation at block 6,000. Source parameters
do not establish live activation or release qualification.

## Shared components and branding

Build against exact reviewed module revisions. Do not advance dependency pins
automatically. Internal source names follow Aurzola's neutral XNUVA architecture;
currency-specific identity and monetary code remain Denzuve-specific.

Public binaries: denzuve, denzuved, denzuve-cli, denzuve-qt,
denzuve-wallet, denzuve-tx and denzuve-util.

## Development and packaging safety

Use isolated data directories and approved configurations. Do not open or
migrate original wallets or blockchain data without verified backups and
an authorised migration procedure. Do not install example services over
live services. No wallet or mining settings are changed by this packaging batch.

Use the candidate executable-based reference generators under contrib/devtools.
Manual installation is opt-in and requires reviewed currency-specific pages.
Windows and macOS packaging remain gated pending qualification.

## Release qualification

The Golden Standard requires historical chain and balance continuity,
real-network block acceptance, wallet accounting, recovery and sustained
operation before production release. See the repository-level README.
Retain upstream copyright, historical records and applicable licences.
