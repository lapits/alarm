// Кнопки и датчик движения: дребезг, удержание SOS, подтверждение движения (задачи 3.1, 3.2).

#include <unity.h>

#include "alarm/inputs.h"

using namespace alarmcore;

void setUp() {}
void tearDown() {}

namespace {

// Подать уровень на вход на время duration с шагом 10 мс; вернуть число событий.
template <typename T>
int feed(T& input, bool level, Millis& now, Millis duration) {
    int events = 0;
    Millis end = now + duration;
    while (now < end) {
        if (input.update(level, now)) ++events;
        now += 10;
    }
    return events;
}

}  // namespace

void test_ok_short_press_gives_one_event() {
    OkButton b;
    Millis now = 0;
    TEST_ASSERT_EQUAL(1, feed(b, true, now, 100));
    TEST_ASSERT_EQUAL(0, feed(b, false, now, 100));
    TEST_ASSERT_EQUAL(1, feed(b, true, now, 100));  // второе нажатие — второе событие
}

void test_ok_bounce_is_ignored() {
    OkButton b;
    Millis now = 0;
    int events = 0;
    for (int i = 0; i < 10; ++i) {  // дребезг: уровень меняется каждые 10 мс
        events += feed(b, true, now, 10);
        events += feed(b, false, now, 10);
    }
    TEST_ASSERT_EQUAL(0, events);
}

void test_sos_requires_two_second_hold() {
    SosButton b;
    Millis now = 0;
    TEST_ASSERT_EQUAL(0, feed(b, true, now, 1900));  // меньше 2 с
    TEST_ASSERT_EQUAL(0, feed(b, false, now, 200));
    TEST_ASSERT_EQUAL(1, feed(b, true, now, 2050));  // 2 с и чуть больше
    TEST_ASSERT_EQUAL(0, feed(b, true, now, 5000));  // дальнейшее удержание — без повторов
    TEST_ASSERT_EQUAL(0, feed(b, false, now, 200));
    TEST_ASSERT_EQUAL(1, feed(b, true, now, 2050));  // новое удержание — новое событие
}

// Сценарии «Единичное срабатывание» и «Подтверждённое движение».
void test_motion_needs_two_triggers_within_window() {
    MotionDetector m;
    Millis now = 0;
    TEST_ASSERT_EQUAL(0, feed(m, true, now, 2000));  // первое срабатывание
    TEST_ASSERT_EQUAL(0, feed(m, false, now, 60 * kSecond));
    TEST_ASSERT_EQUAL(1, feed(m, true, now, 2000));  // второе через ~1 мин — подтверждено
    TEST_ASSERT_EQUAL(0, feed(m, false, now, 1000));
}

void test_single_trigger_is_not_activity() {
    MotionDetector m;
    Millis now = 0;
    TEST_ASSERT_EQUAL(0, feed(m, true, now, 2000));
    TEST_ASSERT_EQUAL(0, feed(m, false, now, 2 * kMinute + kSecond));
    // Второе срабатывание вне окна — снова только «первое».
    TEST_ASSERT_EQUAL(0, feed(m, true, now, 2000));
    TEST_ASSERT_EQUAL(0, feed(m, false, now, 30 * kSecond));
    TEST_ASSERT_EQUAL(1, feed(m, true, now, 2000));  // а третье в окне — подтверждено
}

void test_motion_glitch_is_ignored() {
    MotionDetector m;
    Millis now = 0;
    for (int i = 0; i < 5; ++i) {  // импульсы по 20 мс короче подавления дребезга
        TEST_ASSERT_EQUAL(0, feed(m, true, now, 20));
        TEST_ASSERT_EQUAL(0, feed(m, false, now, 1000));
    }
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_ok_short_press_gives_one_event);
    RUN_TEST(test_ok_bounce_is_ignored);
    RUN_TEST(test_sos_requires_two_second_hold);
    RUN_TEST(test_motion_needs_two_triggers_within_window);
    RUN_TEST(test_single_trigger_is_not_activity);
    RUN_TEST(test_motion_glitch_is_ignored);
    return UNITY_END();
}
