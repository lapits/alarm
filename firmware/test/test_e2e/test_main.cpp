// End-to-end scenario with test doubles (task 5.4).
// 24 h of inactivity -> reminder -> alert -> 20 min offline -> delivery -> retry -> OK -> check-in.

#include <unity.h>

#include <string>
#include <vector>

#include "rig.h"

using namespace fakes;
using namespace alarmcore;

void setUp() {}
void tearDown() {}

namespace {

struct Expected {
    const char* to;
    const char* prefix;
};

void runUntil(Rig& rig, Millis t) {
    if (t > rig.clock.monoMs()) rig.runFor(t - rig.clock.monoMs());
}

}  // namespace

void test_full_alert_cycle() {
    Rig rig;
    rig.clock.setTz(180);
    rig.clock.setUtc(kSomeUtc);  // 02.10 12:00 local time
    rig.start();
    rig.configure();
    rig.pressOk();  // last activity at 02.10 12:00

    // 24 h without activity triggers an audible reminder and flashing LED.
    runUntil(rig, 24 * kHour + kSecond);
    TEST_ASSERT_TRUE(rig.dev->state() == DeviceState::PreAlert);
    TEST_ASSERT_TRUE(rig.ind.buzzer == BuzzerPattern::PreAlert);

    // The network drops during the grace period. The local reminder continues offline.
    runUntil(rig, 24 * kHour + 10 * kMinute);
    rig.gw.network = false;
    runUntil(rig, 24 * kHour + 12 * kMinute);
    TEST_ASSERT_TRUE(rig.ind.buzzer == BuzzerPattern::PreAlert);
    TEST_ASSERT_TRUE(rig.ind.led == LedPattern::PreAlert);

    // The alert starts offline. No messages go out and the LED flashes.
    const Millis R = 24 * kHour + 15 * kMinute;
    runUntil(rig, R + kMinute + 30 * kSecond);
    TEST_ASSERT_TRUE(rig.dev->state() == DeviceState::AlertInactivity);
    TEST_ASSERT_TRUE(rig.ind.led == LedPattern::AlertActive);
    TEST_ASSERT_TRUE(rig.gw.sent.empty());

    // After 20 min the network returns. Deliver only the latest round, one SMS per contact.
    runUntil(rig, 24 * kHour + 30 * kMinute);
    rig.gw.network = true;
    runUntil(rig, 24 * kHour + 30 * kMinute + 5 * kSecond);
    TEST_ASSERT_EQUAL(2, (int)rig.gw.sent.size());

    // The next retry is due 1 h after the round at R+11 min.
    runUntil(rig, R + 71 * kMinute + 5 * kSecond);
    TEST_ASSERT_EQUAL(4, (int)rig.gw.sent.size());

    // Peter acknowledges.
    runUntil(rig, R + 80 * kMinute);
    rig.sms(kUserPhone, "OK");
    rig.flush();

    // Two hours after the alert, the resident presses the button (03.10 14:15).
    runUntil(rig, R + 2 * kHour);
    rig.pressOk();
    rig.flush();

    const Expected expected[] = {
        {kAdminPhone, "ALERT! Alarm button: no activity for 1 d (last at 02.10 12:00)"},
        {kUserPhone, "ALERT! Alarm button: no activity for 1 d (last at 02.10 12:00)"},
        {kAdminPhone, "ALERT! Alarm button: no activity for 1 d 1 h"},
        {kUserPhone, "ALERT! Alarm button: no activity for 1 d 1 h"},
        {kAdminPhone, "Alarm button: alert acknowledged by Peter."},
        {kUserPhone, "Alert acknowledged. Other contacts notified."},
        {kAdminPhone, "All clear: activity at 14:15 (Alarm button)."},
        {kUserPhone, "All clear: activity at 14:15 (Alarm button)."},
    };
    const size_t n = sizeof(expected) / sizeof(expected[0]);
    std::string log;
    for (const auto& s : rig.gw.sent) log += s.to + ": " + s.text + "\n";
    TEST_ASSERT_EQUAL_MESSAGE((int)n, (int)rig.gw.sent.size(), log.c_str());
    for (size_t i = 0; i < n; ++i) {
        TEST_ASSERT_EQUAL_STRING_MESSAGE(expected[i].to, rig.gw.sent[i].to.c_str(), log.c_str());
        TEST_ASSERT_TRUE_MESSAGE(rig.gw.sent[i].text.rfind(expected[i].prefix, 0) == 0, log.c_str());
    }
    TEST_ASSERT_TRUE(rig.dev->state() == DeviceState::Monitoring);
    TEST_ASSERT_TRUE(rig.ind.led == LedPattern::Normal);
    TEST_ASSERT_TRUE(rig.gw.dialed.empty());
}

void test_week_of_stalled_sends_and_storage_recovery() {
    Rig rig;
    rig.start();
    rig.configure();
    for (int day = 0; day < 7; ++day) {
        rig.pressOk();
        rig.runFor(kDay - 5 * kSecond);
        const auto started = rig.clock.monoMs();
        rig.gw.holdSend = true;
        rig.console_("TEST");
        rig.tick();
        rig.storage.failWrites = true;
        rig.runFor(7 * kSecond);
        TEST_ASSERT_TRUE(rig.dev->state() == DeviceState::PreAlert);
        rig.holdSos(2200);
        TEST_ASSERT_TRUE(rig.dev->state() == DeviceState::AlertSos);
        TEST_ASSERT_TRUE(rig.dev->snapshot().stateWriteFailed);
        rig.storage.failWrites = false;
        runUntil(rig, started + Outbox::kSendTimeout);
        TEST_ASSERT_TRUE(loadState(rig.storage).alertActive);
        TEST_ASSERT_EQUAL(day + 1, rig.gw.cancellations);
        rig.gw.holdSend = false;
        rig.flush();
        TEST_ASSERT_EQUAL(day + 1, rig.countTo(kAdminPhone, "SOS!"));
        TEST_ASSERT_EQUAL(day + 1, rig.countTo(kUserPhone, "SOS!"));
        rig.sms(kUserPhone, "OK");
        rig.pressOk();
        TEST_ASSERT_FALSE(loadState(rig.storage).alertActive);
        TEST_ASSERT_TRUE(rig.dev->state() == DeviceState::Monitoring);
    }
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_week_of_stalled_sends_and_storage_recovery);
    RUN_TEST(test_full_alert_cycle);
    return UNITY_END();
}
