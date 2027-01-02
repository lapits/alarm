// End-to-end alerts (task 4.3 of the alert-delivery specification).

#include <unity.h>

#include "rig.h"

using namespace fakes;
using namespace alarmcore;

static Rig* rig = nullptr;

// Start monitoring at zero. Reminder at 24 h and alert at 24 h 15 min.
static const Millis kRaise = 24 * kHour + 15 * kMinute;

void setUp() {
    rig = new Rig();
    rig->clock.setTz(180);
    rig->clock.setUtc(kSomeUtc);
    rig->start();
    rig->configure();
}

void tearDown() { delete rig; }

namespace {

void runUntil(Millis t) {
    if (t > rig->clock.monoMs()) rig->runFor(t - rig->clock.monoMs());
}

size_t alerts(const char* phone) { return rig->countTo(phone, "ALERT!"); }
size_t soses(const char* phone) { return rig->countTo(phone, "SOS!"); }

void expectLast(const char* phone, const std::string& fragment) {
    std::string s = rig->lastTo(phone);
    TEST_ASSERT_TRUE_MESSAGE(contains(s, fragment), s.c_str());
}

}  // namespace

// --- Inactivity alert ---

void test_inactivity_alert_goes_to_every_contact() {
    rig->sms(kAdminPhone, "ADD +4915112345678 Anna");
    runUntil(kRaise + 5 * kSecond);
    TEST_ASSERT_EQUAL(1, (int)alerts(kAdminPhone));
    TEST_ASSERT_EQUAL(1, (int)alerts(kUserPhone));
    TEST_ASSERT_EQUAL(1, (int)alerts(kUser2Phone));
    TEST_ASSERT_TRUE(rig->dev->state() == DeviceState::AlertInactivity);
}

void test_alert_text_contains_fields() {
    rig->pressOk();  // actual activity at 12:00 local time
    runUntil(kRaise + 5 * kSecond);
    std::string s = rig->lastTo(kAdminPhone);
    TEST_ASSERT_TRUE_MESSAGE(contains(s, "ALERT! Alarm button: no activity for 1 d"), s.c_str());
    TEST_ASSERT_TRUE_MESSAGE(contains(s, "(last at 02.10 12:00)"), s.c_str());
    TEST_ASSERT_TRUE_MESSAGE(contains(s, "Power: mains, battery 100%"), s.c_str());
    TEST_ASSERT_TRUE_MESSAGE(contains(s, "Reply OK"), s.c_str());
}

// --- SOS alert ---

void test_sos_hold_sends_immediately() {
    rig->runFor(kHour);
    rig->holdSos(2100);
    rig->flush();
    TEST_ASSERT_TRUE(rig->ind.beeps.back() == Beep::SosConfirm);
    TEST_ASSERT_EQUAL(1, (int)soses(kAdminPhone));
    TEST_ASSERT_EQUAL(1, (int)soses(kUserPhone));
    TEST_ASSERT_TRUE(rig->dev->state() == DeviceState::AlertSos);
}

void test_short_sos_touch_is_ignored() {
    rig->holdSos(1500);
    rig->flush();
    TEST_ASSERT_EQUAL(0, (int)soses(kAdminPhone));
    TEST_ASSERT_TRUE(rig->dev->state() == DeviceState::Monitoring);
}

void test_sos_works_during_pause() {
    rig->sms(kUserPhone, "PAUSE 3d");
    rig->holdSos(2100);
    rig->flush();
    TEST_ASSERT_EQUAL(1, (int)soses(kAdminPhone));
}

void test_sos_during_inactivity_alert_escalates() {
    runUntil(kRaise + 30 * kSecond);
    rig->holdSos(2100);
    rig->flush();
    TEST_ASSERT_EQUAL(1, (int)soses(kAdminPhone));
    TEST_ASSERT_TRUE(rig->dev->state() == DeviceState::AlertSos);
    // The retry schedule restarts. The next round is one minute after SOS.
    rig->runFor(kMinute + 5 * kSecond);
    TEST_ASSERT_EQUAL(2, (int)soses(kAdminPhone));
}

