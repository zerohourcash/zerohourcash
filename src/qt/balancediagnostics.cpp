#include <qt/balancediagnostics.h>
#include <qt/balancediagnosticspolicy.h>
#include <qt/clientmodel.h>
#include <qt/walletmodel.h>
#include <interfaces/wallet.h>
#include <interfaces/node.h>
#include <univalue.h>
#include <QApplication>
#include <QThread>
#include <chainparams.h>
#include <clientversion.h>
#include <util/system.h>
#include <QSettings>
#include <QLocale>
#include <key_io.h>
#include <QCheckBox>
#include <QDateTime>
#include <QDialog>
#include <QDialogButtonBox>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QLabel>
#include <QLineEdit>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSysInfo>
#include <QTimer>
#include <QUuid>
#include <QVBoxLayout>
#include <functional>

class BalanceReportWorker : public QThread {
public:
    std::unique_ptr<interfaces::Wallet> wallet;
    std::string address;
    QJsonObject result;
    void run() override {
        try {
            UniValue report;
            if(wallet && wallet->tryGetBalanceDiagnostics(report, address))
                result = QJsonDocument::fromJson(QByteArray::fromStdString(report.write())).object();
            else result = QJsonObject{{"status", wallet ? "busy_retry_later" : "no_wallet"}};
        } catch (...) { result = QJsonObject{{"status", "collection_failed"}}; }
    }
};

