// Сквозной сценарий на фейках (задача 5.4):
// 24 ч тишины -> предтревога -> тревога -> нет сети 20 мин -> доставка -> повтор -> OK -> нажатие кнопки.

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
    rig.clock.setUtc(kSomeUtc);  // 02.10 12:00 по местному времени
    rig.start();
    rig.configure();
    rig.pressOk();  // последняя активность: 02.10 12:00

    // 24 ч тишины: предтревога со звуком и миганием.
    runUntil(rig, 24 * kHour + kSecond);
    TEST_ASSERT_TRUE(rig.dev->state() == DeviceState::PreAlert);
    TEST_ASSERT_TRUE(rig.ind.buzzer == BuzzerPattern::PreAlert);

    // Сеть пропадает в льготный период: предтревога всё равно звучит («Предтревога без сети»).
    runUntil(rig, 24 * kHour + 10 * kMinute);
    rig.gw.network = false;
    runUntil(rig, 24 * kHour + 12 * kMinute);
    TEST_ASSERT_TRUE(rig.ind.buzzer == BuzzerPattern::PreAlert);
    TEST_ASSERT_TRUE(rig.ind.led == LedPattern::PreAlert);

    // Тревога поднимается без сети: ничего не уходит, прибор мигает.
    const Millis R = 24 * kHour + 15 * kMinute;
    runUntil(rig, R + kMinute + 30 * kSecond);
    TEST_ASSERT_TRUE(rig.dev->state() == DeviceState::AlertInactivity);
    TEST_ASSERT_TRUE(rig.ind.led == LedPattern::AlertActive);
    TEST_ASSERT_TRUE(rig.gw.sent.empty());

    // Сеть вернулась через 20 минут: уходит последний (самый свежий) раунд, по одному SMS на контакт.
    runUntil(rig, 24 * kHour + 30 * kMinute);
    rig.gw.network = true;
    runUntil(rig, 24 * kHour + 30 * kMinute + 5 * kSecond);
    TEST_ASSERT_EQUAL(2, (int)rig.gw.sent.size());

    // Следующий повтор по графику: через 1 ч после раунда в R+11 мин.
    runUntil(rig, R + 71 * kMinute + 5 * kSecond);
    TEST_ASSERT_EQUAL(4, (int)rig.gw.sent.size());

    // Петя подтверждает.
    runUntil(rig, R + 80 * kMinute);
    rig.sms(kUserPhone, "OK");
    rig.flush();

    // Через два часа после тревоги владелец нажимает кнопку (03.10 14:15).
    runUntil(rig, R + 2 * kHour);
    rig.pressOk();
    rig.flush();

    const Expected expected[] = {
        {kAdminPhone, "ТРЕВОГА! Тревожная кнопка: нет активности 1 сут (последняя 02.10 12:00)"},
        {kUserPhone, "ТРЕВОГА! Тревожная кнопка: нет активности 1 сут (последняя 02.10 12:00)"},
        {kAdminPhone, "ТРЕВОГА! Тревожная кнопка: нет активности 1 сут 1 ч"},
        {kUserPhone, "ТРЕВОГА! Тревожная кнопка: нет активности 1 сут 1 ч"},
        {kAdminPhone, "Тревожная кнопка: тревога принята контактом Петя."},
        {kUserPhone, "Тревога принята. Остальные контакты уведомлены."},
        {kAdminPhone, "Отбой: активность в 14:15 (Тревожная кнопка). Всё в порядке."},
        {kUserPhone, "Отбой: активность в 14:15 (Тревожная кнопка). Всё в порядке."},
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
