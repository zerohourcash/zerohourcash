#ifndef ZHC_NODEWATCHDOG_H
#define ZHC_NODEWATCHDOG_H
#include <QObject>
#include <QString>
#include <QTimer>
class NodeWatchdog : public QObject {
public:
 NodeWatchdog(const QString& outbox, const QString& build, bool send);
 ~NodeWatchdog();
 void finish();
private:
 void pulse();
 QString session;
 QTimer timer;
 long long sequence=0;
};
int RunNodeDiagnosticDump(int argc, char** argv);
int RunNodeWatchdog(int argc, char** argv);
#endif