// This manual report is deliberately separate from the automatic, address-free outbox.
// All public addresses are explicitly entered and consented to; no wallet/key enumeration.
void ShowBalanceDiagnostics(QWidget* parent, ClientModel* client, WalletModel* wallet)
{
    QString language = QSettings().value("language", QLocale::system().name()).toString();
    if(language.isEmpty()) language = QLocale::system().name();
    language = QString::fromStdString(gArgs.GetArg("-lang", language.toStdString()));
    const bool ru = language.startsWith("ru");
    auto text = [ru](const char* en, const char* russian) { return QString::fromUtf8(ru ? russian : en); };
    QDialog dialog(parent);
    dialog.setWindowTitle(text("Balance diagnostics", "Диагностика баланса"));
    dialog.resize(850, 620);
    auto layout = new QVBoxLayout(&dialog);
    auto explanation = new QLabel(text(
        "Collect a report, review it, then send it to wallet.zeroscan.st. The address is shared with zeroscan when collecting. Public transaction IDs and amounts for that address are included. Keys, passwords and wallet files are never included.",
        "Соберите отчёт, просмотрите и отправьте на wallet.zeroscan.st. При сборе указанный адрес передаётся zeroscan. Отчёт включает публичные номера транзакций и суммы по этому адресу. Ключи, пароли и файлы кошелька не включаются."));
    explanation->setWordWrap(true); layout->addWidget(explanation);
    auto address = new QLineEdit(&dialog);
    address->setPlaceholderText(text("Address with the balance discrepancy (optional)", "Адрес с расхождением баланса (необязательно)"));
    layout->addWidget(address);
    auto status = new QLabel(&dialog); status->setWordWrap(true); layout->addWidget(status);
    auto preview = new QPlainTextEdit(&dialog); preview->setReadOnly(true); layout->addWidget(preview);
    auto buttons = new QDialogButtonBox(QDialogButtonBox::Close, &dialog); layout->addWidget(buttons);
    auto collect = buttons->addButton(text("Collect report", "Собрать отчёт"), QDialogButtonBox::ActionRole);
    auto send = buttons->addButton(text("Send diagnostic data", "Отправить диагностические данные"), QDialogButtonBox::ActionRole);
    send->setEnabled(false);
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    QNetworkAccessManager network;
    QJsonObject payload, diagnostics;
    int pending = 0;
    bool uploading = false;
    BalanceReportWorker* worker = nullptr;
    auto refresh = [&] { payload.insert("diagnostics", diagnostics); preview->setPlainText(QString::fromUtf8(QJsonDocument(payload).toJson(QJsonDocument::Indented))); };
    auto finish = [&] {
        if(--pending != 0) return;
        diagnostics.insert("comparison", BalanceDiagnosticsPolicy::comparison(diagnostics.value("local").toObject(), diagnostics.value("explorerInfo").toObject()));
        refresh(); collect->setEnabled(true); address->setEnabled(true); send->setEnabled(true);
        status->setText(text("Report ready. Address and whole-wallet balances have different scopes; incomplete data is marked in the report.", "Отчёт готов. Баланс адреса и всего кошелька имеют разный охват; неполные данные отмечены в отчёте."));
    };
    auto get = [&](const QString& field, const QString& path) {
        ++pending;
        QNetworkRequest request(QUrl("https://ws.zeroscan.st" + path));
        request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
        request.setAttribute(QNetworkRequest::CacheLoadControlAttribute, QNetworkRequest::AlwaysNetwork);
        auto reply = network.get(request);
        reply->setReadBufferSize(512 * 1024 + 1);
        // Bound both transfer size and lifetime; abort instead of retaining arbitrary server text.
        QObject::connect(reply, &QNetworkReply::downloadProgress, reply, [reply](qint64 received, qint64) { if(received > 512 * 1024) reply->abort(); });
        QTimer::singleShot(10000, reply, [reply] { if(reply->isRunning()) reply->abort(); });
        QObject::connect(reply, &QNetworkReply::finished, &dialog, [&, reply, field] {
            const int http = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
            QJsonObject result{{"httpStatus", http}, {"timeUtc", QDateTime::currentDateTimeUtc().toString(Qt::ISODate)}};
            QJsonParseError parse;
            auto document = QJsonDocument::fromJson(reply->readAll(), &parse);
            if(reply->error() == QNetworkReply::NoError && http == 200 && parse.error == QJsonParseError::NoError && document.isObject()) {
                const auto selected = BalanceDiagnosticsPolicy::explorerFields(document.object(), field == "explorerInfo");
                result.insert("status", selected.contains(field == "explorerInfo" ? "height" : "balance") ? "ok" : "invalid_schema");
                result.insert("data", selected);
            } else {
                result.insert("status", "unavailable");
                result.insert("networkError", int(reply->error()));
            }
            diagnostics.insert(field, result);
            reply->deleteLater();
            finish();
        });
    };
    QObject::connect(collect, &QPushButton::clicked, &dialog, [&] {
        const QString publicAddress = address->text().trimmed();
        if(!publicAddress.isEmpty() && !IsValidDestinationString(publicAddress.toStdString())) {
            status->setText(text("Invalid address for this network.", "Некорректный адрес для выбранной сети.")); return;
        }
        collect->setEnabled(false); send->setEnabled(false); address->setEnabled(false);
        diagnostics = QJsonObject{{"reason", "zhc_node_balance_diagnostics"}, {"reportId", QUuid::createUuid().toString()},
            {"timeUtc", QDateTime::currentDateTimeUtc().toString(Qt::ISODate)},
            {"network", QString::fromStdString(Params().NetworkIDString())},
            {"explorerSource", "https://ws.zeroscan.st"},
            {"coverage", "wallet_totals_and_explicit_address_outputs; maximum_100_output_details; bounded_scan; no_snapshot_provenance; no_full_history"}};
        payload = QJsonObject{{"version", 1}, {"message", "ZHCASH manual balance diagnostics"},
            {"client", QJsonObject{{"kind", "zhc-node"}, {"version", QString::fromStdString(FormatFullVersion())},
                {"os", QSysInfo::productType()}, {"osVersion", QSysInfo::productVersion()}, {"arch", QSysInfo::currentCpuArchitecture()}}}};
        if(client) {
            diagnostics.insert("connections", client->getNumConnections());
            diagnostics.insert("headerHeight", client->getHeaderTipHeight());
            diagnostics.insert("blockSource", int(client->getBlockSource()));
        }
        worker = new BalanceReportWorker;
        if(wallet) for(auto& candidate : wallet->node().getWallets()) {
            if(candidate->getWalletName() == wallet->getWalletName().toStdString()) {
                worker->wallet = std::move(candidate); break;
            }
        }
        worker->address = publicAddress.toStdString();
        ++pending;
        auto job = worker;
        QObject::connect(job, &QThread::finished, &dialog, [&, job] {
            diagnostics.insert("local", job->result); worker = nullptr; finish();
        });
        QObject::connect(job, &QThread::finished, job, &QObject::deleteLater);
        QObject::connect(qApp, &QCoreApplication::aboutToQuit, job, [job] { job->wait(); });
        if(Params().NetworkIDString() == "main") {
            get("explorerInfo", "/info");
            if(!publicAddress.isEmpty()) {
                diagnostics.insert("publicAddress", publicAddress);
                get("explorerAddress", "/address/" + publicAddress);
            }
        }
        if(Params().NetworkIDString() != "main") diagnostics.insert("explorerStatus", "not_queried_non_mainnet");
        refresh();
        status->setText(text("Collecting diagnostic data…", "Сбор диагностических данных…"));
        job->start();
    });
    QObject::connect(address, &QLineEdit::textChanged, &dialog, [&] { send->setEnabled(false); });
    QObject::connect(send, &QPushButton::clicked, &dialog, [&] {
        if(pending || uploading) return;
        const auto data = QJsonDocument(payload).toJson(QJsonDocument::Compact);
        if(data.size() > 90 * 1024) return;
        uploading = true; collect->setEnabled(false); send->setEnabled(false); address->setEnabled(false);
        QNetworkRequest request(QUrl("https://wallet.zeroscan.st/feedback"));
        request.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
        request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
        auto reply = network.post(request, data);
        reply->setReadBufferSize(8192);
        QTimer::singleShot(15000, reply, [reply] { if(reply->isRunning()) reply->abort(); });
        status->setText(text("Sending…", "Отправка…"));
        QObject::connect(reply, &QNetworkReply::finished, &dialog, [&, reply] {
            const int http = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
            const auto body = QJsonDocument::fromJson(reply->readAll()).object();
            const bool ok = reply->error() == QNetworkReply::NoError && http >= 200 && http < 300 && body.value("ok").toBool();
            status->setText(ok ? text("Server accepted the report. Report ID: ", "Сервер принял отчёт. Номер отчёта: ") + diagnostics.value("reportId").toString() : text("Delivery was not confirmed. You can retry. HTTP: ", "Доставка не подтверждена. Можно повторить отправку. HTTP: ") + QString::number(http));
            uploading = false; collect->setEnabled(true); address->setEnabled(true); send->setEnabled(!ok);
            reply->deleteLater();
        });
    });
    dialog.exec();
    if(worker) QObject::disconnect(worker, nullptr, &dialog, nullptr);
    // Network manager is destroyed before captured UI/report state; no callbacks outlive this dialog.
    for(auto reply : network.findChildren<QNetworkReply*>()) { QObject::disconnect(reply, nullptr, &dialog, nullptr); reply->abort(); }
}
