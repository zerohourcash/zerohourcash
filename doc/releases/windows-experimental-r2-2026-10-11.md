# Windows x64 experimental R2 — 2026-10-11

Experimental prerelease, not Latest. Base protocol/application version remains 1.0.0; this Windows build adds the `windows-experimental-r2-20261011` build suffix.

## Included

- First-start Qt wizard for **mainnet directories without existing blockchain databases**. Choose verified blockchain-data download or normal peer synchronization. The bundled `zhcash-bootstrap.exe` is the ZHC Installer engine invoked by the node, not a service or a separately launched installer. The node checks its exact SHA-256 before execution.
- Downloads are size/SHA-256 verified and unpacked in an isolated staging directory. Existing wallet/configuration files are never copied from the archive or replaced. Only blocks, chainstate, stateZHCASH and resultsDB are promoted, with a persistent recovery manifest for interrupted renames. A datadir lock excludes another node during installation. Help → Reinstall blockchain data also supports existing databases: clean shutdown/restart, verified staging, transactional replacement, retained previous database, and a mandatory rescan of wallets loaded at that startup. An interrupted replacement is rolled back before databases are opened. Wallets loaded later may need a separate rescan. If download/verification is unavailable, ordinary peer synchronization continues using the untouched existing data.
- **Help → Send diagnostic data**: preview and explicit HTTPS submission to wallet.zeroscan.st/feedback. Includes OS/build, network, connection count, wallet balance categories (integer satoshi strings), local height/hash, last processed wallet block, rescan status, and optional explicitly entered public address with output details and zeroscan API values. The server must acknowledge `ok: true` before the UI reports success. No keys, seed, password, labels, raw scripts, wallet files or raw logs are included.
- Address output detail is capped at 100 and the scan is bounded; truncation/incomplete scans are explicitly recorded. No full transaction-history dump or snapshot provenance is collected. A height difference is classified; equal heights are **not** asserted to prove identical blocks. Explorer data never overrides the wallet balance. zeroscan is queried only on mainnet.
- **Help → Fast transfers during synchronization**: manually select an owned source address; fetch ordinary confirmed native-ZHC outputs from zeroscan, verify full previous transaction hashes, amounts and scripts, verify mainnet/genesis and remote unspent status, then sign locally after normal confirmation. Keys never leave the wallet. Change returns to the owned source. Signed bytes and input reservations are persisted before any remote preflight; ambiguous replies retain reservations, and the saved transaction can be queried or rebroadcast byte-for-byte. Remote balances never enter local chainstate. Unavailable zeroscan/RPC disables this optional path while ordinary P2P synchronization continues. Maximum 16 selected inputs/64 inspected candidates; staking rewards and tokens use the normal synchronized wallet.
- Installer maintenance inventories executable hashes, retains identical files and backs up replacements. Unknown duplicate installations are preserved, not guessed obsolete by filename. Standalone Windows installation refuses to mutate while another node runs and uses the native datadir lock. The bundled engine is restricted to the node integration and cannot accidentally launch the old stable installer flow.
- `resultsDB` open failures report the LevelDB reason through ordinary startup error handling instead of an assertion. This does not automatically repair corruption or establish the cause of an old balance discrepancy.
- Static in-process ZHP2P transport included in the Windows daemon and GUI. **Explicit opt-in, regtest only** with `-embeddedp2pconfig=<file>`. No separate proxy service. Self Peer ID rejection and one native tunnel per overlay peer are implemented. TCP-versus-overlay identity/deduplication and strict fallback-only routing remain incomplete; production networks reject this option.
- Initial native DeFi OK ABI forms, static Qt/OpenSSL, automatic error outbox and GUI watchdog from the first candidate.

## Test first-start installation

Extract the entire ZIP; keep `zhcash-bootstrap.exe` alongside `zerohour-qt.exe`. Create a NEW empty directory, then run:

```powershell
New-Item -ItemType Directory -Path C:\ZHCASH-Experimental-Data
.\zerohour-qt.exe -datadir=C:\ZHCASH-Experimental-Data
```

Select blockchain-data download in the first-start window. The archive is about 10.4 GiB; additional space is required for expanded data. The node starts after installation and continues synchronization from peers. Wait for full synchronization before judging the balance. This mainnet installation test does not enable the regtest-only overlay.

Existing chain databases bypass the first-start wizard. Use Help → Reinstall blockchain data for explicit replacement; do not delete the datadir. Additional disk space must accommodate the archive and expanded new data alongside the old database. Old database backups remain in `.zhc-chain-backup-*`. Do not remove them until the node is synchronized and the relevant wallet rescan has completed. A snapshot lacking historical blocks cannot provide a complete wallet rescan: use complete peer synchronization/retained old data in that case.

## Test embedded P2P separately

Use two NEW regtest directories and separate native/RPC/overlay ports. Example node A configuration (save as C:\ZHC-P2P-A\overlay.json; use JSON forward slashes):

```json
{"state_dir":"C:/ZHC-P2P-A/overlay","network":"zhc-r2-regtest","overlay_port":19011,"bootstrap_peers":[],"hole_punching":true,"relay":false}
```

```powershell
.\zerohourd.exe -regtest -datadir=C:\ZHC-P2P-A -server=1 -port=19001 -rpcport=19002 -dnsseed=0 -discover=0 -upnp=0 -listenonion=0 -embeddedp2pconfig=C:\ZHC-P2P-A\overlay.json -printtoconsole=1
```

Read the `[embedded-p2p] peer=...` ID in the console. Node B uses another state directory, ports 19021/19022/19031, the same network string, and `bootstrap_peers` containing `/ip4/127.0.0.1/tcp/19011/p2p/<A-peer-ID>`. On two computers replace 127.0.0.1 with A's reachable overlay address. Use matching software on both sides. NAT traversal is topology-dependent; merely setting hole_punching does not guarantee direct connectivity through arbitrary NAT.

Inspect peers:

```powershell
.\zerohour-cli.exe -regtest -datadir=C:\ZHC-P2P-A -rpcport=19002 getpeerinfo
.\zerohour-cli.exe -regtest -datadir=C:\ZHC-P2P-A -rpcport=19002 stop
```

Do not combine this prototype with manual direct connections to the same test peer: cross-transport deduplication is unfinished. Whitelist, whitebind, proxy and connect overrides are rejected. This release is for testing the prototype, not a claim that the final production routing requirements are complete.

## Validation boundaries

Verified during preparation: installer race tests and Windows cross-build; Qt amount, transaction-template/prevout, offline/timeout/redirect, diagnostics and bootstrap path tests; Windows daemon under Wine with regtest generation, a confirmed 1-ZHC test transfer and restart; two Windows daemons under Wine exchanged native peer handshakes over the embedded overlay. These daemon tests initially used the pre-final UI candidate; exact tested hashes are retained with the verification artifacts. Windows installer tests also passed under Wine, including native datadir-lock exclusion across processes; platform-only POSIX tests are explicitly skipped. Windows fast-mode network fixtures and the real HTTPS zeroscan info request with normal certificate validation passed under Wine. Fast-mode end-to-end transfer against production has not been performed. Fast reservations are restored by the Qt wallet; this remote mode is not exposed by the standalone daemon/RPC interface. Native Windows GUI, a full multi-gigabyte download/extraction and Windows-to-Windows NAT traversal require tester validation. Linux cross-compilation is not a substitute for those tests. The legacy Qt 5.9.7/OpenSSL 1.1.1w stack remains legacy. DeFi is not full PWA parity and uses raw token base units in uint256 inputs.
