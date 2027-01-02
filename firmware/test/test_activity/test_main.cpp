// End-to-end activity monitoring (tasks 3.2 and 3.3
// in the activity-monitoring specification).

#include <unity.h>

#include "rig.h"

using namespace fakes;
using namespace alarmcore;

static Rig* rig = nullptr;

void setUp() {
    rig = new Rig();
    rig->clock.setTz(180);
    rig->clock.setUtc(kSomeUtc);
    rig->start();
    rig->configure();
}

void tearDown() { delete rig; }

namespace {

std::string status() {
    rig->sms(kAdminPhone, "STATUS");
    return rig->lastTo(kAdminPhone);
}

}  // namespace

// --- Activity sources ---

void test_button_press_resets_timer() {
    rig->runFor(20 * kHour);
    rig->pressOk();
    TEST_ASSERT_TRUE(rig->ind.beeps.size() == 1 && rig->ind.beeps[0] == Beep::Click);
    rig->runFor(20 * kHour);
    TEST_ASSERT_TRUE(rig->dev->monitorPhase() == MonitorPhase::Monitoring);
    TEST_ASSERT_TRUE(contains(status(), "Reminder in: 4 h"));
}

void test_button_counts_with_motion_sensor_on() {
    rig->sms(kAdminPhone, "MOTION ON");
    rig->runFor(20 * kHour);
    rig->pressOk();
    rig->runFor(20 * kHour);
    TEST_ASSERT_TRUE(rig->dev->monitorPhase() == MonitorPhase::Monitoring);
}

void test_motion_ignored_when_sensor_off() {
    rig->runFor(20 * kHour);
    rig->motionPulse();
    rig->runFor(30 * kSecond);
    rig->motionPulse();
    rig->runFor(4 * kHour);
    TEST_ASSERT_TRUE(rig->dev->monitorPhase() == MonitorPhase::PreAlert);
}

void test_confirmed_motion_counts_when_sensor_on() {
    rig->sms(kAdminPhone, "MOTION ON");
    rig->runFor(20 * kHour);
    rig->motionPulse();
    rig->runFor(30 * kSecond);
    rig->motionPulse();  // the second pulse in the window confirms motion
    rig->runFor(20 * kHour);
    TEST_ASSERT_TRUE(rig->dev->monitorPhase() == MonitorPhase::Monitoring);
}

void test_single_motion_does_not_count() {
    rig->sms(kAdminPhone, "MOTION ON");
    rig->runFor(20 * kHour);
    rig->motionPulse();
    rig->runFor(4 * kHour);
    TEST_ASSERT_TRUE(rig->dev->monitorPhase() == MonitorPhase::PreAlert);
}

// --- Inactivity timer and reminder ---

void test_threshold_not_reached() {
    rig->runFor(24 * kHour - kMinute);
    TEST_ASSERT_TRUE(rig->dev->monitorPhase() == MonitorPhase::Monitoring);
    TEST_ASSERT_TRUE(rig->ind.buzzer == BuzzerPattern::Off);
}

void test_threshold_reached_starts_prealert() {
    rig->runFor(24 * kHour + kSecond);
    TEST_ASSERT_TRUE(rig->dev->monitorPhase() == MonitorPhase::PreAlert);
    TEST_ASSERT_TRUE(rig->ind.led == LedPattern::PreAlert);
    TEST_ASSERT_TRUE(rig->ind.buzzer == BuzzerPattern::PreAlert);
}

void test_owner_cancels_prealert() {
    rig->runFor(24 * kHour + 5 * kMinute);
    rig->pressOk();
    TEST_ASSERT_TRUE(rig->dev->monitorPhase() == MonitorPhase::Monitoring);
    TEST_ASSERT_TRUE(rig->ind.buzzer == BuzzerPattern::Off);
    rig->runFor(20 * kMinute);  // the grace period would have expired long ago
    TEST_ASSERT_TRUE(rig->dev->monitorPhase() == MonitorPhase::Monitoring);
}

void test_prealert_not_cancelled_times_out() {
    rig->runFor(24 * kHour + 15 * kMinute + kSecond);
    TEST_ASSERT_TRUE(rig->dev->monitorPhase() == MonitorPhase::TimedOut);
}

void test_changed_threshold_and_grace_apply() {
    rig->sms(kAdminPhone, "TIMEOUT 2");
    rig->sms(kAdminPhone, "GRACE 1");
    rig->runFor(2 * kHour + kSecond);
    TEST_ASSERT_TRUE(rig->dev->monitorPhase() == MonitorPhase::PreAlert);
    rig->runFor(kMinute);
    TEST_ASSERT_TRUE(rig->dev->monitorPhase() == MonitorPhase::TimedOut);
}

