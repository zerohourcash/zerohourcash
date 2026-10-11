#ifndef BITCOIN_QT_FASTACCESSTRANSACTIONPOLICY_H
#define BITCOIN_QT_FASTACCESSTRANSACTIONPOLICY_H
#include <primitives/transaction.h>
namespace FastAccessPolicy {
inline bool PreviousMatches(const CMutableTransaction& previous, const COutPoint& point)
{
    return previous.GetHash() == point.hash && point.n < previous.vout.size() &&
        previous.vout[point.n].nValue > 0 && MoneyRange(previous.vout[point.n].nValue);
}
inline bool SameTemplate(const CMutableTransaction& a, const CMutableTransaction& b)
{
    if(a.nVersion != b.nVersion || a.nLockTime != b.nLockTime || a.vin.size() != b.vin.size() || a.vout.size() != b.vout.size()) return false;
    for(size_t i = 0; i < a.vin.size(); ++i)
        if(a.vin[i].prevout != b.vin[i].prevout || a.vin[i].nSequence != b.vin[i].nSequence) return false;
    for(size_t i = 0; i < a.vout.size(); ++i)
        if(a.vout[i].nValue != b.vout[i].nValue || a.vout[i].scriptPubKey != b.vout[i].scriptPubKey) return false;
    return true;
}
}
#endif
