#ifndef ZHC_QT_NODEERRORREPORTER_H
#define ZHC_QT_NODEERRORREPORTER_H
#include <QObject>
#include <QThread>
#include <QMutex>
#include <QSet>
#include <QString>
#include <QTimer>
#include <QNetworkAccessManager>

// Never serialize the supplied error text: only allowlisted classifications leave the node.
class NodeErrorReporter : public QObject {
public:
    NodeErrorReporter(const QString& directory, const QString& build, bool send = true);
    ~NodeErrorReporter();
    void record(const QString& error, const QString& stage, quint32 nativeExitCode = 0);
    void flush();
private:
    QString directory, build;
    QMutex mutex;
    QSet<QString> recorded;
    QTimer timer;
    QNetworkAccessManager network;
    QThread* sender = nullptr;
    bool enabled, sending = false;
};
#endif
