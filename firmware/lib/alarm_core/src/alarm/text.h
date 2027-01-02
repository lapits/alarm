#pragma once

// UTF-8 helpers for command parsing, name validation and SMS length estimation.

#include <cstddef>
#include <string>
#include <vector>

namespace alarmcore::text {

// Decode UTF-8 to code points. Return false on an invalid sequence.
bool decodeUtf8(const std::string& s, std::u32string& out);

// Count UTF-8 code points, or bytes if the input is invalid.
size_t charCount(const std::string& s);

// Trim leading and trailing ASCII whitespace.
std::string trim(const std::string& s);

// Split on ASCII whitespace.
std::vector<std::string> splitWords(const std::string& s);

// Join words from the given index with single spaces.
std::string joinWords(const std::vector<std::string>& words, size_t from);

// Uppercase ASCII letters and leave all other bytes unchanged.
std::string upperAscii(std::string s);

// Uppercase the keyword, trim trailing punctuation and
// map Cyrillic O and K to Latin letters to accept both spellings of OK.
std::string commandKeyword(const std::string& word);

// Contact or device name of 1 to maxChars Cyrillic or Latin letters, digits and spaces.
bool isValidName(const std::string& name, size_t maxChars);

// Count SMS segments using GSM-7 (160/153 characters) for basic ASCII, otherwise UCS-2 (70/67).
int smsSegments(const std::string& s);

}  // namespace alarmcore::text
