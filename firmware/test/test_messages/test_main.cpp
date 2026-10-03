// Шаблоны сообщений: обязательные поля и длина до 3 сегментов SMS (задача 4.2).

#include <unity.h>

#include <string>

#include "alarm/messages.h"
#include "alarm/text.h"

using namespace alarmcore;

void setUp() {}
void tearDown() {}

namespace {

const char* kLongName = "Абвгдежзийклмнопрсту";       // 20 символов — максимум для имени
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
    TEST_ASSERT_TRUE(contains(s, "ТРЕВОГА"));
    TEST_ASSERT_TRUE(contains(s, kLongName));
    TEST_ASSERT_TRUE(contains(s, "нет активности 6 сут 23 ч"));
    TEST_ASSERT_TRUE(contains(s, "02.10 12:00"));
    TEST_ASSERT_TRUE(contains(s, "сеть, аккум. 100%"));
    TEST_ASSERT_TRUE(contains(s, "Ответьте OK"));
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
    TEST_ASSERT_TRUE(contains(s, "назад"));
    TEST_ASSERT_TRUE(contains(s, "аккумулятор 42%"));
    TEST_ASSERT_TRUE(contains(s, "Ответьте OK"));
    assertFits(s);
}

void test_alert_without_wall_time() {
    auto a = worstAlert(AlertType::Inactivity);
    a.lastActivityUtc.reset();
    std::string s = msg::alert(a);
    TEST_ASSERT_TRUE(contains(s, "нет активности"));
    TEST_ASSERT_FALSE(contains(s, "последняя"));
    assertFits(s);
}

void test_clear_ack_and_test_messages() {
    std::string clear = msg::alertClear(kLongName, kUtc, kTz);
    TEST_ASSERT_TRUE(contains(clear, "Отбой: активность в 12:00"));
    assertFits(clear);

    std::string note = msg::ackNotify(kLongName, kLongName);
    TEST_ASSERT_TRUE(contains(note, "принята контактом"));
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
    s.mode = ActivityMode::Both;
    s.tz = kTz;
    std::string st = msg::status(s);
    TEST_ASSERT_TRUE(contains(st, "пауза до 31.10 12:00"));
    TEST_ASSERT_TRUE(contains(st, "Режим: кнопка и датчик движения"));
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
    TEST_ASSERT_TRUE(contains(msg::boot("X", ResetReason::Watchdog, s), "перезапущен (watchdog)"));
    TEST_ASSERT_TRUE(contains(msg::heartbeat("X", s), "прибор работает"));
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