// --- Pausing monitoring ---

void test_pause_expires_and_full_threshold_restarts() {
    rig->sms(kUserPhone, "PAUSE 3d");
    TEST_ASSERT_TRUE(contains(rig->lastTo(kUserPhone), "Paused until 05.10 12:00"));
    TEST_ASSERT_TRUE(rig->gw.sentTo(kAdminPhone).empty());  // no broadcast to others
    rig->runFor(3 * kDay + kSecond);
    TEST_ASSERT_TRUE(rig->dev->monitorPhase() == MonitorPhase::Monitoring);
    rig->runFor(23 * kHour);
    TEST_ASSERT_TRUE(rig->dev->monitorPhase() == MonitorPhase::Monitoring);
    rig->runFor(kHour);
    TEST_ASSERT_TRUE(rig->dev->monitorPhase() == MonitorPhase::PreAlert);
}

void test_button_ends_pause_early() {
    rig->sms(kUserPhone, "PAUSE 3d");
    rig->runFor(kDay);
    rig->pressOk();
    TEST_ASSERT_TRUE(rig->dev->monitorPhase() == MonitorPhase::Monitoring);
    { std::string st = status(); TEST_ASSERT_TRUE_MESSAGE(contains(st, "Reminder in: 1 d"), st.c_str()); }
}

// The button must always count. With motion enabled, the resident
// can hear the reminder and press the button to prevent an alert.
void test_button_cancels_prealert_with_motion_sensor_on() {
    rig->sms(kAdminPhone, "MOTION ON");
    rig->runFor(24 * kHour + 5 * kMinute);
    TEST_ASSERT_TRUE(rig->dev->monitorPhase() == MonitorPhase::PreAlert);
    rig->pressOk();
    TEST_ASSERT_TRUE(rig->dev->monitorPhase() == MonitorPhase::Monitoring);
    rig->runFor(20 * kMinute);
    TEST_ASSERT_TRUE(rig->dev->monitorPhase() == MonitorPhase::Monitoring);
}

void test_motion_during_pause_is_ignored() {
    rig->sms(kAdminPhone, "MOTION ON");
    rig->sms(kUserPhone, "PAUSE 1d");
    rig->motionPulse();
    rig->runFor(30 * kSecond);
    rig->motionPulse();
    TEST_ASSERT_TRUE(rig->dev->monitorPhase() == MonitorPhase::Paused);
}

void test_resume_command() {
    rig->sms(kUserPhone, "RESUME");
    TEST_ASSERT_TRUE(contains(rig->lastTo(kUserPhone), "Monitoring is already active"));
    rig->sms(kUserPhone, "PAUSE 12h");
    rig->sms(kUserPhone, "RESUME");
    { std::string r = rig->lastTo(kUserPhone); TEST_ASSERT_TRUE_MESSAGE(contains(r, "Monitoring resumed. Reminder in: 1 d"), r.c_str()); }
    TEST_ASSERT_TRUE(rig->dev->monitorPhase() == MonitorPhase::Monitoring);
}

void test_status_shows_pause_and_activity() {
    rig->runFor(2 * kHour);
    rig->pressOk();
    rig->runFor(kHour);
    std::string s = status();
    TEST_ASSERT_TRUE(contains(s, "monitoring"));
    TEST_ASSERT_TRUE(contains(s, "Last activity: 02.10 14:00, 1 h ago"));
    TEST_ASSERT_TRUE(contains(s, "Reminder in: 23 h"));
    rig->sms(kUserPhone, "PAUSE 1d");
    TEST_ASSERT_TRUE(contains(status(), "paused until 03.10 15:00"));
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_button_press_resets_timer);
    RUN_TEST(test_button_counts_with_motion_sensor_on);
    RUN_TEST(test_motion_ignored_when_sensor_off);
    RUN_TEST(test_confirmed_motion_counts_when_sensor_on);
    RUN_TEST(test_single_motion_does_not_count);
    RUN_TEST(test_threshold_not_reached);
    RUN_TEST(test_threshold_reached_starts_prealert);
    RUN_TEST(test_owner_cancels_prealert);
    RUN_TEST(test_prealert_not_cancelled_times_out);
    RUN_TEST(test_changed_threshold_and_grace_apply);
    RUN_TEST(test_pause_expires_and_full_threshold_restarts);
    RUN_TEST(test_button_ends_pause_early);
    RUN_TEST(test_button_cancels_prealert_with_motion_sensor_on);
    RUN_TEST(test_motion_during_pause_is_ignored);
    RUN_TEST(test_resume_command);
    RUN_TEST(test_status_shows_pause_and_activity);
    return UNITY_END();
}
