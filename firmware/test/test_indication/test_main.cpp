// Шаблоны индикации по состоянию прибора (задача 5.3, требования «Локальная индикация
// состояния» спецификации device-health и «Индикация активной тревоги» спецификации alert-delivery).

#include <unity.h>

#include "alarm/indication.h"
#include "rig.h"

using namespace alarmcore;

void setUp() {}
void tearDown() {}

void test_led_table() {
    const struct {
        DeviceState state;
        bool network;
        bool lowBattery;
        LedPattern expected;
    } rows[] = {
        {DeviceState::Monitoring, true, false, LedPattern::Normal},
        {DeviceState::Paused, true, false, LedPattern::Normal},
        {DeviceState::Monitoring, false, false, LedPattern::NoNetwork},
        {DeviceState::Monitoring, true, true, LedPattern::LowBattery},
        {DeviceState::Monitoring, false, true, LedPattern::NoNetwork},  // нет сети важнее заряда
        {DeviceState::Unconfigured, false, true, LedPattern::Unconfigured},
        {DeviceState::PreAlert, false, true, LedPattern::PreAlert},
        {DeviceState::AlertInactivity, false, true, LedPattern::AlertActive},
        {DeviceState::AlertSos, true, false, LedPattern::AlertActive},
    };
    for (const auto& r : rows) TEST_ASSERT_TRUE(ledFor(r.state, r.network, r.lowBattery) == r.expected);
}

void test_buzzer_table() {
    TEST_ASSERT_TRUE(buzzerFor(DeviceState::Monitoring, false, true) == BuzzerPattern::Off);
    TEST_ASSERT_TRUE(buzzerFor(DeviceState::PreAlert, false, false) == BuzzerPattern::PreAlert);
    TEST_ASSERT_TRUE(buzzerFor(DeviceState::AlertInactivity, false, false) == BuzzerPattern::Off);
    TEST_ASSERT_TRUE(buzzerFor(DeviceState::AlertInactivity, false, true) == BuzzerPattern::AlertReminder);
    TEST_ASSERT_TRUE(buzzerFor(DeviceState::AlertInactivity, true, true) == BuzzerPattern::Off);
    TEST_ASSERT_TRUE(buzzerFor(DeviceState::AlertSos, false, true) == BuzzerPattern::AlertReminder);
}

// Сценарий «Пропала сеть» на приборе целиком.
void test_device_network_loss_and_low_battery() {
    fakes::Rig rig;
    rig.start();
    rig.configure();
    rig.tick();
    TEST_ASSERT_TRUE(rig.ind.led == LedPattern::Normal);
    rig.gw.network = false;
    rig.tick();
    TEST_ASSERT_TRUE(rig.ind.led == LedPattern::NoNetwork);
    rig.gw.network = true;
    rig.tick();
    TEST_ASSERT_TRUE(rig.ind.led == LedPattern::Normal);
    rig.power.external = false;
    rig.power.battery = 15;
    rig.tick();
    TEST_ASSERT_TRUE(rig.ind.led == LedPattern::LowBattery);
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_led_table);
    RUN_TEST(test_buzzer_table);
    RUN_TEST(test_device_network_loss_and_low_battery);
    return UNITY_END();
}
