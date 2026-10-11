#ifndef ZHC_OKDEFIPAGE_H
#define ZHC_OKDEFIPAGE_H
#include <QWidget>
#include <QCoreApplication>
#include <QList>
class PlatformStyle; class ClientModel; class WalletModel; class SendToContract; class CallContract;
class OkDefiPage : public QWidget {
public:
 explicit OkDefiPage(const PlatformStyle*, QWidget* parent=nullptr);
 void setModel(WalletModel*);
 void setClientModel(ClientModel*);
private:
 static QString tr(const char* s) { return QCoreApplication::translate("OkDefiPage",s); }
 QList<SendToContract*> operations;
 QList<CallContract*> queries;
};
#endif
