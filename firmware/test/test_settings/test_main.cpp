// Модель настроек и её хранение (задача 2.1).

#include <unity.h>

#include "alarm/settings.h"
#include "fakes.h"

using namespace alarmcore;

void setUp() {}
void tearDown() {}

void test_defaults_match_spec() {
    Settings s;
    TEST_ASSERT_EQUAL(24, s.timeoutHours);
    TEST_ASSERT_EQUAL(15, s.graceMinutes);
    TEST_ASSERT_TRUE(s.mode == ActivityMode::Button);
    TEST_ASSERT_FALSE(s.callOnAlert);
    TEST_ASSERT_FALSE(s.alertSound);
    TEST_ASSERT_EQUAL(7, s.heartbeatDays);
    TEST_ASSERT_EQUAL_STRING("Тревожная кнопка", s.deviceName.c_str());
    TEST_ASSERT_TRUE(s.contacts.empty());
    TEST_ASSERT_FALSE(s.configured());
    TEST_ASSERT_TRUE(s.valid());
}

void test_ranges() {
    Settings s;
    s.timeoutHours = 0;
    TEST_ASSERT_FALSE(s.valid());
    s.timeoutHours = 169;
    TEST_ASSERT_FALSE(s.valid());
    s.timeoutHours = 168;
    TEST_ASSERT_TRUE(s.valid());

    s.graceMinutes = 121;
    TEST_ASSERT_FALSE(s.valid());
    s.graceMinutes = 1;
    TEST_ASSERT_TRUE(s.valid());

    s.heartbeatDays = 31;
    TEST_ASSERT_FALSE(s.valid());
    s.heartbeatDays = 0;  // выключен
    TEST_ASSERT_TRUE(s.valid());

    for (int i = 0; i < 6; ++i) s.contacts.push_back({"+7900123456" + std::to_string(i), "", i == 0});
    TEST_ASSERT_FALSE(s.valid());  // больше 5 контактов
}

Settings sample() {
    Settings s;
    s.timeoutHours = 36;
    s.graceMinutes = 20;
    s.mode = ActivityMode::Both;
    s.callOnAlert = true;
    s.alertSound = true;
    s.heartbeatDays = 3;
    s.deviceName = "Бабушка Маша";
    s.contacts.push_back({"+79001234567", "Саша", true});
    s.contacts.push_back({"+4915112345678", "Anna", false});
    s.contacts.push_back({"+79007654321", "", false});
    return s;
}

void test_round_trip_with_cyrillic_names() {
    fakes::FakeStorage storage;
    TEST_ASSERT_TRUE(saveSettings(storage, sample()));

    Settings loaded = loadSettings(storage);
    TEST_ASSERT_EQUAL(36, loaded.timeoutHours);
    TEST_ASSERT_EQUAL(20, loaded.graceMinutes);
    TEST_ASSERT_TRUE(loaded.mode == ActivityMode::Both);
    TEST_ASSERT_TRUE(loaded.callOnAlert);
    TEST_ASSERT_TRUE(loaded.alertSound);
    TEST_ASSERT_EQUAL(3, loaded.heartbeatDays);
    TEST_ASSERT_EQUAL_STRING("Бабушка Маша", loaded.deviceName.c_str());
    TEST_ASSERT_EQUAL(3, (int)loaded.contacts.size());
    TEST_ASSERT_EQUAL_STRING("Саша", loaded.contacts[0].name.c_str());
    TEST_ASSERT_TRUE(loaded.contacts[0].admin);
    TEST_ASSERT_EQUAL_STRING("+4915112345678", loaded.contacts[1].phone.c_str());
    TEST_ASSERT_TRUE(loaded.configured());
}

void test_version_mismatch_gives_unconfigured_defaults() {
    fakes::FakeStorage storage;
    auto data = serializeSettings(sample());
    data[2] = kSettingsVersion + 1;  // байт версии схемы
    storage.data[kSettingsKey] = data;

    Settings loaded = loadSettings(storage);
    TEST_ASSERT_EQUAL(24, loaded.timeoutHours);
    TEST_ASSERT_FALSE(loaded.configured());
}

void test_corrupted_or_missing_data_gives_defaults() {
    fakes::FakeStorage storage;
    TEST_ASSERT_FALSE(loadSettings(storage).configured());

    auto data = serializeSettings(sample());
    data.resize(data.size() - 3);  // обрезанная запись
    storage.data[kSettingsKey] = data;
    TEST_ASSERT_FALSE(loadSettings(storage).configured());

    auto bad = serializeSettings(sample());
    bad[3] = 200;  // порог 200 ч вне диапазона (младший байт u16)
    storage.data[kSettingsKey] = bad;
    TEST_ASSERT_EQUAL(24, loadSettings(storage).timeoutHours);
}

void test_find_contact_and_display_name() {
    Settings s = sample();
    TEST_ASSERT_EQUAL(0, s.findContact("89001234567"));
    TEST_ASSERT_EQUAL(1, s.findContact("+4915112345678"));
    TEST_ASSERT_EQUAL(-1, s.findContact("+70000000000"));
    TEST_ASSERT_EQUAL_STRING("Саша", s.displayName(0).c_str());
    TEST_ASSERT_EQUAL_STRING("+79007654321", s.displayName(2).c_str());  // без имени — номер
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_defaults_match_spec);
    RUN_TEST(test_ranges);
    RUN_TEST(test_round_trip_with_cyrillic_names);
    RUN_TEST(test_version_mismatch_gives_unconfigured_defaults);
    RUN_TEST(test_corrupted_or_missing_data_gives_defaults);
    RUN_TEST(test_find_contact_and_display_name);
    return UNITY_END();
}
