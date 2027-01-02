// Phone numbers, names and text parsing (task 2.2).

#include <unity.h>

#include "alarm/phone.h"
#include "alarm/text.h"

using namespace alarmcore;

void setUp() {}
void tearDown() {}

struct NormCase {
    const char* input;
    const char* expected;  // nullptr means the number was rejected
};

void test_normalize_formats() {
    const NormCase cases[] = {
        {"+79001234567", "+79001234567"},
        {"89001234567", "+79001234567"},
        {"+7 (900) 123-45-67", "+79001234567"},
        {"8 900 123 45 67", "+79001234567"},
        {"+4915112345678", "+4915112345678"},  // Germany
        {"+12025550123", "+12025550123"},      // USA
        {"+375291234567", "+375291234567"},    // Belarus
        {"+1234567", nullptr},                 // too short
        {"+1234567890123456", nullptr},        // too long (16 digits)
        {"79001234567", nullptr},              // ambiguous without a plus sign
        {"9001234567", nullptr},               // domestic without a country code
        {"+7900abc4567", nullptr},
        {"", nullptr},
        {"+", nullptr},
    };
    for (const auto& c : cases) {
        auto got = phone::normalize(c.input);
        if (c.expected == nullptr) {
            TEST_ASSERT_FALSE_MESSAGE(got.has_value(), c.input);
        } else {
            TEST_ASSERT_TRUE_MESSAGE(got.has_value(), c.input);
            TEST_ASSERT_EQUAL_STRING_MESSAGE(c.expected, got->c_str(), c.input);
        }
    }
}

struct MatchCase {
    const char* stored;
    const char* sender;
    bool match;
};

void test_sender_matching() {
    const MatchCase cases[] = {
        {"+79001234567", "+79001234567", true},
        {"+79001234567", "89001234567", true},  // national sender format
        {"+79001234567", "79001234567", true},
        {"+79001234567", "+79001234568", false},
        {"+4915112345678", "+4915112345678", true},
        {"+4915112345678", "015112345678", true},  // German domestic format
        {"+79001234567", "900", false},            // short service number
        {"+79001234567", "MTS", false},            // alphanumeric sender
        {"+79001234567", "", false},
        {"+12345678", "+12345678", true},          // short international number, match all 8 digits
        {"+12345678", "5678", false},
    };
    for (const auto& c : cases) {
        bool got = phone::senderMatches(c.stored, c.sender);
        TEST_ASSERT_EQUAL_MESSAGE(c.match, got, c.sender);
    }
}

void test_names() {
    TEST_ASSERT_TRUE(text::isValidName("Alex", 20));
    TEST_ASSERT_TRUE(text::isValidName("Anna", 20));
    TEST_ASSERT_TRUE(text::isValidName("\u0411\u0432 May 2", 20));
    TEST_ASSERT_TRUE(text::isValidName("\u0401\u0431 \u0451\u0412", 20));
    // The name length limit counts code points, not UTF-8 bytes.
    const std::string tenLetters = "\u0410\u0411\u0412\u0413\u0414\u0415\u0416\u0417\u0418\u0419";
    TEST_ASSERT_TRUE(text::isValidName(tenLetters + tenLetters, 20));
    TEST_ASSERT_FALSE(text::isValidName(tenLetters + tenLetters + "\u041A", 20));
    TEST_ASSERT_FALSE(text::isValidName("", 20));
    TEST_ASSERT_FALSE(text::isValidName(" Alex", 20));
    TEST_ASSERT_FALSE(text::isValidName("Alex!", 20));
    TEST_ASSERT_FALSE(text::isValidName("Anna-Maria", 20));
    TEST_ASSERT_FALSE(text::isValidName("\xD0", 20));  // invalid UTF-8
}

void test_keywords_and_words() {
    TEST_ASSERT_EQUAL_STRING("OK", text::commandKeyword("ok").c_str());
    TEST_ASSERT_EQUAL_STRING("OK", text::commandKeyword("\u041E\u041A").c_str());   // Cyrillic
    TEST_ASSERT_EQUAL_STRING("OK", text::commandKeyword("\u043E\u043A!").c_str());  // Cyrillic with punctuation
    TEST_ASSERT_EQUAL_STRING("OK", text::commandKeyword("\u041Ek").c_str());   // mixed scripts
    TEST_ASSERT_EQUAL_STRING("STATUS", text::commandKeyword("status.").c_str());

    auto words = text::splitWords("  ADD   +79001234567\tADMIN  Aunt  \u0410\u0431 \n");
    TEST_ASSERT_EQUAL(5, (int)words.size());
    TEST_ASSERT_EQUAL_STRING("Aunt \u0410\u0431", text::joinWords(words, 3).c_str());
    TEST_ASSERT_EQUAL_STRING("abc", text::trim("  abc \r\n").c_str());
}

void test_sms_segments() {
    TEST_ASSERT_EQUAL(1, text::smsSegments(std::string(160, 'a')));
    TEST_ASSERT_EQUAL(2, text::smsSegments(std::string(161, 'a')));
    std::string ru;
    for (int i = 0; i < 70; ++i) ru += "\u0436";
    TEST_ASSERT_EQUAL(1, text::smsSegments(ru));
    ru += "\u0436";
    TEST_ASSERT_EQUAL(2, text::smsSegments(ru));  // 71 Cyrillic characters
    std::string ru201;
    for (int i = 0; i < 201; ++i) ru201 += "\u0436";
    TEST_ASSERT_EQUAL(3, text::smsSegments(ru201));
    TEST_ASSERT_EQUAL(4, text::smsSegments(ru201 + "\u0436"));
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_normalize_formats);
    RUN_TEST(test_sender_matching);
    RUN_TEST(test_names);
    RUN_TEST(test_keywords_and_words);
    RUN_TEST(test_sms_segments);
    return UNITY_END();
}
