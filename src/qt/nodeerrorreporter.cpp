#include <qt/nodeerrorreporter.h>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMutexLocker>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QSaveFile>
#include <QSysInfo>
#include <QUuid>
#include <QThread>

#ifdef Q_OS_WIN
#include <windows.h>
#include <winhttp.h>
class NativeReportSender : public QThread {
public:
 QByteArray data; bool accepted=false;
 explicit NativeReportSender(const QByteArray& bytes):data(bytes) {}
 void run() override {
  HINTERNET session=WinHttpOpen(L"ZHCASH-Node-Diagnostics",WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,WINHTTP_NO_PROXY_NAME,WINHTTP_NO_PROXY_BYPASS,0);
  if(!session) return;
  WinHttpSetTimeouts(session,5000,5000,5000,5000);
  HINTERNET connection=WinHttpConnect(session,L"wallet.zeroscan.st",INTERNET_DEFAULT_HTTPS_PORT,0);
  HINTERNET request=connection?WinHttpOpenRequest(connection,L"POST",L"/feedback",nullptr,WINHTTP_NO_REFERER,WINHTTP_DEFAULT_ACCEPT_TYPES,WINHTTP_FLAG_SECURE):nullptr;
  if(request) {
   DWORD policy=WINHTTP_OPTION_REDIRECT_POLICY_NEVER;
   const bool configured=WinHttpSetOption(request,WINHTTP_OPTION_REDIRECT_POLICY,&policy,sizeof(policy));
   if(configured && WinHttpSendRequest(request,L"Content-Type: application/json\r\n",-1L,data.data(),static_cast<DWORD>(data.size()),static_cast<DWORD>(data.size()),0) && WinHttpReceiveResponse(request,nullptr)) {
    DWORD status=0,size=sizeof(status);
    accepted=WinHttpQueryHeaders(request,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,WINHTTP_HEADER_NAME_BY_INDEX,&status,&size,WINHTTP_NO_HEADER_INDEX) && status>=200 && status<300;
   }
   WinHttpCloseHandle(request);
  }
  if(connection) WinHttpCloseHandle(connection);
  WinHttpCloseHandle(session);
 }
};
#endif

NodeErrorReporter::~NodeErrorReporter() {
 if(sender) { sender->wait(); delete sender; }
}

NodeErrorReporter::NodeErrorReporter(const QString& directory, const QString& build, bool send)
    : directory(directory), build(build), enabled(send) {
    connect(&timer, &QTimer::timeout, this, [this] { flush(); });
    if (enabled) {
        timer.start(60000);
        QTimer::singleShot(0, this, [this] { flush(); });
    }
}

void NodeErrorReporter::record(const QString& error, const QString& stage, quint32 nativeExitCode) {
    const QString text = error.toLower();
    QString code = "unclassified_error";
    if (text == "gui_unresponsive" || text == "gui_recovered" || text == "unexpected_process_exit" || text == "watchdog_start_failed") code = text;
    else if (text.contains("resultsdb") || text.contains("database")) code = "database_error";
    else if (text.contains("disk space")) code = "disk_space_error";
    else if (text.contains("lock on data")) code = "datadir_lock_error";
    else if (text.contains("rescan")) code = "wallet_scan_error";
    else if (text.contains("exception")) code = "unhandled_exception";
    const QString safeStage = stage == "watchdog" ? "watchdog" : (stage == "exception" ? "exception" : "core_error");
    QMutexLocker guard(&mutex);
    if (recorded.contains(code)) return;
    QDir dir(directory);
    if (!dir.mkpath(".")) return;
    QFile::setPermissions(directory, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner);
    auto files = dir.entryList({"*.json"}, QDir::Files, QDir::Name);
    // Bounded persistent outbox; keep existing reports if full.
    if (files.size() >= 20) return;
    QJsonObject client{{"kind", "zhc-node"}, {"version", build},
        {"os", QSysInfo::productType()}, {"osVersion", QSysInfo::productVersion()},
        {"arch", QSysInfo::currentCpuArchitecture()}, {"cpuThreads", QThread::idealThreadCount()}};
    QJsonObject diagnostics{{"reason", "zhc_node_error"}, {"error", code},
        {"stage", safeStage}, {"time", QDateTime::currentDateTimeUtc().toString(Qt::ISODate)},
        {"reportId", QUuid::createUuid().toString()}};
    if (nativeExitCode) diagnostics.insert("windowsExitCode", QString::number(nativeExitCode, 16));
    QJsonObject payload{{"version", 1}, {"message", "ZHCASH node error: " + code},
        {"client", client}, {"diagnostics", diagnostics}};
    QSaveFile file(dir.filePath(QDateTime::currentDateTimeUtc().toString("yyyyMMddHHmmsszzz") + "-" + QUuid::createUuid().toString() + ".json"));
    if (!file.open(QIODevice::WriteOnly)) return;
    file.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner);
    const QByteArray data = QJsonDocument(payload).toJson(QJsonDocument::Compact);
    if (file.write(data) != data.size()) { file.cancelWriting(); return; }
    if (file.commit()) recorded.insert(code);
}

void NodeErrorReporter::flush() {
    if (!enabled || sending) return;
    QMutexLocker guard(&mutex);
    QDir dir(directory);
    const auto files = dir.entryList({"*.json"}, QDir::Files, QDir::Name);
    if (files.isEmpty()) return;
    const QString path = dir.filePath(files.first());
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly) || file.size() > 8192) return;
    const QByteArray data = file.readAll();
#ifdef Q_OS_WIN
    auto worker = new NativeReportSender(data);
    sender=worker; sending=true;
    connect(worker,&QThread::finished,this,[this,worker,path] {
        if(worker->accepted) QFile::remove(path);
        sender=nullptr; sending=false; worker->deleteLater();
    });
    worker->start();
    return;
#endif
    QNetworkRequest request(QUrl("https://wallet.zeroscan.st/feedback"));
    request.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
    // Never follow redirects or ignore certificate errors.
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
    sending = true;
    QNetworkReply* reply = network.post(request, data);
    reply->setReadBufferSize(8192);
    QTimer::singleShot(5000, reply, [reply] { if (reply->isRunning()) reply->abort(); });
    connect(reply, &QNetworkReply::finished, this, [this, reply, path] {
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (reply->error() == QNetworkReply::NoError && status >= 200 && status < 300) QFile::remove(path);
        sending = false;
        reply->deleteLater();
    });
}
