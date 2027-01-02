#include "alarm/text.h"

namespace alarmcore::text {

namespace {

bool isSpace(char c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f' || c == '\v'; }

bool isCyrillicLetter(char32_t cp) { return (cp >= 0x0410 && cp <= 0x044F) || cp == 0x0401 || cp == 0x0451; }

}  // namespace

bool decodeUtf8(const std::string& s, std::u32string& out) {
    out.clear();
    size_t i = 0;
    while (i < s.size()) {
        unsigned char c = static_cast<unsigned char>(s[i]);
        char32_t cp;
        size_t extra;
        if (c < 0x80) {
            cp = c;
            extra = 0;
        } else if ((c & 0xE0) == 0xC0) {
            cp = c & 0x1F;
            extra = 1;
        } else if ((c & 0xF0) == 0xE0) {
            cp = c & 0x0F;
            extra = 2;
        } else if ((c & 0xF8) == 0xF0) {
            cp = c & 0x07;
            extra = 3;
        } else {
            return false;
        }
        if (extra > 0 && i + extra >= s.size()) return false;
        for (size_t k = 1; k <= extra; ++k) {
            unsigned char cc = static_cast<unsigned char>(s[i + k]);
            if ((cc & 0xC0) != 0x80) return false;
            cp = (cp << 6) | (cc & 0x3F);
        }
        // Reject overlong encodings and surrogate code points.
        if ((extra == 1 && cp < 0x80) || (extra == 2 && cp < 0x800) || (extra == 3 && cp < 0x10000) ||
            (cp >= 0xD800 && cp <= 0xDFFF) || cp > 0x10FFFF)
            return false;
        out.push_back(cp);
        i += extra + 1;
    }
    return true;
}

size_t charCount(const std::string& s) {
    std::u32string cps;
    if (!decodeUtf8(s, cps)) return s.size();
    return cps.size();
}

std::string trim(const std::string& s) {
    size_t b = 0;
    size_t e = s.size();
    while (b < e && isSpace(s[b])) ++b;
    while (e > b && isSpace(s[e - 1])) --e;
    return s.substr(b, e - b);
}

std::vector<std::string> splitWords(const std::string& s) {
    std::vector<std::string> words;
    std::string cur;
    for (char c : s) {
        if (isSpace(c)) {
            if (!cur.empty()) words.push_back(cur);
            cur.clear();
        } else {
            cur.push_back(c);
        }
    }
    if (!cur.empty()) words.push_back(cur);
    return words;
}

std::string joinWords(const std::vector<std::string>& words, size_t from) {
    std::string out;
    for (size_t i = from; i < words.size(); ++i) {
        if (!out.empty()) out.push_back(' ');
        out += words[i];
    }
    return out;
}

std::string upperAscii(std::string s) {
    for (char& c : s)
        if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
    return s;
}

std::string commandKeyword(const std::string& word) {
    std::string out;
    for (size_t i = 0; i < word.size(); ++i) {
        unsigned char c = static_cast<unsigned char>(word[i]);
        if (c == 0xD0 && i + 1 < word.size()) {
            unsigned char n = static_cast<unsigned char>(word[i + 1]);
            // UTF-8 for Cyrillic O (D0 9E, D0 BE) and K (D0 9A, D0 BA), in both cases.
            if (n == 0x9E || n == 0xBE) {
                out.push_back('O');
                ++i;
                continue;
            }
            if (n == 0x9A || n == 0xBA) {
                out.push_back('K');
                ++i;
                continue;
            }
        }
        out.push_back(word[i]);
    }
    while (!out.empty() && (out.back() == '.' || out.back() == '!' || out.back() == ',' || out.back() == '?'))
        out.pop_back();
    return upperAscii(out);
}

bool isValidName(const std::string& name, size_t maxChars) {
    std::u32string cps;
    if (!decodeUtf8(name, cps)) return false;
    if (cps.empty() || cps.size() > maxChars) return false;
    if (cps.front() == U' ' || cps.back() == U' ') return false;
    for (char32_t cp : cps) {
        bool ok = (cp >= U'A' && cp <= U'Z') || (cp >= U'a' && cp <= U'z') || (cp >= U'0' && cp <= U'9') ||
                  cp == U' ' || isCyrillicLetter(cp);
        if (!ok) return false;
    }
    return true;
}

int smsSegments(const std::string& s) {
    std::u32string cps;
    if (!decodeUtf8(s, cps)) return 0;
    bool gsm7 = true;
    for (char32_t cp : cps) {
        // Approximate GSM-7 with printable ASCII and line breaks. Characters such as ^{}[]~\|
        // need two septets, so use the wider encoding to avoid undercounting.
        bool basic = (cp >= 0x20 && cp <= 0x7E && cp != '^' && cp != '{' && cp != '}' && cp != '[' && cp != ']' &&
                      cp != '~' && cp != '\\' && cp != '|' && cp != '`') ||
                     cp == '\n' || cp == '\r';
        if (!basic) {
            gsm7 = false;
            break;
        }
    }
    size_t units = 0;
    if (gsm7) {
        units = cps.size();
        if (units <= 160) return 1;
        return static_cast<int>((units + 152) / 153);
    }
    for (char32_t cp : cps) units += cp > 0xFFFF ? 2 : 1;
    if (units <= 70) return 1;
    return static_cast<int>((units + 66) / 67);
}

}  // namespace alarmcore::text
