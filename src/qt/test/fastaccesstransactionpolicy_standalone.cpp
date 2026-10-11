#include <qt/fastaccesstransactionpolicy.h>
#include <cassert>
int main() {
    CMutableTransaction original;
    original.vin.emplace_back(COutPoint(uint256S("01"),0));
    original.vout.emplace_back(100,CScript() << OP_TRUE);
    original.vout.emplace_back(50,CScript() << OP_FALSE);
    assert(FastAccessPolicy::PreviousMatches(original,COutPoint(original.GetHash(),0)));
    assert(!FastAccessPolicy::PreviousMatches(original,COutPoint(original.GetHash(),2)));
    assert(!FastAccessPolicy::PreviousMatches(original,COutPoint(uint256S("02"),0)));
    auto changed = original;
    changed.vin[0].scriptSig = CScript() << std::vector<unsigned char>{1,2,3};
    assert(FastAccessPolicy::SameTemplate(original,changed));
    changed.vout[0].nValue++;
    assert(!FastAccessPolicy::SameTemplate(original,changed));
    changed=original; changed.vout[1].scriptPubKey=CScript()<<OP_TRUE;
    assert(!FastAccessPolicy::SameTemplate(original,changed));
    changed=original; changed.vin[0].prevout.n++;
    assert(!FastAccessPolicy::SameTemplate(original,changed));
    changed=original; changed.vin[0].nSequence--;
    assert(!FastAccessPolicy::SameTemplate(original,changed));
    changed=original; changed.nLockTime++;
    assert(!FastAccessPolicy::SameTemplate(original,changed));
    changed=original; changed.nVersion++;
    assert(!FastAccessPolicy::SameTemplate(original,changed));
    changed=original; changed.vout.pop_back();
    assert(!FastAccessPolicy::SameTemplate(original,changed));
}
