# Windows maintenance and fast access — release requirements

Requested 2026-10-11 while experimental R2 was compiling. Implementation and verification are in progress. See the release notes for precise supported paths and remaining limitations; do not infer production readiness from successful cross-compilation.

## Installation inventory and decision

Inventory both zerohour-qt.exe and zerohourd.exe: running processes, installation directories, registered application locations and known desktop copies. Read executable metadata without executing unknown binaries. Store the full file SHA-256 because several different builds report the same 1.0.0 version. Associate a process with its own datadir; never infer this from executable filename alone. Do not transmit process command lines, which can contain credentials.

Decision rules:
- Exact current executable + healthy startup: keep it and its data.
- Exact current executable + configuration/RPC/path issue: repair only the identified issue, then recheck.
- Recognized outdated executable: stage and verify replacement, stop only the associated process cleanly, install, check startup and wallet/database opening, then quarantine superseded executable copies. Remove quarantined files only after successful replacement checks.
- Unknown build, unrelated datadir, incomplete inventory or failed replacement: preserve the existing executable and show the unresolved item. Never infer an obsolete build from modification time or the filename alone.
- Wallets (including custom filenames), backups and blockchain data are outside executable cleanup. Remove only an exact inventoried file after checking its hash again; avoid recursive directory deletion. Clean matching obsolete shortcuts/startup entries only when their targets are confirmed obsolete.

Tests required: identical binaries, different binaries with same version string, running daemon, multiple datadirs, unknown build, permission failure, failed new startup and rollback, changed file between inventory and cleanup, custom wallet file beside an executable. No broad process-kill or filesystem cleanup.

## Fast access while the full node synchronizes

Existing signrawtransactionwithwallet accepts explicit prevtxs, but that alone is not a complete fast-wallet implementation. Keep explorer-derived data in a separate view; never inject it into chainstate or pretend the node has validated it.

Required flow:
1. Fetch UTXO outpoints for wallet-owned addresses from zeroscan and indicate remote data source/height/freshness.
2. Fetch each full previous transaction. Decode it locally; verify its txid, output index, script, ownership and exact integer amount. Never trust an explorer-provided amount for legacy signatures: that could hide an excessive fee.
3. Confirm current unspent status/maturity through a full remote node; reject incomplete, stale or contradictory results. Reserve selected outpoints locally against duplicate sends.
4. Build all outputs locally, including change to a wallet-owned destination. Verify sums, fee, dust and destination. Show the standard transaction confirmation. No extra high-fee confirmation was requested.
5. Unlock/sign locally via the native wallet; keys never leave the node. Verify that the signed transaction has exactly the reviewed inputs, outputs and fee.
6. Remote testmempoolaccept, then broadcast only that exact signed transaction. Match returned txid, track confirmation and release reservations appropriately. Handle ambiguous broadcast without creating a second payment.
7. When local synchronization completes, reconcile remote activity/balances with locally validated history; preserve pending transactions. Full-node staking and consensus validation never use explorer balances.

Tests required: fabricated amounts/scripts/txids, spent and immature outputs, stale quotes/UTXOs, insufficient fee, wallet lock/cancel, double-click/reservations, fee/change integrity, offline/timeout/ambiguous broadcast, local/remote reconciliation, watch-only wallet. A local signature is not proof that explorer inputs are unspent or on the accepted chain.

## Current candidate boundaries

Implemented in working sources: fresh-directory bootstrap wizard with bundled verified preparation engine, manual balance diagnostics, regtest-only embedded P2P build, initial DeFi ABI forms. Full Windows runtime and complete blockchain archive installation not yet tested. Hash inventory, conservative replacement and a separate fast-send UI are implemented. Unknown duplicate executables are preserved; authenticated historical-build identification/automatic cleanup remain future work. The fast UI supports ordinary native coin outputs, manual source selection and persistent ambiguous-send reservations; it does not cover token/staking outputs before sync. Cross-transport deduplication/fallback-only routing remains pending; embedded P2P is restricted to regtest.

## Offline and reinstall invariant

zeroscan is optional. Transport timeout, malformed response, redirect, unavailable RPC or wrong remote network never disable native P2P synchronization or replace local balances. Bootstrap download failure before promotion continues ordinary synchronization. A partially committed database transaction instead requires rollback before opening the database; silently continuing with mixed directories is prohibited.
