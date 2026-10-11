#include <qt/fastaccess.h>
#include <qt/fastaccesspolicy.h>
#include <qt/fastaccesstransactionpolicy.h>
#include <qt/fastaccessnetwork.h>
#include <qt/walletmodel.h>
#include <interfaces/node.h>
#include <interfaces/wallet.h>
#include <chainparams.h>
#include <core_io.h>
#include <key_io.h>
#include <primitives/transaction.h>
#include <script/standard.h>
#include <util/strencodings.h>
#include <util/system.h>
#include <univalue.h>
#include <QDialog>
#include <QComboBox>
#include <QCryptographicHash>
#include <QEventLoop>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QMessageBox>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPointer>
#include <QPushButton>
#include <QSettings>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>
#include <set>
#include <stdexcept>

namespace {
using FastAccessNetwork::Request;
class FastDialog : public QDialog {
public:
    bool busy = false;
    using QDialog::QDialog;
    void reject() override { if(!busy) QDialog::reject(); }
};

UniValue Rpc(QNetworkAccessManager& manager, const char* method, const UniValue& params)
{
    UniValue request(UniValue::VOBJ); request.pushKV("jsonrpc", "2.0"); request.pushKV("id", "zhc-fast-access");
    request.pushKV("method", method); request.pushKV("params", params);
    const auto reply = Request(manager, "https://rpc.zeroscan.st", QByteArray::fromStdString(request.write()));
    if(!reply.isObject() || !reply["error"].isNull() || reply["id"].get_str() != "zhc-fast-access")
        throw std::runtime_error("rpc");
    return reply["result"];
}
UniValue Params(std::initializer_list<UniValue> values)
{
    UniValue params(UniValue::VARR); for(const auto& value : values) params.push_back(value); return params;
}
void CheckRemoteChain(QNetworkAccessManager& manager)
{
    const auto info = Rpc(manager,"getblockchaininfo",Params({}));
    const auto genesis = Rpc(manager,"getblockhash",Params({UniValue(0)}));
    if(!info.isObject() || info["chain"].get_str()!="main" ||
       !info["initialblockdownload"].isBool() || info["initialblockdownload"].get_bool() ||
       info["blocks"].get_int64()<=0 || genesis.get_str()!=::Params().GenesisBlock().GetHash().GetHex())
        throw std::runtime_error("remote network or sync");
}
CAmount Amount(const UniValue& value)
{
    CAmount amount;
    if((!value.isNum() && !value.isStr()) || !FastAccessPolicy::ParseAmount(value.getValStr(), amount))
        throw std::runtime_error("amount");
    return amount;
}
QString WalletScope(WalletModel* model)
{
    const QByteArray identity = QByteArray::fromStdString(GetDataDir().string()) + '\0' +
        QByteArray::fromStdString(::Params().NetworkIDString()) + '\0' + QByteArray::fromStdString(model->wallet().getWalletName());
    return "fastAccess/" + QString::fromLatin1(QCryptographicHash::hash(identity,QCryptographicHash::Sha256).toHex());
}
QString ReservationKey(WalletModel* model, const COutPoint& point)
{
    return WalletScope(model) + "/reserved/" + QString::fromStdString(point.hash.GetHex()) + "_" + QString::number(point.n);
}
struct Input { COutPoint point; CTxOut output; };
void CheckUnspent(QNetworkAccessManager& manager, const Input& input)
{
    const auto coin = Rpc(manager, "gettxout", Params({UniValue(input.point.hash.GetHex()), UniValue(static_cast<int64_t>(input.point.n)), UniValue(true)}));
    if(!coin.isObject() || coin["confirmations"].get_int64() < 1 || Amount(coin["value"]) != input.output.nValue ||
       coin["scriptPubKey"]["hex"].get_str() != HexStr(input.output.scriptPubKey)) throw std::runtime_error("spent");
}

}

