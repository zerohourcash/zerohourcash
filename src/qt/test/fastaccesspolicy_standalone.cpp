#include <qt/fastaccesspolicy.h>
#include <cassert>
int main() {
    FastAccessPolicy::SignedExposure preflight;
    assert(preflight.MayRelease());
    assert(!preflight.BeginRemoteRequest()); // durable write failure blocks exposure
    assert(preflight.MayRelease());
    preflight.MarkPersisted();
    assert(preflight.MayRelease()); // locally persisted, no bytes transmitted yet
    assert(preflight.BeginRemoteRequest()); // BEFORE testmempoolaccept network call
    assert(!preflight.MayRelease()); // preflight timeout/rejection cannot unlock
    assert(preflight.BeginRemoteRequest()); // same bytes can be broadcast/retried
    assert(!preflight.MayRelease()); // exposure is irreversible
    CAmount n = 77;
    for(const auto& s : {"", "-1", "+1", "1e3", ".1", "1.", "1,5", "1 000", "0.000000001", "10000000000.00000001", "999999999999999999999999"})
        assert(!FastAccessPolicy::ParseAmount(s,n));
    assert(FastAccessPolicy::ParseAmount("0.00000001",n) && n == 1);
    assert(FastAccessPolicy::ParseAmount("10000000000",n) && n == MAX_MONEY);
    assert(FastAccessPolicy::ParseAmount("123456789.12345678",n) && n == 12345678912345678LL);
    assert(FastAccessPolicy::Decimal(n) == "123456789.12345678");
    assert(!FastAccessPolicy::Add(MAX_MONEY,1,n));
    assert(!FastAccessPolicy::Add(-1,1,n));
    assert(FastAccessPolicy::Add(1,2,n) && n == 3);
}
