#ifndef BITCOIN_QT_FASTACCESS_H
#define BITCOIN_QT_FASTACCESS_H
class QWidget;
class WalletModel;
// Optional explorer-assisted native send; never changes local chain state or sync.
// Restore persisted ambiguous-broadcast locks as soon as a wallet model is loaded.
void RestoreFastAccessReservations(WalletModel* wallet);
void ShowFastAccess(QWidget* parent, WalletModel* wallet);
#endif
