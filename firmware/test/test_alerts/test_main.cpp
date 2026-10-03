// Тревоги на приборе целиком (задача 4.3, спецификация alert-delivery).

#include <unity.h>

#include "rig.h"

using namespace fakes;
using namespace alarmcore;

static Rig* rig = nullptr;

// Наблюдение стартует в момент 0; предтревога в 24 ч, тревога в 24 ч 15 мин.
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

size_t alerts(const char* phone) { return rig->countTo(phone, "ТРЕВОГА!"); }
size_t soses(const char* phone) { return rig->countTo(phone, "SOS!"); }

void expectLast(const char* phone, const std::string& fragment) {
    std::string s = rig->lastTo(phone);
    TEST_ASSERT_TRUE_MESSAGE(contains(s, fragment), s.c_str());
}

}  // namespace

// --- Тревога неактивности ---

void test_inactivity_alert_goes_to_every_contact() {
    rig->sms(kAdminPhone, "ADD +4915112345678 Анна");
    runUntil(kRaise + 5 * kSecond);
    TEST_ASSERT_EQUAL(1, (int)alerts(kAdminPhone));
    TEST_ASSERT_EQUAL(1, (int)alerts(kUserPhone));
    TEST_ASSERT_EQUAL(1, (int)alerts(kUser2Phone));
    TEST_ASSERT_TRUE(rig->dev->state() == DeviceState::AlertInactivity);
}

void test_alert_text_contains_fields() {
    rig->pressOk();  // реальная активность в 12:00 по местному времени
    runUntil(kRaise + 5 * kSecond);
    std::string s = rig->lastTo(kAdminPhone);
    TEST_ASSERT_TRUE_MESSAGE(contains(s, "ТРЕВОГА! Тревожная кнопка: нет активности 1 сут"), s.c_str());
    TEST_ASSERT_TRUE_MESSAGE(contains(s, "(последняя 02.10 12:00)"), s.c_str());
    TEST_ASSERT_TRUE_MESSAGE(contains(s, "Питание: сеть, аккум. 100%"), s.c_str());
    TEST_ASSERT_TRUE_MESSAGE(contains(s, "Ответьте OK"), s.c_str());
}

// --- Тревога SOS ---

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
    // График повторов начался заново: следующая рассылка через минуту после SOS.
    rig->runFor(kMinute + 5 * kSecond);
    TEST_ASSERT_EQUAL(2, (int)soses(kAdminPhone));
}

// --- Повторы до подтверждения ---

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
    expectLast(kUserPhone, "Тревога принята");
    expectLast(kAdminPhone, "Тревожная кнопка: тревога принята контактом Петя");
    rig->runFor(24 * kHour);
    TEST_ASSERT_EQUAL(1, (int)alerts(kAdminPhone));  // повторов больше нет
    TEST_ASSERT_TRUE(rig->dev->alerts().acked());
}

void test_second_ack_says_already_accepted() {
    runUntil(kRaise + 5 * kSecond);
    rig->sms(kUserPhone, "OK");
    rig->sms(kAdminPhone, "ОК");
    expectLast(kAdminPhone, "уже принята контактом Петя");
}

void test_ok_without_alert() {
    rig->sms(kUserPhone, "OK");
    expectLast(kUserPhone, "Активной тревоги нет");
}

// --- Индикация активной тревоги ---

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
    TEST_ASSERT_TRUE(rig->ind.led == LedPattern::AlertActive);  // мигание до отбоя
    rig->pressOk();
    TEST_ASSERT_TRUE(rig->ind.led == LedPattern::Normal);
}

// --- Отбой ---

void test_activity_clears_inactivity_alert() {
    runUntil(kRaise + 5 * kMinute);  // 03.10 12:20 по местному времени
    rig->pressOk();
    rig->flush();
    expectLast(kAdminPhone, "Отбой: активность в 12:20");
    expectLast(kUserPhone, "Отбой: активность в 12:20");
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
    expectLast(kAdminPhone, "Отбой");
}

void test_button_does_not_clear_sos() {
    rig->holdSos(2100);
    rig->pressOk();
    rig->flush();
    TEST_ASSERT_TRUE(rig->dev->state() == DeviceState::AlertSos);
    TEST_ASSERT_EQUAL(0, (int)rig->countTo(kAdminPhone, "Отбой"));
    rig->sms(kAdminPhone, "OK");
    TEST_ASSERT_TRUE(rig->dev->state() == DeviceState::Monitoring);
    rig->flush();
    expectLast(kUserPhone, "принята контактом Саша");
}

void test_monitoring_resumes_after_escalated_sos_is_acknowledged() {
    runUntil(kRaise + 30 * kSecond);  // тревога неактивности
    rig->holdSos(2100);               // поверх неё SOS
    rig->sms(kUserPhone, "OK");       // SOS подтверждён
    TEST_ASSERT_TRUE(rig->dev->state() == DeviceState::Monitoring);
    TEST_ASSERT_TRUE(rig->dev->monitorPhase() == MonitorPhase::Monitoring);
    // Наблюдение идёт заново: через порог и льготный период — новая тревога неактивности.
    size_t before = alerts(kAdminPhone);
    rig->runFor(kRaise + 10 * kSecond);
    TEST_ASSERT_EQUAL((int)before + 1, (int)alerts(kAdminPhone));
}

// --- Перезапуск посреди тревоги ---

void test_unacknowledged_alert_is_resent_after_reboot() {
    runUntil(kRaise + 5 * kSecond);
    rig->reboot(kMinute);
    rig->flush();
    TEST_ASSERT_EQUAL(2, (int)alerts(kAdminPhone));  // исходная рассылка + повтор после перезапуска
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
    expectLast(kAdminPhone, "Отбой");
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
