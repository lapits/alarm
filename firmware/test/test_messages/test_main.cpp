// Message templates require specific fields and up to three SMS segments (task 4.2).

#include <unity.h>

#include <string>

#include "alarm/messages.h"
#include "alarm/text.h"

using namespace alarmcore;

void setUp() {}
void tearDown() {}

namespace {

// A maximum-length name that forces UCS-2 even in English messages.
const char* kLongName =
    "\u0410\u0411\u0412\u0413\u0414\u0415\u0416\u0417\u0418\u0419"
    "\u041A\u041B\u041C\u041D\u041E\u041F\u0420\u0421\u0422\u0423";
const int64_t kUtc = 1790931600;                      // 02.10.2026 09:00 UTC
const int kTz = 180;

bool contains(const std::string& s, const std::string& part) { return s.find(part) != std::string::npos; }

void assertFits(const std::string& s) {
    TEST_ASSERT_TRUE_MESSAGE(text::smsSegments(s) <= 3, s.c_str());
}

msg::AlertInfo worstAlert(AlertType type) {
    msg::AlertInfo a;
    a.type = type;
    a.deviceName = kLongName;
    a.lastActivityUtc = kUtc;
    a.sinceActivity = 6 * kDay + 23 * kHour + 59 * kMinute;
    a.power.external = true;
    a.power.battery = 100;
    a.tz = kTz;
    return a;
}

}  // namespace

void test_inactivity_alert_has_all_fields() {
    std::string s = msg::alert(worstAlert(AlertType::Inactivity));
    TEST_ASSERT_TRUE(contains(s, "ALERT"));
    TEST_ASSERT_TRUE(contains(s, kLongName));
    TEST_ASSERT_TRUE(contains(s, "no activity for 6 d 23 h"));
    TEST_ASSERT_TRUE(contains(s, "02.10 12:00"));
    TEST_ASSERT_TRUE(contains(s, "mains, battery 100%"));
    TEST_ASSERT_TRUE(contains(s, "Reply OK"));
    assertFits(s);
}

void test_sos_alert_has_all_fields() {
    auto a = worstAlert(AlertType::Sos);
    a.power.external = false;
    a.power.battery = 42;
    std::string s = msg::alert(a);
    TEST_ASSERT_TRUE(contains(s, "SOS"));
    TEST_ASSERT_TRUE(contains(s, kLongName));
    TEST_ASSERT_TRUE(contains(s, "02.10 12:00"));
    TEST_ASSERT_TRUE(contains(s, "ago"));
    TEST_ASSERT_TRUE(contains(s, "battery 42%"));
    TEST_ASSERT_TRUE(contains(s, "Reply OK"));
    assertFits(s);
}

void test_alert_without_wall_time() {
    auto a = worstAlert(AlertType::Inactivity);
    a.lastActivityUtc.reset();
    std::string s = msg::alert(a);
    TEST_ASSERT_TRUE(contains(s, "no activity"));
    TEST_ASSERT_FALSE(contains(s, "last at"));
    assertFits(s);
}

void test_clear_ack_and_test_messages() {
    std::string clear = msg::alertClear(kLongName, kUtc, kTz);
    TEST_ASSERT_TRUE(contains(clear, "All clear: activity at 12:00"));
    assertFits(clear);

    std::string note = msg::ackNotify(kLongName, kLongName);
    TEST_ASSERT_TRUE(contains(note, "acknowledged by"));
    assertFits(note);
    assertFits(msg::ackReply());
    assertFits(msg::alreadyAcked("+4915112345678"));
    assertFits(msg::testMessage(kLongName));
}

void test_status_worst_case_fits() {
    msg::StatusInfo s;
    s.deviceName = kLongName;
    s.state = DeviceState::Paused;
    s.pauseUntilUtc = kUtc + 29 * 86400;
    s.lastActivityUtc = kUtc;
    s.sinceActivity = 6 * kDay + 23 * kHour;
    s.power.external = true;
    s.power.battery = 100;
    s.signal = 100;
    s.motionSensor = true;
    s.tz = kTz;
    std::string st = msg::status(s);
    TEST_ASSERT_TRUE(contains(st, "paused until 31.10 12:00"));
    TEST_ASSERT_TRUE(contains(st, "Motion: on."));
    assertFits(st);

    s.state = DeviceState::Monitoring;
    s.untilPreAlert = 6 * kDay + 23 * kHour + 59 * kMinute;
    assertFits(msg::status(s));
}

void test_health_messages_fit() {
    msg::StatusInfo s;
    s.deviceName = kLongName;
    s.state = DeviceState::AlertInactivity;
    s.power.external = false;
    s.power.battery = 100;
    s.signal = 100;
    assertFits(msg::boot(kLongName, ResetReason::Other, s));
    assertFits(msg::heartbeat(kLongName, s));
    assertFits(msg::powerLost(kLongName, 100));
    assertFits(msg::powerRestored(kLongName, 100));
    assertFits(msg::batteryLow(kLongName, 20));
    assertFits(msg::batteryCritical(kLongName, 5));
    TEST_ASSERT_TRUE(contains(msg::boot("X", ResetReason::Watchdog, s), "restarted (watchdog)"));
    TEST_ASSERT_TRUE(contains(msg::heartbeat("X", s), "device running"));
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_inactivity_alert_has_all_fields);
    RUN_TEST(test_sos_alert_has_all_fields);
    RUN_TEST(test_alert_without_wall_time);
    RUN_TEST(test_clear_ack_and_test_messages);
    RUN_TEST(test_status_worst_case_fits);
    RUN_TEST(test_health_messages_fit);
    return UNITY_END();
}
