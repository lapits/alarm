// Preserve countdown and pause across restarts (task 3.4, state restoration
// requirement from the activity-monitoring specification).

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

void expectStatus(const std::string& fragment) {
    std::string s = status();
    TEST_ASSERT_TRUE_MESSAGE(contains(s, fragment), s.c_str());
}

}  // namespace

// Restart with known wall time.
void test_reboot_with_time_restores_countdown() {
    rig->pressOk();
    rig->runFor(10 * kHour);
    rig->reboot(0);
    expectStatus("Reminder in: 14 h");
    expectStatus("Last activity: 02.10 12:00, 10 h ago");
}

void test_offline_time_counts_too() {
    rig->pressOk();
    rig->runFor(10 * kHour);
    rig->reboot(5 * kHour);  // powered off for 5 hours
    expectStatus("Reminder in: 9 h");
}

void test_reboot_overdue_goes_to_prealert() {
    rig->pressOk();
    rig->runFor(20 * kHour);
    rig->reboot(10 * kHour);
    rig->runFor(kSecond);
    TEST_ASSERT_TRUE(rig->dev->monitorPhase() == MonitorPhase::PreAlert);
}

// Restart without wall time.
void test_reboot_without_time_counts_full_threshold_from_boot() {
    rig->pressOk();
    rig->runFor(10 * kHour);
    rig->clock.clearUtc();
    rig->reboot(0);
    expectStatus("Reminder in: 1 d");

    // Clock available later, no activity since startup. Restore the countdown.
    rig->runFor(10 * kMinute);
    rig->clock.setUtc(kSomeUtc + 10 * 3600 + 600);
    rig->runFor(kSecond);
    expectStatus("Reminder in: 13 h 50 min");
}

void test_activity_after_boot_wins_over_saved_state() {
    rig->pressOk();
    rig->runFor(10 * kHour);
    rig->clock.clearUtc();
    rig->reboot(0);
    rig->runFor(kMinute);
    rig->pressOk();
    rig->clock.setUtc(kSomeUtc + 10 * 3600 + 60);
    rig->runFor(kSecond);
    expectStatus("Reminder in: 1 d");
}

void test_activity_writes_are_throttled() {
    rig->sms(kAdminPhone, "MOTION ON");
    int before = rig->storage.saveCount["state"];
    for (int i = 0; i < 60; ++i) {  // motion every minute for an hour
        rig->motionPulse();
        rig->runFor(kMinute - 2500);
    }
    int writes = rig->storage.saveCount["state"] - before;
    TEST_ASSERT_TRUE_MESSAGE(writes >= 2 && writes <= 8, std::to_string(writes).c_str());
}

void test_throttled_countdown_is_at_most_ten_minutes_shorter() {
    rig->sms(kAdminPhone, "MOTION ON");
    for (int i = 0; i < 30; ++i) {
        rig->motionPulse();
        rig->runFor(kMinute - 2500);
    }
    rig->reboot(0);
    std::string s = status();
    // The most recent activity was just now. After restart the timer
    // may count from a point up to 10 minutes earlier.
    bool ok = contains(s, "Reminder in: 23 h 5") || contains(s, "Reminder in: 1 d");
    TEST_ASSERT_TRUE_MESSAGE(ok, s.c_str());
}

void test_pause_survives_reboot() {
    rig->sms(kUserPhone, "PAUSE 3d");
    rig->runFor(kDay);
    rig->reboot(kHour);
    TEST_ASSERT_TRUE(rig->dev->monitorPhase() == MonitorPhase::Paused);
    expectStatus("paused until 05.10 12:00");
}

void test_pause_that_ended_while_offline_counts_from_its_end() {
    rig->sms(kUserPhone, "PAUSE 12h");
    rig->runFor(kHour);
    rig->reboot(24 * kHour);  // the pause expired 11 h after shutdown
    TEST_ASSERT_TRUE(rig->dev->monitorPhase() == MonitorPhase::Monitoring);
    expectStatus("Reminder in: 11 h");
}

