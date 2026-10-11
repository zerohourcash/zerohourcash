#include <qt/balancediagnosticspolicy.h>
#include <cassert>
int main() {
    using namespace BalanceDiagnosticsPolicy;
    auto data = explorerFields({{"balance", "999999999999999999"}, {"staking", "100"}, {"unconfirmed", "-20"}, {"privateKey", "must_not_leave"}, {"mature", 12.75}}, false);
    assert(data.value("balance").toString() == "999999999999999999");
    assert(data.value("unconfirmed").toString() == "-20");
    assert(!data.contains("privateKey") && !data.contains("mature"));
    assert(explorerFields({{"height", -1}}, true).isEmpty());
    assert(explorerFields({{"height", 1.5}}, true).isEmpty());
    assert(explorerFields({{"balance", "1e3"}}, false).isEmpty());
    QJsonObject local{{"status", "ok"}, {"height", 100}, {"blockHash", "abc"}, {"walletLastProcessedBlock", "def"}, {"rescanning", true}};
    QJsonObject remote{{"status", "ok"}, {"data", QJsonObject{{"height", 101}}}};
    assert(comparison(local, remote).value("status") == "node_behind");
    remote.insert("data", QJsonObject{{"height", 99}});
    assert(comparison(local, remote).value("status") == "explorer_behind");
    remote.insert("data", QJsonObject{{"height", 100}});
    auto result = comparison(local, remote);
    assert(result.value("status") == "same_height_hash_not_verified");
    assert(!result.value("sameBlockProven").toBool());
    assert(!result.value("walletAtCurrentBlock").toBool());
    remote.insert("status", "unavailable");
    assert(comparison(local, remote).value("status") == "insufficient_data");
    assert(comparison(local, {}).value("status") == "insufficient_data");
}
