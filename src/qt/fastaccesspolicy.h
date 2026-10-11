#ifndef BITCOIN_QT_FASTACCESSPOLICY_H
#define BITCOIN_QT_FASTACCESSPOLICY_H
#include <amount.h>
#include <string>
namespace FastAccessPolicy {
// A preflight endpoint receives a fully spendable transaction too. Once signed
// bytes leave this process, any error/rejection is ambiguous and locks must stay.
class SignedExposure {
    bool persisted = false;
    bool exposed = false;
public:
    void MarkPersisted() { persisted = true; }
    bool BeginRemoteRequest() {
        if(!persisted) return false;
        exposed = true; return true;
    }
    bool MayRelease() const { return !exposed; }
};
// Exact decimal only: never silently reinterpret exponent/sign/grouping input.
inline bool ParseAmount(const std::string& value, CAmount& amount)
{
    if(value.empty() || value.size() > 32) return false;
    CAmount units = 0; unsigned decimals = 0; bool dot = false, digit = false;
    for(char c : value) {
        if(c == '.' && !dot && digit) { dot = true; continue; }
        if(c < '0' || c > '9' || (dot && ++decimals > 8)) return false;
        digit = true;
        if(units > (MAX_MONEY - (c - '0')) / 10) return false;
        units = units * 10 + c - '0';
    }
    if(!digit || (dot && decimals == 0)) return false;
    for(unsigned i = decimals; i < 8; ++i) {
        if(units > MAX_MONEY / 10) return false;
        units *= 10;
    }
    amount = units;
    return MoneyRange(amount);
}
inline std::string Decimal(CAmount amount)
{
    std::string fraction = std::to_string(amount % COIN);
    return std::to_string(amount / COIN) + "." + std::string(8 - fraction.size(), '0') + fraction;
}
inline bool Add(CAmount a, CAmount b, CAmount& result)
{
    if(!MoneyRange(a) || !MoneyRange(b) || b > MAX_MONEY - a) return false;
    result = a + b; return true;
}
}
#endif
