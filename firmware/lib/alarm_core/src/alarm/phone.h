#pragma once

// Normalize phone numbers and match incoming senders.

#include <optional>
#include <string>

namespace alarmcore::phone {

// Normalize to E.164 with a plus sign followed by 8-15 digits. Ignore spaces, hyphens and parentheses.
// Convert Russian domestic numbers from 8XXXXXXXXXX to +7XXXXXXXXXX.
// An empty result means the number is invalid.
std::optional<std::string> normalize(const std::string& input);

// Match an SMS sender to a saved E.164 contact.
// Compare the last ten digits, or all digits for shorter numbers, to support
// national sender formats. Alphanumeric sender IDs never match.
bool senderMatches(const std::string& storedE164, const std::string& sender);

}  // namespace alarmcore::phone
