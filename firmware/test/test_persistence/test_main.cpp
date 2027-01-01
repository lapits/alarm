// Сохранение отсчёта и паузы при перезапуске (задача 3.4, требование
// «Сохранение состояния при перезапуске» спецификации activity-monitoring).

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

// Сценарий «Перезапуск с известным временем».
void test_reboot_with_time_restores_countdown() {
    rig->pressOk();
    rig->runFor(10 * kHour);
    rig->reboot(0);
    expectStatus("До предтревоги: 14 ч");
    expectStatus("Активность: 02.10 12:00, 10 ч назад");
}

void test_offline_time_counts_too() {
    rig->pressOk();
    rig->runFor(10 * kHour);
    rig->reboot(5 * kHour);  // прибор был выключен 5 часов
    expectStatus("До предтревоги: 9 ч");
}

void test_reboot_overdue_goes_to_prealert() {
    rig->pressOk();
    rig->runFor(20 * kHour);
    rig->reboot(10 * kHour);
    rig->runFor(kSecond);
    TEST_ASSERT_TRUE(rig->dev->monitorPhase() == MonitorPhase::PreAlert);
}

// Сценарий «Перезапуск без времени».
void test_reboot_without_time_counts_full_threshold_from_boot() {
    rig->pressOk();
    rig->runFor(10 * kHour);
    rig->clock.clearUtc();
    rig->reboot(0);
    expectStatus("До предтревоги: 1 сут");

    // Время пришло позже, активности после включения не было — отсчёт восстанавливается.
    rig->runFor(10 * kMinute);
    rig->clock.setUtc(kSomeUtc + 10 * 3600 + 600);
    rig->runFor(kSecond);
    expectStatus("До предтревоги: 13 ч 50 мин");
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
    expectStatus("До предтревоги: 1 сут");
}

void test_activity_writes_are_throttled() {
    rig->sms(kAdminPhone, "MOTION ON");
    int before = rig->storage.saveCount["state"];
    for (int i = 0; i < 60; ++i) {  // движение каждую минуту в течение часа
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
    // Реальная последняя активность была только что; после перезапуска отсчёт
    // может идти от момента не более чем на 10 минут раньше.
    bool ok = contains(s, "До предтревоги: 23 ч 5") || contains(s, "До предтревоги: 1 сут");
    TEST_ASSERT_TRUE_MESSAGE(ok, s.c_str());
}

void test_pause_survives_reboot() {
    rig->sms(kUserPhone, "PAUSE 3d");
    rig->runFor(kDay);
    rig->reboot(kHour);
    TEST_ASSERT_TRUE(rig->dev->monitorPhase() == MonitorPhase::Paused);
    expectStatus("пауза до 05.10 12:00");
}

void test_pause_that_ended_while_offline_counts_from_its_end() {
    rig->sms(kUserPhone, "PAUSE 12h");
    rig->runFor(kHour);
    rig->reboot(24 * kHour);  // пауза закончилась через 11 ч после выключения
    TEST_ASSERT_TRUE(rig->dev->monitorPhase() == MonitorPhase::Monitoring);
    expectStatus("До предтревоги: 11 ч");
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
    TEST_ASSERT_TRUE(contains(rig->console_("STATUS"), "Состояние не сохранено"));
    TEST_ASSERT_TRUE(rig->countTo(kAdminPhone, "SOS!") > 0);
    rig->runFor(4 * kSecond, 1);
    TEST_ASSERT_EQUAL(before + 3, rig->storage.attempts[kStateKey]); // 0, 1, 3 с
    rig->storage.failWrites = false;
    rig->runFor(4 * kSecond);
    TEST_ASSERT_FALSE(rig->dev->snapshot().stateWriteFailed);
    TEST_ASSERT_TRUE(rig->console.contains("Запись восстановлена"));
    rig->reboot(0);
    TEST_ASSERT_TRUE(rig->dev->state() == DeviceState::AlertSos);
}

void test_retry_saves_latest_ack_instead_of_stale_sos() {
    rig->holdSos(2200);
    TEST_ASSERT_TRUE(loadState(rig->storage).alertActive);
    rig->storage.failWrites = true;
    TEST_ASSERT_TRUE(contains(rig->console_("OK"), "Состояние не сохранено"));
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
    TEST_ASSERT_TRUE(contains(rig->console_("PAUSE 3h"), "Состояние не сохранено"));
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
