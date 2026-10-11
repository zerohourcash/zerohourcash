# Windows x64 candidate — 2026-10-11

Status: Windows x64 cross-compilation and link succeeded (2026-10-11);
not a published or Windows-runtime-qualified release.
Based on the existing 1.0.0 codebase with local changes. Artifact date distinguishes
this candidate; it is not a claim of a new consensus/protocol version.

Included source changes:
- Qt GUI error report outbox with bounded HTTPS retries and allowlisted metadata.
- Watchdog child process for unexpected exits, GUI hangs and recovery; Windows
  exit status and best-effort local hang minidumps. Dumps are not uploaded.
- Initial Smart Contracts → DeFi OK tab using native ABI forms for registration,
  mint, burn, donation, info, user, balanceOf and referral reads.
- Static Qt 5.9.7 rebuilt with OpenSSL 1.1.1w support using the documented backport.

Limitations:
- OK DeFi is an initial advanced ABI interface, not full PWA parity. Raw integer
  token inputs, no sponsored burn, no complete dashboard or automatic receipt
  refresh. No production funds were used to test this candidate.
- Error reporting covers Qt startup/runtime hooks and GUI responsiveness, not
  daemon-only operation or every core thread. An exit code is not a proven root
  cause. Windows crash/hang/dump runtime tests remain required.
- Embedded zhp2pproxy is NOT enabled in this Windows candidate. Its separate
  macOS regtest prototype works in-process, but cross-transport identity and
  fallback-only routing remain unfinished.
- The LevelDB assertion in storageresults.cpp and fully embedded blockchain-data
  installer/recovery are not fixed by this candidate.
- This legacy dependency stack is not upgraded by merely enabling TLS.

Checks performed before compilation:
- macOS compilation of changed Qt components and native ABI profile tests.
- Error report privacy/outbox tests and watchdog state-machine tests.
- Separate embedded transport tests (not evidence of Windows support).

Required before a public release:
- Complete dependency manifest/package verification (performed by packaging script).
- Native Windows startup, wallet loading, GUI and existing functions regression.
- Controlled GUI hang/exit/upload/recovery tests, with matching debug symbols.
- DeFi acceptance testing on a funded isolated test deployment.

No public release has been published by this build task.