void test_state_changes_are_saved_immediately() {
    rig->pressOk();
    int before = rig->storage.saveCount["state"];
    rig->sms(kUserPhone, "PAUSE 1d");
    TEST_ASSERT_EQUAL(before + 1, rig->storage.saveCount["state"]);
    rig->sms(kUserPhone, "RESUME");
    TEST_ASSERT_EQUAL(before + 2, rig->storage.saveCount["state"]);
}

void test_sos_retries_after_write_error_and_survives_reboot() {
    rig->clock.clearUtc();
    rig->reboot(0);
    rig->storage.failWrites = true;
    int before = rig->storage.attempts[kStateKey];
    rig->holdSos(2200);
    TEST_ASSERT_TRUE(rig->dev->state() == DeviceState::AlertSos);
    TEST_ASSERT_TRUE(rig->dev->snapshot().stateWriteFailed);
    TEST_ASSERT_TRUE(contains(rig->console_("STATUS"), "State not saved"));
    TEST_ASSERT_TRUE(rig->countTo(kAdminPhone, "SOS!") > 0);
    rig->runFor(4 * kSecond, 1);
    TEST_ASSERT_EQUAL(before + 3, rig->storage.attempts[kStateKey]); // 0, 1, 3 s
    rig->storage.failWrites = false;
    rig->runFor(4 * kSecond);
    TEST_ASSERT_FALSE(rig->dev->snapshot().stateWriteFailed);
    TEST_ASSERT_TRUE(rig->console.contains("Storage recovered"));
    rig->reboot(0);
    TEST_ASSERT_TRUE(rig->dev->state() == DeviceState::AlertSos);
}

void test_retry_saves_latest_ack_instead_of_stale_sos() {
    rig->holdSos(2200);
    TEST_ASSERT_TRUE(loadState(rig->storage).alertActive);
    rig->storage.failWrites = true;
    TEST_ASSERT_TRUE(contains(rig->console_("OK"), "State not saved"));
    TEST_ASSERT_TRUE(rig->dev->state() == DeviceState::Monitoring);
    TEST_ASSERT_TRUE(loadState(rig->storage).alertActive);
    rig->storage.failWrites = false;
    rig->runFor(kSecond, 10);
    TEST_ASSERT_FALSE(loadState(rig->storage).alertActive);
    rig->reboot(0);
    TEST_ASSERT_TRUE(rig->dev->state() == DeviceState::Monitoring);
}

void test_new_sos_bypasses_backoff_and_cancels_pending_retry() {
    rig->storage.failWrites = true;
    TEST_ASSERT_TRUE(contains(rig->console_("PAUSE 3h"), "State not saved"));
    rig->runFor(16 * kSecond);
    rig->storage.failWrites = false;
    int before = rig->storage.saveCount[kStateKey];
    rig->holdSos(2200);
    TEST_ASSERT_TRUE(loadState(rig->storage).alertActive);
    rig->runFor(20 * kSecond);
    TEST_ASSERT_EQUAL(before + 1, rig->storage.saveCount[kStateKey]);
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_sos_retries_after_write_error_and_survives_reboot);
    RUN_TEST(test_retry_saves_latest_ack_instead_of_stale_sos);
    RUN_TEST(test_new_sos_bypasses_backoff_and_cancels_pending_retry);
    RUN_TEST(test_reboot_with_time_restores_countdown);
    RUN_TEST(test_offline_time_counts_too);
    RUN_TEST(test_reboot_overdue_goes_to_prealert);
    RUN_TEST(test_reboot_without_time_counts_full_threshold_from_boot);
    RUN_TEST(test_activity_after_boot_wins_over_saved_state);
    RUN_TEST(test_activity_writes_are_throttled);
    RUN_TEST(test_throttled_countdown_is_at_most_ten_minutes_shorter);
    RUN_TEST(test_pause_survives_reboot);
    RUN_TEST(test_pause_that_ended_while_offline_counts_from_its_end);
    RUN_TEST(test_state_changes_are_saved_immediately);
    return UNITY_END();
}
