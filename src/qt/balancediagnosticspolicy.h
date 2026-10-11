#ifndef ZHC_QT_BALANCEDIAGNOSTICSPOLICY_H
#define ZHC_QT_BALANCEDIAGNOSTICSPOLICY_H
#include <QJsonObject>
#include <QString>
#include <QRegularExpression>
#include <cmath>
namespace BalanceDiagnosticsPolicy {
inline QJsonObject explorerFields(const QJsonObject& input, bool info) {
    QJsonObject output;
    if(info) {
        const auto height = input.value("height");
        if(height.isDouble() && height.toDouble() >= 0 && height.toDouble() <= 2147483647 && std::floor(height.toDouble()) == height.toDouble()) output.insert("height", height);
    } else {
        static const QRegularExpression integer("^-?[0-9]{1,20}$");
        for(const auto& key : {"balance", "staking", "mature", "unconfirmed", "totalReceived", "totalSent"}) {
            const auto value = input.value(key);
            // Explorer uses decimal strings in satoshi. Reject floating values rather than round them.
            if(value.isString() && integer.match(value.toString()).hasMatch() && (QString(key) == "unconfirmed" || !value.toString().startsWith('-'))) output.insert(key, value);
        }
    }
    return output;
}
inline QJsonObject comparison(const QJsonObject& local, const QJsonObject& explorer) {
    QJsonObject result{{"sameBlockProven", false}, {"balanceAutomaticallyCorrected", false}};
    if(local.value("status") != "ok" || explorer.value("status") != "ok" || !local.contains("height") || !explorer.value("data").toObject().contains("height")) {
        result.insert("status", "insufficient_data"); return result;
    }
    const int a = local.value("height").toInt(-1), b = explorer.value("data").toObject().value("height").toInt(-1);
    result.insert("localHeight", a); result.insert("explorerHeight", b);
    result.insert("status", a < 0 || b < 0 ? "insufficient_data" : a < b ? "node_behind" : a > b ? "explorer_behind" : "same_height_hash_not_verified");
    result.insert("walletRescanning", local.value("rescanning").toBool());
    result.insert("walletAtCurrentBlock", local.contains("blockHash") && local.value("blockHash") == local.value("walletLastProcessedBlock"));
    return result;
}
}
#endif
