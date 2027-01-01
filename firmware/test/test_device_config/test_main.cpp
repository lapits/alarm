// Прибор целиком: первичная настройка через консоль, хранение настроек,
// ответы на SMS-команды (задачи 2.3 и 2.4).

#include <unity.h>

#include "rig.h"

using namespace fakes;
using namespace alarmcore;

static Rig* rig = nullptr;

void setUp() { rig = new Rig(); }
void tearDown() { delete rig; }

// Сценарий «Новый прибор».
void test_new_device_shows_unconfigured_and_waits_for_console() {
    rig->start();
    TEST_ASSERT_TRUE(rig->ind.led == LedPattern::Unconfigured);
    TEST_ASSERT_TRUE(rig->console.contains("не настроен"));
    TEST_ASSERT_TRUE(rig->dev->state() == DeviceState::Unconfigured);

    // SMS-команды не принимаются, пока нет администратора.
    rig->sms(kAdminPhone, "STATUS");
    TEST_ASSERT_TRUE(rig->gw.sent.empty());
    TEST_ASSERT_TRUE(rig->console.contains("проигнорировано"));
}

// Сценарий «Добавление первого администратора».
void test_first_admin_via_console_enables_sms_commands() {
    rig->start();
    std::string reply = rig->console_("ADD +79001234567 ADMIN");
    TEST_ASSERT_TRUE(contains(reply, "Контакт добавлен"));
    rig->tick();
    TEST_ASSERT_TRUE(rig->ind.led == LedPattern::Normal);

    rig->sms(kAdminPhone, "STATUS");
    TEST_ASSERT_TRUE(contains(rig->lastTo(kAdminPhone), "Тревожная кнопка: наблюдение"));
}

// Сценарий «Настройки после отключения питания».
void test_settings_survive_power_loss() {
    rig->start();
    rig->configure();
    rig->sms(kAdminPhone, "TIMEOUT 36");
    TEST_ASSERT_EQUAL_STRING("Порог: 36 ч", rig->lastTo(kAdminPhone).c_str());

    rig->reboot(kHour);
    TEST_ASSERT_EQUAL(36, rig->dev->settings().timeoutHours);
    TEST_ASSERT_EQUAL(2, (int)rig->dev->settings().contacts.size());
    TEST_ASSERT_EQUAL_STRING("Саша", rig->dev->settings().contacts[0].name.c_str());
}

void test_unknown_sender_gets_no_reply() {
    rig->start();
    rig->configure();
    rig->sms("+70000000000", "STATUS");
    TEST_ASSERT_TRUE(rig->gw.sentTo("+70000000000").empty());
}

void test_reply_goes_to_sender_in_its_format() {
    rig->start();
    rig->configure();
    rig->sms("89007654321", "HELP");
    TEST_ASSERT_TRUE(contains(rig->lastTo("89007654321"), "STATUS"));
}

void test_test_command_reaches_all_contacts() {
    rig->start();
    rig->configure();
    rig->sms(kUserPhone, "TEST");
    rig->flush();
    TEST_ASSERT_EQUAL(1, (int)rig->countTo(kAdminPhone, "ТЕСТ"));
    TEST_ASSERT_EQUAL(1, (int)rig->countTo(kUserPhone, "ТЕСТ"));
    TEST_ASSERT_EQUAL(1, (int)rig->countTo(kUserPhone, "Тест отправлен всем контактам: 2"));
    TEST_ASSERT_TRUE(rig->gw.dialed.empty());  // TEST не звонит
}

void test_failed_first_admin_does_not_enable_monitoring() {
    rig->start();
    rig->storage.failWrites = true;
    auto reply = rig->console_(std::string("ADD ") + kAdminPhone + " ADMIN");
    TEST_ASSERT_TRUE(contains(reply, "Настройки не изменены"));
    TEST_ASSERT_TRUE(rig->dev->state() == DeviceState::Unconfigured);
    TEST_ASSERT_TRUE(rig->dev->settings().contacts.empty());
    TEST_ASSERT_EQUAL(0, rig->storage.attempts[kStateKey]);
    rig->storage.failWrites = false;
    rig->configure();
    TEST_ASSERT_TRUE(rig->dev->state() == DeviceState::Monitoring);
}

void test_failed_changes_preserve_limits_contacts_and_access() {
    rig->start();
    rig->configure();
    rig->storage.failWrites = true;
    rig->sms(kAdminPhone, "TIMEOUT 5");
    TEST_ASSERT_TRUE(contains(rig->lastTo(kAdminPhone), "Настройки не изменены"));
    TEST_ASSERT_EQUAL(24, rig->dev->settings().timeoutHours);
    rig->console_(std::string("ADD ") + kUserPhone + " ADMIN");
    TEST_ASSERT_FALSE(rig->dev->settings().contacts[1].admin);
    rig->console_(std::string("DEL ") + kUserPhone);
    TEST_ASSERT_EQUAL(2, rig->dev->settings().contacts.size());
    rig->storage.failWrites = false;
    rig->runFor(6 * kHour, kMinute);
    TEST_ASSERT_TRUE(rig->dev->state() == DeviceState::Monitoring);
    rig->reboot(0);
    TEST_ASSERT_EQUAL(24, rig->dev->settings().timeoutHours);
    TEST_ASSERT_EQUAL(2, rig->dev->settings().contacts.size());
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_failed_first_admin_does_not_enable_monitoring);
    RUN_TEST(test_failed_changes_preserve_limits_contacts_and_access);
    RUN_TEST(test_new_device_shows_unconfigured_and_waits_for_console);
    RUN_TEST(test_first_admin_via_console_enables_sms_commands);
    RUN_TEST(test_settings_survive_power_loss);
    RUN_TEST(test_unknown_sender_gets_no_reply);
    RUN_TEST(test_reply_goes_to_sender_in_its_format);
    RUN_TEST(test_test_command_reaches_all_contacts);
    return UNITY_END();
}
