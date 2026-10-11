#ifndef BITCOIN_QT_FASTACCESSNETWORK_H
#define BITCOIN_QT_FASTACCESSNETWORK_H
#include <QEventLoop>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QTimer>
#include <QUrl>
#include <univalue.h>
#include <stdexcept>
namespace FastAccessNetwork {
// Public data only. HTTPS verification is never disabled and redirects are rejected.
inline UniValue Request(QNetworkAccessManager& manager, const QString& url, const QByteArray& body = {}, int timeoutMs = 12000)
{
    QNetworkRequest request{QUrl(url)};
    request.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
    request.setAttribute(QNetworkRequest::CacheLoadControlAttribute, QNetworkRequest::AlwaysNetwork);
    QNetworkReply* reply = body.isEmpty() ? manager.get(request) : manager.post(request, body);
    reply->setReadBufferSize(2 * 1024 * 1024 + 1);
    QEventLoop loop; QTimer timer; timer.setSingleShot(true);
    QObject::connect(&timer, &QTimer::timeout, reply, &QNetworkReply::abort);
    QObject::connect(reply, &QNetworkReply::downloadProgress, reply, [reply](qint64 received, qint64) {
        if(received > 2 * 1024 * 1024) reply->abort();
    });
    QObject::connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);
    timer.start(timeoutMs); loop.exec(); timer.stop();
    const QByteArray bytes = reply->isOpen() ? reply->readAll() : QByteArray();
    const bool ok = reply->error() == QNetworkReply::NoError &&
        reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt() == 200 && bytes.size() <= 2 * 1024 * 1024;
    reply->deleteLater();
    UniValue value;
    if(!ok || !value.read(bytes.toStdString())) throw std::runtime_error("network");
    return value;
}
}
#endif
