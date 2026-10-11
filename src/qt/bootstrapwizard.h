#ifndef ZHC_QT_BOOTSTRAPWIZARD_H
#define ZHC_QT_BOOTSTRAPWIZARD_H
class QWidget;
bool RunFirstStartBootstrap();
// Persist intent only. Caller must cleanly stop the core before restarting.
bool RequestBlockchainDataReinstall(QWidget* parent);
bool RecoverBlockchainDataInstallation();
// Set true only after successful initialization with at least one loaded wallet.
// This acknowledges scans of loaded wallets, not wallets opened later.
bool FinalizeBlockchainDataInstallation(bool walletScanCompleted);
#endif
