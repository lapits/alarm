// Settings model and storage (task 2.1).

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
    TEST_ASSERT_FALSE(s.motionSensor);
    TEST_ASSERT_FALSE(s.callOnAlert);
    TEST_ASSERT_FALSE(s.alertSound);
    TEST_ASSERT_EQUAL(7, s.heartbeatDays);
    TEST_ASSERT_EQUAL_STRING("Alarm button", s.deviceName.c_str());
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
    s.heartbeatDays = 0;  // off
    TEST_ASSERT_TRUE(s.valid());

    for (int i = 0; i < 6; ++i) s.contacts.push_back({"+7900123456" + std::to_string(i), "", i == 0});
    TEST_ASSERT_FALSE(s.valid());  // more than five contacts
}

Settings sample() {
    Settings s;
    s.timeoutHours = 36;
    s.graceMinutes = 20;
    s.motionSensor = true;
    s.callOnAlert = true;
    s.alertSound = true;
    s.heartbeatDays = 3;
    s.deviceName = "Room \u0410\u0431";
    s.contacts.push_back({"+79001234567", "\u0401\u0432 7", true});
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
    TEST_ASSERT_TRUE(loaded.motionSensor);
    TEST_ASSERT_TRUE(loaded.callOnAlert);
    TEST_ASSERT_TRUE(loaded.alertSound);
    TEST_ASSERT_EQUAL(3, loaded.heartbeatDays);
    TEST_ASSERT_EQUAL_STRING("Room \u0410\u0431", loaded.deviceName.c_str());
    TEST_ASSERT_EQUAL(3, (int)loaded.contacts.size());
    TEST_ASSERT_EQUAL_STRING("\u0401\u0432 7", loaded.contacts[0].name.c_str());
    TEST_ASSERT_TRUE(loaded.contacts[0].admin);
    TEST_ASSERT_EQUAL_STRING("+4915112345678", loaded.contacts[1].phone.c_str());
    TEST_ASSERT_TRUE(loaded.configured());
}

void test_version_mismatch_gives_unconfigured_defaults() {
    fakes::FakeStorage storage;
    auto data = serializeSettings(sample());
    data[2] = kSettingsVersion + 1;  // schema version byte
    storage.data[kSettingsKey] = data;

    Settings loaded = loadSettings(storage);
    TEST_ASSERT_EQUAL(24, loaded.timeoutHours);
    TEST_ASSERT_FALSE(loaded.configured());
}

void test_corrupted_or_missing_data_gives_defaults() {
    fakes::FakeStorage storage;
    TEST_ASSERT_FALSE(loadSettings(storage).configured());

    auto data = serializeSettings(sample());
    data.resize(data.size() - 3);  // truncated record
    storage.data[kSettingsKey] = data;
    TEST_ASSERT_FALSE(loadSettings(storage).configured());

    auto bad = serializeSettings(sample());
    bad[3] = 200;  // 200 h exceeds the allowed timeout (low byte of the u16)
    storage.data[kSettingsKey] = bad;
    TEST_ASSERT_EQUAL(24, loadSettings(storage).timeoutHours);
}

void test_find_contact_and_display_name() {
    Settings s = sample();
    TEST_ASSERT_EQUAL(0, s.findContact("89001234567"));
    TEST_ASSERT_EQUAL(1, s.findContact("+4915112345678"));
    TEST_ASSERT_EQUAL(-1, s.findContact("+70000000000"));
    TEST_ASSERT_EQUAL_STRING("\u0401\u0432 7", s.displayName(0).c_str());
    TEST_ASSERT_EQUAL_STRING("+79007654321", s.displayName(2).c_str());  // fall back to the number if the name is missing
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
