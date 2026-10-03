// Номера телефонов, имена и разбор текста (задача 2.2).

#include <unity.h>

#include "alarm/phone.h"
#include "alarm/text.h"

using namespace alarmcore;

void setUp() {}
void tearDown() {}

struct NormCase {
    const char* input;
    const char* expected;  // nullptr — номер не распознан
};

void test_normalize_formats() {
    const NormCase cases[] = {
        {"+79001234567", "+79001234567"},
        {"89001234567", "+79001234567"},
        {"+7 (900) 123-45-67", "+79001234567"},
        {"8 900 123 45 67", "+79001234567"},
        {"+4915112345678", "+4915112345678"},  // Германия
        {"+12025550123", "+12025550123"},      // США
        {"+375291234567", "+375291234567"},    // Беларусь
        {"+1234567", nullptr},                 // слишком коротко
        {"+1234567890123456", nullptr},        // слишком длинно (16 цифр)
        {"79001234567", nullptr},              // без «+» — неоднозначно
        {"9001234567", nullptr},               // национальный без кода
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
        {"+79001234567", "89001234567", true},  // национальный формат отправителя
        {"+79001234567", "79001234567", true},
        {"+79001234567", "+79001234568", false},
        {"+4915112345678", "+4915112345678", true},
        {"+4915112345678", "015112345678", true},  // немецкий национальный формат
        {"+79001234567", "900", false},            // короткий сервисный номер
        {"+79001234567", "MTS", false},            // буквенный отправитель
        {"+79001234567", "", false},
        {"+12345678", "+12345678", true},          // короткий международный: сравниваем все 8 цифр
        {"+12345678", "5678", false},
    };
    for (const auto& c : cases) {
        bool got = phone::senderMatches(c.stored, c.sender);
        TEST_ASSERT_EQUAL_MESSAGE(c.match, got, c.sender);
    }
}

void test_names() {
    TEST_ASSERT_TRUE(text::isValidName("Саша", 20));
    TEST_ASSERT_TRUE(text::isValidName("Anna", 20));
    TEST_ASSERT_TRUE(text::isValidName("Тётя Маша 2", 20));
    TEST_ASSERT_TRUE(text::isValidName("Ёжик ёлка", 20));
    TEST_ASSERT_TRUE(text::isValidName("Абвгдежзийклмнопрсту", 20));    // ровно 20 символов
    TEST_ASSERT_FALSE(text::isValidName("Абвгдежзийклмнопрстуф", 20));  // 21 символ
    TEST_ASSERT_FALSE(text::isValidName("", 20));
    TEST_ASSERT_FALSE(text::isValidName(" Саша", 20));
    TEST_ASSERT_FALSE(text::isValidName("Саша!", 20));
    TEST_ASSERT_FALSE(text::isValidName("Анна-Мария", 20));
    TEST_ASSERT_FALSE(text::isValidName("\xD0", 20));  // битый UTF-8
}

void test_keywords_and_words() {
    TEST_ASSERT_EQUAL_STRING("OK", text::commandKeyword("ok").c_str());
    TEST_ASSERT_EQUAL_STRING("OK", text::commandKeyword("ОК").c_str());   // кириллица
    TEST_ASSERT_EQUAL_STRING("OK", text::commandKeyword("ок!").c_str());  // кириллица и знак
    TEST_ASSERT_EQUAL_STRING("OK", text::commandKeyword("Оk").c_str());   // смесь
    TEST_ASSERT_EQUAL_STRING("STATUS", text::commandKeyword("status.").c_str());

    auto words = text::splitWords("  ADD   +79001234567\tADMIN  Тётя  Маша \n");
    TEST_ASSERT_EQUAL(5, (int)words.size());
    TEST_ASSERT_EQUAL_STRING("Тётя Маша", text::joinWords(words, 3).c_str());
    TEST_ASSERT_EQUAL_STRING("abc", text::trim("  abc \r\n").c_str());
}

void test_sms_segments() {
    TEST_ASSERT_EQUAL(1, text::smsSegments(std::string(160, 'a')));
    TEST_ASSERT_EQUAL(2, text::smsSegments(std::string(161, 'a')));
    std::string ru;
    for (int i = 0; i < 70; ++i) ru += "ж";
    TEST_ASSERT_EQUAL(1, text::smsSegments(ru));
    ru += "ж";
    TEST_ASSERT_EQUAL(2, text::smsSegments(ru));  // 71 символ кириллицы
    std::string ru201;
    for (int i = 0; i < 201; ++i) ru201 += "ж";
    TEST_ASSERT_EQUAL(3, text::smsSegments(ru201));
    TEST_ASSERT_EQUAL(4, text::smsSegments(ru201 + "ж"));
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
