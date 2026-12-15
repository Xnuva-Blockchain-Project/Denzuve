# R4 consolidated candidate verification

One fresh configured build on the corrective branch. Reuse the existing
corrective workflow and pinned toolchain. Fail before compilation if any
required native feature or dependency pin differs. Build/link all seven
public binaries, native and GUI tests, and both RandomX diagnostics once.
Run the targeted PoW, mining, header synchronisation, native Quantum Shield
and GUI test inventory; missing or skipped tests are not passes.
Exercise the canonical configuration/manual generators and stage the GUI
desktop install outside the source and live service directories.

This is not the full T620 campaign or release authorisation. No live services,
wallet data, consensus parameters or dependency pins are modified. The
full native/functional inventory and real-network Golden Standard remain
separate mandatory qualification gates. Manual installation remains opt-in
pending review; IPC remains off for the existing monolithic candidate.
