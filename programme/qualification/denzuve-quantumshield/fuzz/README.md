# QS-03 sanitizer and fuzz delta

Scope: exact Aurzola crypto pin ce208f007423e7e5b3361796c6b9f96e65bb29df and Denzuve native secp source. The native diagnostic build retains all mandatory features, with AddressSanitizer and UndefinedBehaviorSanitizer. The separate bounded libFuzzer campaign exercises parser round trips, actual hybrid signature verification, authenticated envelope corruption and resource arithmetic. No production keys, live funds, or activation. Prior release-mode/vector/resource evidence remains retained. Sanitizer instrumentation is not applied to the external system OpenSSL binary; independent provider review, additional fuzzing if indicated, and independent approval are still separate release gates. No production source changes in this batch.

Evidence references: QS-01 run 47628069921; QS-02 run 47633350758; native QS-03 run 47635759504. Shared expanded vectors run Aurzola 46920347221. A green workflow only establishes the specified bounded tests.