// --- Retries until acknowledgment ---

void test_repeats_with_growing_pauses() {
    const Millis R = kRaise;
    const struct {
        Millis at;
        int count;
    } checkpoints[] = {
        {R + 5 * kSecond, 1},
        {R + 55 * kSecond, 1},
        {R + kMinute + 5 * kSecond, 2},
        {R + 11 * kMinute - 10 * kSecond, 2},
        {R + 11 * kMinute + 5 * kSecond, 3},
        {R + 71 * kMinute + 5 * kSecond, 4},
        {R + 4 * kHour + 11 * kMinute + 5 * kSecond, 5},
        {R + 10 * kHour + 11 * kMinute + 5 * kSecond, 6},
        {R + 22 * kHour + 11 * kMinute - 10 * kSecond, 6},
        {R + 22 * kHour + 11 * kMinute + 5 * kSecond, 7},
        {R + 34 * kHour + 11 * kMinute + 5 * kSecond, 8},
    };
    for (const auto& c : checkpoints) {
        runUntil(c.at);
        TEST_ASSERT_EQUAL_MESSAGE(c.count, (int)alerts(kAdminPhone), std::to_string(c.at).c_str());
    }
}

void test_contact_acknowledges() {
    runUntil(kRaise + 5 * kSecond);
    rig->sms(kUserPhone, "ok");
    rig->flush();
    expectLast(kUserPhone, "Alert acknowledged");
    expectLast(kAdminPhone, "Alarm button: alert acknowledged by Peter");
    rig->runFor(24 * kHour);
    TEST_ASSERT_EQUAL(1, (int)alerts(kAdminPhone));  // no more retries
    TEST_ASSERT_TRUE(rig->dev->alerts().acked());
}

void test_second_ack_says_already_accepted() {
    runUntil(kRaise + 5 * kSecond);
    rig->sms(kUserPhone, "OK");
    rig->sms(kAdminPhone, "\u041E\u041A");
    expectLast(kAdminPhone, "already acknowledged by Peter");
}

void test_ok_without_alert() {
    rig->sms(kUserPhone, "OK");
    expectLast(kUserPhone, "No active alert");
}

// --- Active alert indication ---

void test_led_blinks_sound_off_by_default() {
    runUntil(kRaise + 5 * kSecond);
    TEST_ASSERT_TRUE(rig->ind.led == LedPattern::AlertActive);
    TEST_ASSERT_TRUE(rig->ind.buzzer == BuzzerPattern::Off);
}

void test_sound_on_until_ack_then_led_until_clear() {
    rig->sms(kAdminPhone, "SOUND ON");
    runUntil(kRaise + 5 * kSecond);
    TEST_ASSERT_TRUE(rig->ind.buzzer == BuzzerPattern::AlertReminder);
    rig->sms(kUserPhone, "OK");
    TEST_ASSERT_TRUE(rig->ind.buzzer == BuzzerPattern::Off);
    TEST_ASSERT_TRUE(rig->ind.led == LedPattern::AlertActive);  // flash until all clear
    rig->pressOk();
    TEST_ASSERT_TRUE(rig->ind.led == LedPattern::Normal);
}

// --- All clear ---

void test_activity_clears_inactivity_alert() {
    runUntil(kRaise + 5 * kMinute);  // 03.10 12:20 local time
    rig->pressOk();
    rig->flush();
    expectLast(kAdminPhone, "All clear: activity at 12:20");
    expectLast(kUserPhone, "All clear: activity at 12:20");
    TEST_ASSERT_TRUE(rig->dev->state() == DeviceState::Monitoring);
    size_t before = alerts(kAdminPhone);
    rig->runFor(2 * kHour);
    TEST_ASSERT_EQUAL((int)before, (int)alerts(kAdminPhone));
}