void RestoreFastAccessReservations(WalletModel* model)
{
    if(!model) return;
    QSettings settings; const QString prefix = WalletScope(model) + "/reserved";
    settings.beginGroup(prefix); const auto keys = settings.childKeys(); settings.endGroup();
    for(const auto& key : keys) {
        const auto parts = key.split('_'); bool ok = false;
        const uint n = parts.size()==2 ? parts[1].toUInt(&ok) : 0;
        if(!ok || parts[0].size()!=64 || !IsHex(parts[0].toStdString())) continue;
        const COutPoint point(uint256S(parts[0].toStdString()),n);
        const auto coins = model->wallet().getCoins({point});
        if(coins.size()==1 && coins[0].is_spent) {
            model->wallet().unlockCoin(point); settings.remove(prefix + "/" + key);
        } else model->wallet().lockCoin(point);
    }
}

void ShowFastAccess(QWidget* parent, WalletModel* model)
{
    QString language = QString::fromStdString(gArgs.GetArg("-lang", QSettings().value("language", QLocale::system().name()).toString().toStdString()));
    const bool ru = language.startsWith("ru");
    auto text = [ru](const char* en, const char* russian) { return QString::fromUtf8(ru ? russian : en); };
    if(!model || Params().NetworkIDString() != "main") {
        QMessageBox::information(parent, text("Fast transfers", "Быстрые переводы"),
            !model ? text("Open a wallet first.", "Сначала откройте кошелёк.") :
            text("zeroscan fast access is available only on the main network. Use the normal wallet on this test network.",
                 "Быстрый доступ через zeroscan доступен только в основной сети. В тестовой сети используйте обычный кошелёк."));
        return;
    }
    RestoreFastAccessReservations(model);
    QPointer<WalletModel> wallet(model);
    FastDialog dialog(parent); dialog.setWindowTitle(text("Send while synchronizing", "Отправка во время синхронизации"));
    dialog.setMinimumWidth(560);
    auto layout = new QVBoxLayout(&dialog);
    auto notice = new QLabel(text(
        "Optional access using zeroscan. Your source address is sent to zeroscan; keys remain in this wallet. Remote data is not locally confirmed. Ordinary synchronization continues independently. Only confirmed ordinary ZHC outputs are supported; staking rewards and tokens are excluded.",
        "Быстрый доступ через zeroscan. Адрес отправителя передаётся zeroscan, ключи остаются в кошельке. Удалённые данные ещё не проверены локальной цепочкой. Обычная синхронизация продолжается независимо. Доступны только подтверждённые обычные выходы ZHC, без наград стейкинга и токенов."));
    notice->setWordWrap(true); layout->addWidget(notice);
    auto form = new QFormLayout; layout->addLayout(form);
    auto source = new QLineEdit; auto destination = new QLineEdit; auto amount = new QLineEdit; auto fee = new QLineEdit("0.01");
    form->addRow(text("Your source address", "Ваш адрес отправителя"),source);
    form->addRow(text("Recipient", "Получатель"),destination);
    form->addRow(text("Amount, ZHC", "Сумма, ZHC"),amount);
    form->addRow(text("Fee, ZHC", "Комиссия, ZHC"),fee);
    auto status = new QLabel; status->setWordWrap(true); status->setTextInteractionFlags(Qt::TextSelectableByMouse); layout->addWidget(status);
    auto send = new QPushButton(text("Check and prepare", "Проверить и подготовить")); layout->addWidget(send);
    QNetworkAccessManager manager(&dialog);
    QObject::connect(send, &QPushButton::clicked, &dialog, [&] {
        if(!wallet) return;
        dialog.busy = true; send->setEnabled(false);
        for(auto edit : {source,destination,amount,fee}) edit->setEnabled(false);
        std::vector<Input> inputs; FastAccessPolicy::SignedExposure exposure; bool reserved = false;
        QString txid; QString pendingKey;
        try {
            const auto from = DecodeDestination(source->text().trimmed().toStdString());
            const auto to = DecodeDestination(destination->text().trimmed().toStdString());
            CAmount pay, fees, target;
            if(!IsValidDestination(from) || !IsValidDestination(to) || !wallet->wallet().isSpendable(from) ||
               !FastAccessPolicy::ParseAmount(amount->text().toStdString(),pay) || pay <= 0 ||
               !FastAccessPolicy::ParseAmount(fee->text().toStdString(),fees) || fees <= 0 || fees > COIN ||
               !FastAccessPolicy::Add(pay,fees,target)) {
                status->setText(text("Check addresses and positive amounts (up to eight decimals; fee at most 1 ZHC).", "Проверьте адреса и положительные суммы (до восьми знаков после точки; комиссия не более 1 ZHC)."));
                throw std::logic_error("input");
            }
            status->setText(text("Checking current remote outputs…", "Проверка актуальных выходов…"));
            CheckRemoteChain(manager);
            const auto rows = Request(manager,"https://ws.zeroscan.st/address/" + QString::fromStdString(EncodeDestination(from)) + "/utxo");
            if(!rows.isArray() || rows.size() > 1000) throw std::runtime_error("utxo");
            CAmount total = 0; std::set<COutPoint> seen;
            for(size_t i = 0; i < rows.size() && i < 64 && total < target; ++i) {
                const auto& row = rows[i];
                const std::string hash = row["transactionId"].get_str();
                const int64_t n = row["outputIndex"].get_int64();
                if(hash.size() != 64 || !IsHex(hash) || n < 0 || n > 0xffffffffLL) throw std::runtime_error("outpoint");
                const COutPoint point(uint256S(hash),static_cast<uint32_t>(n));
                if(!seen.insert(point).second) throw std::runtime_error("duplicate");
                if(!wallet) throw std::runtime_error("wallet");
                if(wallet->wallet().isLockedCoin(point) || QSettings().contains(ReservationKey(wallet,point))) continue;
                CMutableTransaction previous;
                const auto raw = Rpc(manager,"getrawtransaction",Params({UniValue(hash),UniValue(false)}));
                if(!DecodeHexTx(previous,raw.get_str()) || !FastAccessPolicy::PreviousMatches(previous,point)) throw std::runtime_error("previous");
                const CTransaction immutable(previous);
                if(immutable.IsCoinBase() || immutable.IsCoinStake()) continue;
                if(!wallet) throw std::runtime_error("wallet");
                const auto output = previous.vout[point.n]; CTxDestination owner; txnouttype kind; std::vector<std::vector<unsigned char>> solutions;
                kind = Solver(output.scriptPubKey,solutions);
                if((kind != TX_PUBKEYHASH && kind != TX_PUBKEY) ||
                   !ExtractDestination(output.scriptPubKey,owner) || owner != from || !wallet->wallet().isSpendable(owner) ||
                   output.nValue <= 0 || !MoneyRange(output.nValue)) continue;
                Input input{point,output}; CheckUnspent(manager,input);
                if(!FastAccessPolicy::Add(total,output.nValue,total)) throw std::runtime_error("overflow");
                inputs.push_back(input);
                if(inputs.size() >= 16 && total < target) break;
            }
            if(total < target) {
                status->setText(text("Not enough verified ordinary outputs (maximum 16 inputs). Wait for full synchronization or use a smaller amount.", "Недостаточно проверенных обычных выходов (не более 16 входов). Дождитесь синхронизации или уменьшите сумму."));
                throw std::logic_error("balance");
            }
            CMutableTransaction tx; for(const auto& input : inputs) tx.vin.emplace_back(input.point);
            tx.vout.emplace_back(pay,GetScriptForDestination(to));
            const CAmount change = total - target;
            // Return change to the explicitly selected owned source, never a remote address.
            if(change) tx.vout.emplace_back(change,GetScriptForDestination(from));
            const QString summary = text("Recipient: %1\nAmount: %2 ZHC\nFee: %3 ZHC\nChange to your source: %4 ZHC\nVerified available inputs: %5 ZHC\n\nSign locally and send?", "Получатель: %1\nСумма: %2 ZHC\nКомиссия: %3 ZHC\nСдача на ваш адрес: %4 ZHC\nПроверенные входы: %5 ZHC\n\nПодписать локально и отправить?")
                .arg(QString::fromStdString(EncodeDestination(to))).arg(QString::fromStdString(FastAccessPolicy::Decimal(pay)))
                .arg(QString::fromStdString(FastAccessPolicy::Decimal(fees))).arg(QString::fromStdString(FastAccessPolicy::Decimal(change)))
                .arg(QString::fromStdString(FastAccessPolicy::Decimal(total)));
            if(QMessageBox::question(&dialog,dialog.windowTitle(),summary,QMessageBox::Yes|QMessageBox::No,QMessageBox::No) != QMessageBox::Yes) {
                status->setText(text("Cancelled. Synchronization continues.", "Отменено. Синхронизация продолжается.")); throw std::logic_error("cancel");
            }
            if(!wallet) throw std::runtime_error("wallet");
            // Recheck after human confirmation; remote data must never be a reusable balance cache.
            for(const auto& input : inputs) {
                CheckUnspent(manager,input);
                if(!wallet) throw std::runtime_error("wallet");
                if(wallet->wallet().isLockedCoin(input.point) || QSettings().contains(ReservationKey(wallet,input.point))) throw std::runtime_error("reserved");
            }
            CheckRemoteChain(manager);
            if(!wallet) throw std::runtime_error("wallet");
            for(const auto& input : inputs) wallet->wallet().lockCoin(input.point);
            reserved = true;
            UniValue prevouts(UniValue::VARR);
            for(const auto& input : inputs) {
                UniValue prev(UniValue::VOBJ); prev.pushKV("txid",input.point.hash.GetHex()); prev.pushKV("vout",static_cast<int64_t>(input.point.n));
                prev.pushKV("scriptPubKey",HexStr(input.output.scriptPubKey));
                prev.pushKV("amount",UniValue(UniValue::VNUM,FastAccessPolicy::Decimal(input.output.nValue))); prevouts.push_back(prev);
            }
            const std::string uri = "/wallet/" + QUrl::toPercentEncoding(QString::fromStdString(wallet->wallet().getWalletName())).toStdString();
            UniValue signedResult;
            {
                auto unlock = wallet->requestUnlock();
                if(!wallet || !unlock.isValid()) throw std::runtime_error("locked");
                signedResult = wallet->node().executeRpc("signrawtransactionwithwallet",Params({UniValue(EncodeHexTx(CTransaction(tx))),prevouts,UniValue("ALL")}),uri);
            } // Restore encryption lock before performing any remote request.
            CMutableTransaction signedTx;
            if(!signedResult["complete"].get_bool() || !DecodeHexTx(signedTx,signedResult["hex"].get_str()) || !FastAccessPolicy::SameTemplate(tx,signedTx)) throw std::runtime_error("signature");
            const auto hex = EncodeHexTx(CTransaction(signedTx)); txid = QString::fromStdString(signedTx.GetHash().GetHex());
            // Persist BEFORE ANY signed-byte exposure, including testmempoolaccept.
            // A remote preflight server could broadcast these bytes even on error.
            QSettings settings;
            pendingKey = WalletScope(wallet) + "/pending/" + txid;
            settings.setValue(pendingKey,QString::fromStdString(hex));
            for(const auto& input : inputs) settings.setValue(ReservationKey(wallet,input.point),txid);
            settings.sync(); if(settings.status()!=QSettings::NoError) throw std::runtime_error("persistence");
            exposure.MarkPersisted();
            if(!exposure.BeginRemoteRequest()) throw std::runtime_error("not persisted");
            UniValue txs(UniValue::VARR); txs.push_back(hex);
            const auto acceptance = Rpc(manager,"testmempoolaccept",Params({txs}));
            if(!acceptance.isArray() || acceptance.size()!=1 || acceptance[0]["txid"].get_str()!=signedTx.GetHash().GetHex() || !acceptance[0]["allowed"].get_bool()) throw std::runtime_error("preflight");
            const auto result = Rpc(manager,"sendrawtransaction",Params({UniValue(hex)}));
            if(result.get_str()!=signedTx.GetHash().GetHex()) throw std::runtime_error("broadcast");
            status->setText(text("Accepted by remote node: %1\nAwait block confirmation. Local history will reconcile during synchronization.", "Принято удалённой нодой: %1\nОжидается подтверждение блоком. Локальная история обновится при синхронизации.").arg(txid));
        } catch(const std::logic_error&) {
            // Validation/cancellation already has a specific message.
        } catch(...) {
            status->setText(!exposure.MayRelease() ? text("Broadcast result is uncertain. Do not repeat this payment. Check transaction %1 on zeroscan; its inputs remain reserved.", "Результат отправки неизвестен. Не повторяйте платёж. Проверьте транзакцию %1 на zeroscan; её входы остаются зарезервированы.").arg(txid) :
                text("Fast transfer unavailable or validation failed. No payment was broadcast. Ordinary peer synchronization continues; retry later or use the normal wallet after synchronization.", "Быстрый перевод недоступен или проверка не пройдена. Платёж не отправлен. Обычная синхронизация с пирами продолжается; повторите позже либо используйте обычный кошелёк после синхронизации."));
        }
        if(exposure.MayRelease() && !pendingKey.isEmpty()) QSettings().remove(pendingKey);
        if(reserved && exposure.MayRelease() && wallet) {
            for(const auto& input : inputs) { wallet->wallet().unlockCoin(input.point); QSettings().remove(ReservationKey(wallet,input.point)); }
        }
        dialog.busy = false; send->setEnabled(exposure.MayRelease());
        for(auto edit : {source,destination,amount,fee}) edit->setEnabled(exposure.MayRelease());
    });
    auto pending = new QComboBox; layout->addWidget(pending);
    QSettings saved; saved.beginGroup(WalletScope(model) + "/pending");
    for(const auto& id : saved.childKeys()) pending->addItem(id,saved.value(id));
    saved.endGroup();
    auto check = new QPushButton(text("Check saved transaction", "Проверить сохранённую транзакцию"));
    auto retry = new QPushButton(text("Rebroadcast the same signed transaction", "Повторить отправку той же подписанной транзакции"));
    layout->addWidget(check); layout->addWidget(retry);
    pending->setVisible(pending->count()>0); check->setVisible(pending->count()>0); retry->setVisible(pending->count()>0);
    auto recover = [&](bool rebroadcast) {
        if(dialog.busy || !wallet || pending->currentIndex()<0) return;
        dialog.busy = true; send->setEnabled(false); check->setEnabled(false); retry->setEnabled(false);
        try {
            CMutableTransaction tx;
            const auto id = pending->currentText().toStdString();
            const auto hex = pending->currentData().toString().toStdString();
            if(!DecodeHexTx(tx,hex) || tx.GetHash().GetHex()!=id) throw std::runtime_error("stored transaction");
            if(rebroadcast) {
                if(QMessageBox::question(&dialog,dialog.windowTitle(),text("Send exactly this previously signed transaction again? No new payment will be created.", "Повторно отправить именно эту ранее подписанную транзакцию? Новый платёж создан не будет."),QMessageBox::Yes|QMessageBox::No,QMessageBox::No)==QMessageBox::Yes) {
                    const auto result = Rpc(manager,"sendrawtransaction",Params({UniValue(hex)}));
                    if(result.get_str()!=id) throw std::runtime_error("broadcast");
                    status->setText(text("Same transaction accepted: ", "Та же транзакция принята: ") + pending->currentText());
                }
            } else {
                const auto result = Rpc(manager,"getrawtransaction",Params({UniValue(id),UniValue(true)}));
                if(result["txid"].get_str()!=id) throw std::runtime_error("lookup");
                status->setText(text("Remote confirmations: %1. Local synchronization continues.", "Подтверждений у удалённой ноды: %1. Локальная синхронизация продолжается.").arg(result["confirmations"].isNum() ? result["confirmations"].get_int64() : 0));
                RestoreFastAccessReservations(wallet);
            }
        } catch(...) {
            status->setText(text("Could not verify the result. Reservations are retained; ordinary synchronization continues. Never create a replacement payment until the original outcome is known.", "Не удалось проверить результат. Резервы сохранены, обычная синхронизация продолжается. Не создавайте повторный платёж, пока результат исходного неизвестен."));
        }
        dialog.busy=false; send->setEnabled(true); check->setEnabled(true); retry->setEnabled(true);
    };
    QObject::connect(check,&QPushButton::clicked,&dialog,[&]{recover(false);});
    QObject::connect(retry,&QPushButton::clicked,&dialog,[&]{recover(true);});
    dialog.exec();
}
