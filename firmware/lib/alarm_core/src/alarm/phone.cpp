#include "alarm/phone.h"

namespace alarmcore::phone {

namespace {

bool isDigit(char c) { return c >= '0' && c <= '9'; }

bool isSeparator(char c) { return c == ' ' || c == '-' || c == '(' || c == ')'; }

std::string digitsOf(const std::string& s) {
    std::string d;
    for (char c : s)
        if (isDigit(c)) d.push_back(c);
    return d;
}

}  // namespace

std::optional<std::string> normalize(const std::string& input) {
    std::string compact;
    for (char c : input) {
        if (isSeparator(c)) continue;
        compact.push_back(c);
    }
    if (compact.empty()) return std::nullopt;

    if (compact[0] == '+') {
        std::string digits = compact.substr(1);
        if (digits.size() < 8 || digits.size() > 15) return std::nullopt;
        for (char c : digits)
            if (!isDigit(c)) return std::nullopt;
        return "+" + digits;
    }

    for (char c : compact)
        if (!isDigit(c)) return std::nullopt;
    if (compact.size() == 11 && compact[0] == '8') return "+7" + compact.substr(1);
    return std::nullopt;
}

bool senderMatches(const std::string& storedE164, const std::string& sender) {
    for (char c : sender)
        if (!isDigit(c) && c != '+' && !isSeparator(c)) return false;

    std::string stored = digitsOf(storedE164);
    std::string got = digitsOf(sender);
    if (stored.empty()) return false;
    size_t n = stored.size() < 10 ? stored.size() : 10;
    if (got.size() < n) return false;
    return stored.compare(stored.size() - n, n, got, got.size() - n, n) == 0;
}

}  // namespace alarmcore::phone