void test_acknowledged_alert_still_cleared_by_activity() {
    runUntil(kRaise + 5 * kSecond);
    rig->sms(kUserPhone, "OK");
    rig->runFor(kHour);
    rig->pressOk();
    rig->flush();
    expectLast(kAdminPhone, "All clear");
}

void test_button_does_not_clear_sos() {
    rig->holdSos(2100);
    rig->pressOk();
    rig->flush();
    TEST_ASSERT_TRUE(rig->dev->state() == DeviceState::AlertSos);
    TEST_ASSERT_EQUAL(0, (int)rig->countTo(kAdminPhone, "All clear"));
    rig->sms(kAdminPhone, "OK");
    TEST_ASSERT_TRUE(rig->dev->state() == DeviceState::Monitoring);
    rig->flush();
    expectLast(kUserPhone, "acknowledged by Alex");
}

void test_monitoring_resumes_after_escalated_sos_is_acknowledged() {
    runUntil(kRaise + 30 * kSecond);  // inactivity alert
    rig->holdSos(2100);               // SOS overrides it
    rig->sms(kUserPhone, "OK");       // SOS acknowledged
    TEST_ASSERT_TRUE(rig->dev->state() == DeviceState::Monitoring);
    TEST_ASSERT_TRUE(rig->dev->monitorPhase() == MonitorPhase::Monitoring);
    // Monitoring restarts. A new inactivity alert follows the timeout and grace period.
    size_t before = alerts(kAdminPhone);
    rig->runFor(kRaise + 10 * kSecond);
    TEST_ASSERT_EQUAL((int)before + 1, (int)alerts(kAdminPhone));
}

// --- Restart during an alert ---

void test_unacknowledged_alert_is_resent_after_reboot() {
    runUntil(kRaise + 5 * kSecond);
    rig->reboot(kMinute);
    rig->flush();
    TEST_ASSERT_EQUAL(2, (int)alerts(kAdminPhone));  // initial broadcast plus repeat after restart
    TEST_ASSERT_TRUE(rig->dev->state() == DeviceState::AlertInactivity);
}

void test_acknowledged_alert_survives_reboot_silently() {
    runUntil(kRaise + 5 * kSecond);
    rig->sms(kUserPhone, "OK");
    rig->flush();
    size_t before = alerts(kAdminPhone);
    rig->reboot(kMinute);
    rig->flush();
    TEST_ASSERT_EQUAL((int)before, (int)alerts(kAdminPhone));
    TEST_ASSERT_TRUE(rig->dev->state() == DeviceState::AlertInactivity);
    TEST_ASSERT_TRUE(rig->ind.led == LedPattern::AlertActive);
    rig->pressOk();
    rig->flush();
    expectLast(kAdminPhone, "All clear");
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_inactivity_alert_goes_to_every_contact);
    RUN_TEST(test_alert_text_contains_fields);
    RUN_TEST(test_sos_hold_sends_immediately);
    RUN_TEST(test_short_sos_touch_is_ignored);
    RUN_TEST(test_sos_works_during_pause);
    RUN_TEST(test_sos_during_inactivity_alert_escalates);
    RUN_TEST(test_repeats_with_growing_pauses);
    RUN_TEST(test_contact_acknowledges);
    RUN_TEST(test_second_ack_says_already_accepted);
    RUN_TEST(test_ok_without_alert);
    RUN_TEST(test_led_blinks_sound_off_by_default);
    RUN_TEST(test_sound_on_until_ack_then_led_until_clear);
    RUN_TEST(test_activity_clears_inactivity_alert);
    RUN_TEST(test_acknowledged_alert_still_cleared_by_activity);
    RUN_TEST(test_button_does_not_clear_sos);
    RUN_TEST(test_monitoring_resumes_after_escalated_sos_is_acknowledged);
    RUN_TEST(test_unacknowledged_alert_is_resent_after_reboot);
    RUN_TEST(test_acknowledged_alert_survives_reboot_silently);
    return UNITY_END();
}
