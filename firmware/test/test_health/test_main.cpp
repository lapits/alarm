// Здоровье прибора: питание, аккумулятор, уведомление о включении, heartbeat
// (задачи 5.1, 5.2, спецификация device-health).

#include <unity.h>

#include "rig.h"

using namespace fakes;
using namespace alarmcore;

static Rig* rig = nullptr;

void setUp() {
    rig = new Rig();
    rig->clock.setTz(180);
    rig->clock.setUtc(kSomeUtc);  // 02.10 12:00 по местному времени
    rig->start();
    rig->configure();
}

void tearDown() { delete rig; }

namespace {

void runUntil(Millis t, Millis step = kSecond) {
    if (t > rig->clock.monoMs()) rig->runFor(t - rig->clock.monoMs(), step);
}

void expectLast(const char* phone, const std::string& fragment) {
    std::string s = rig->lastTo(phone);
    TEST_ASSERT_TRUE_MESSAGE(contains(s, fragment), s.c_str());
}

}  // namespace

// --- Контроль питания ---

// Сценарий «Отключили свет».
void test_power_outage_and_restore() {
    rig->power.battery = 85;
    rig->power.external = false;
    rig->runFor(kMinute + 50 * kSecond);
    TEST_ASSERT_EQUAL(0, (int)rig->countTo(kAdminPhone, "сетевого питания"));
    rig->runFor(15 * kSecond);
    expectLast(kAdminPhone, "Тревожная кнопка: нет сетевого питания, работаю от аккумулятора (85%)");
    TEST_ASSERT_TRUE(rig->gw.sentTo(kUserPhone).empty());  // только администраторам

    rig->runFor(8 * kMinute);
    rig->power.external = true;
    rig->power.battery = 80;
    rig->runFor(5 * kSecond);
    expectLast(kAdminPhone, "питание восстановлено, аккумулятор 80%");
    TEST_ASSERT_TRUE(rig->gw.sentTo(kUserPhone).empty());
}

// Сценарий «Кратковременный провал».
void test_short_dip_sends_nothing() {
    rig->power.external = false;
    rig->runFor(30 * kSecond);
    rig->power.external = true;
    rig->runFor(5 * kMinute);
    TEST_ASSERT_TRUE(rig->gw.sent.empty());
}

// Сценарий «Аккумулятор садится».
void test_battery_low_warns_once_then_critical() {
    rig->power.external = false;
    rig->power.battery = 50;
    rig->runFor(3 * kMinute);
    rig->power.battery = 20;
    rig->runFor(kMinute);
    rig->power.battery = 18;
    rig->runFor(kHour);
    TEST_ASSERT_EQUAL(1, (int)rig->countTo(kAdminPhone, "низкий заряд аккумулятора, 20%"));
    rig->power.battery = 5;
    rig->runFor(kMinute);
    expectLast(kAdminPhone, "аккумулятор разряжен (5%), прибор скоро отключится");
    rig->power.battery = 4;
    rig->runFor(kMinute);
    TEST_ASSERT_EQUAL(1, (int)rig->countTo(kAdminPhone, "разряжен"));
}

void test_low_battery_on_mains_is_not_reported() {
    rig->power.external = true;
    rig->power.battery = 10;  // заряжается
    rig->runFor(kHour);
    TEST_ASSERT_TRUE(rig->gw.sent.empty());
}

// --- Уведомление о включении ---

void test_boot_notification_after_watchdog() {
    rig->reboot(kMinute, ResetReason::Watchdog);
    rig->flush();
    expectLast(kAdminPhone, "Тревожная кнопка: прибор перезапущен (watchdog). Состояние: наблюдение");
    TEST_ASSERT_TRUE(rig->gw.sentTo(kUserPhone).empty());
}

void test_boot_notification_after_power_on() {
    rig->reboot(kMinute, ResetReason::PowerOn);
    rig->flush();
    expectLast(kAdminPhone, "прибор включён");
}

void test_unconfigured_boot_sends_nothing() {
    Rig fresh;
    fresh.start(ResetReason::Watchdog);
    fresh.flush();
    TEST_ASSERT_TRUE(fresh.gw.sent.empty());
}

// --- Периодический heartbeat ---

// Сценарий «Плановый heartbeat».
void test_heartbeat_every_seven_days_at_noon() {
    runUntil(7 * kDay - kMinute, 5 * kSecond);  // 09.10 11:59
    TEST_ASSERT_EQUAL(0, (int)rig->countTo(kAdminPhone, "прибор работает"));
    runUntil(7 * kDay + 10 * kSecond, kSecond);  // 09.10 12:00
    expectLast(kAdminPhone, "Тревожная кнопка: прибор работает. Состояние:");
    TEST_ASSERT_EQUAL(0, (int)rig->countTo(kUserPhone, "прибор работает"));  // только администраторам
    runUntil(14 * kDay + 10 * kSecond, 5 * kSecond);
    TEST_ASSERT_EQUAL(2, (int)rig->countTo(kAdminPhone, "прибор работает"));
}

// Сценарий «Heartbeat выключен».
void test_heartbeat_off() {
    rig->sms(kAdminPhone, "HEARTBEAT OFF");
    runUntil(8 * kDay, 5 * kSecond);
    TEST_ASSERT_EQUAL(0, (int)rig->countTo(kAdminPhone, "прибор работает"));
}

void test_heartbeat_schedule_survives_reboot() {
    runUntil(5 * kDay, 5 * kSecond);
    rig->reboot(kHour);
    runUntil(2 * kDay - kHour - kMinute, 5 * kSecond);  // 09.10 11:59
    TEST_ASSERT_EQUAL(0, (int)rig->countTo(kAdminPhone, "прибор работает"));
    runUntil(2 * kDay - kHour + 10 * kSecond, kSecond);
    TEST_ASSERT_EQUAL(1, (int)rig->countTo(kAdminPhone, "прибор работает"));
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_power_outage_and_restore);
    RUN_TEST(test_short_dip_sends_nothing);
    RUN_TEST(test_battery_low_warns_once_then_critical);
    RUN_TEST(test_low_battery_on_mains_is_not_reported);
    RUN_TEST(test_boot_notification_after_watchdog);
    RUN_TEST(test_boot_notification_after_power_on);
    RUN_TEST(test_unconfigured_boot_sends_nothing);
    RUN_TEST(test_heartbeat_every_seven_days_at_noon);
    RUN_TEST(test_heartbeat_off);
    RUN_TEST(test_heartbeat_schedule_survives_reboot);
    return UNITY_END();
}
