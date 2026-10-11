# Native OK DeFi in the Qt node

Status: initial native per-wallet DeFi tab implemented, using preset ABI forms for the four write methods and reads for info, user, balanceOf and get_linar. Components compile on macOS; profile checks pass. This is NOT full PWA parity: friendly amount inputs, automatic dashboard, richer referral tree, receipt refresh and sponsored burn remain outstanding. No live transactions or Windows runtime validation yet. Requested 2026-10-11.

Navigation: Smart Contracts → Create / Send To / Call / DeFi. DeFi is a per-wallet page; changing the active wallet must cancel pending reads and clear the previous account's data. No embedded remote wallet, imported PWA private key, or automatic signing.

Reference: sibling ZHC-Wallet/src/pages/defi_ok and src/_queries/{contractOk,contractRpc,localChainWrite}. Mainnet OK contract: e66c1aeba394ccda63c7644d68b4c771ef6548d9. Never use this address on regtest/testnet without an explicit test deployment.

Required parity:
- Registration: registrate(address), payable ZHC, referrer validation and decoded confirmation.
- Mint: mint(), payable ZHC; show wallet funds separately from pool reserve; MAX limited by user allowance and fee/gas reserve.
- Burn: burn(uint256), exact 8-decimal integer conversion, native confirmation and receipt verification.
- Sponsored burn: PWA prepareGasfreeOkBurn → local sender signature → finishGasfreeUsdzTransfer. Must validate returned transaction/template against the requested sender, contract, calldata, amount and fees before signing. Never sign an unvalidated server-provided digest. Requires a separate native-wallet signing integration; regular sendtocontract does not provide parity.
- Donate: donate(), payable ZHC, confirmation and registration prerequisites.
- Account: balanceOf(address), user(address) with five ABI words: total_donation, ZHC_mint_avail, lost_referal_funds, status, linar_leader.
- Contract statistics: info(), name(), symbol(), decimals(), totalSupply(); pool, issuance, price, update height/freshness. Holders count is explorer-derived, not inferred from totalSupply.
- Structure: get_linar(address,uint256), correct dynamic-array decoding, bounded depth, expand/collapse, address lookup, referrer copy/link.
- Transfer of OK tokens through the native token transaction flow where linked by PWA UI.

Implementation constraints:
- Reuse WalletModel unlock context and existing native RPC execution/transaction confirmation; no key export.
- Local callcontract is authoritative for contract reads. Any explorer-derived item is separately labeled and can fail independently.
- Integer base units, no floating-point ABI encoding, reject unsupported numeric input and overflow.
- RPC/data loading off GUI thread; wallet-change guards on asynchronous results.
- Loading/error/stale/empty states distinct. No zero substitution for failed reads.
- Refresh after accepted transaction, then receipt/block confirmation; failed VM execution must not appear successful.
- Russian and English text; scrollable structure and transaction details; same graphite theme and font scaling.

Acceptance gates:
1. ABI vectors match PWA for all four write methods and all read methods.
2. Tests for invalid address, negative/exponent input, 8-decimal rounding, MAX reserve, insufficient funds/gas, canceled unlock and disconnected RPC.
3. Fixtures for five-word user output, dynamic referral arrays, short/malformed responses and stale replies after wallet switch.
4. Regtest deployment and funded test wallet: registration, mint, burn, donation, receipt verification and balance refresh.
5. Sponsored-burn template tampering rejection tests and end-to-end test against authorized test contract.
6. Windows x64 build and runtime UI test; include this feature in release only after these gates pass.
