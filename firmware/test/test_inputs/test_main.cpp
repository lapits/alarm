// Button debounce, SOS hold and motion confirmation (tasks 3.1 and 3.2).

#include <unity.h>

#include "alarm/inputs.h"

using namespace alarmcore;

void setUp() {}
void tearDown() {}

namespace {

// Apply a level for the given duration in 10 ms steps and return the event count.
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
    TEST_ASSERT_EQUAL(1, feed(b, true, now, 100));  // a second press generates a second event
}

void test_ok_bounce_is_ignored() {
    OkButton b;
    Millis now = 0;
    int events = 0;
    for (int i = 0; i < 10; ++i) {  // bounce every 10 ms
        events += feed(b, true, now, 10);
        events += feed(b, false, now, 10);
    }
    TEST_ASSERT_EQUAL(0, events);
}

void test_sos_requires_two_second_hold() {
    SosButton b;
    Millis now = 0;
    TEST_ASSERT_EQUAL(0, feed(b, true, now, 1900));  // under 2 s
    TEST_ASSERT_EQUAL(0, feed(b, false, now, 200));
    TEST_ASSERT_EQUAL(1, feed(b, true, now, 2050));  // 2 s and slightly longer
    TEST_ASSERT_EQUAL(0, feed(b, true, now, 5000));  // holding longer does not repeat the event
    TEST_ASSERT_EQUAL(0, feed(b, false, now, 200));
    TEST_ASSERT_EQUAL(1, feed(b, true, now, 2050));  // a new hold triggers another event
}

// Single and confirmed motion events.
void test_motion_needs_two_triggers_within_window() {
    MotionDetector m;
    Millis now = 0;
    TEST_ASSERT_EQUAL(0, feed(m, true, now, 2000));  // first pulse
    TEST_ASSERT_EQUAL(0, feed(m, false, now, 60 * kSecond));
    TEST_ASSERT_EQUAL(1, feed(m, true, now, 2000));  // a second pulse about a minute later confirms motion
    TEST_ASSERT_EQUAL(0, feed(m, false, now, 1000));
}

void test_single_trigger_is_not_activity() {
    MotionDetector m;
    Millis now = 0;
    TEST_ASSERT_EQUAL(0, feed(m, true, now, 2000));
    TEST_ASSERT_EQUAL(0, feed(m, false, now, 2 * kMinute + kSecond));
    // A second pulse outside the window starts a new pair.
    TEST_ASSERT_EQUAL(0, feed(m, true, now, 2000));
    TEST_ASSERT_EQUAL(0, feed(m, false, now, 30 * kSecond));
    TEST_ASSERT_EQUAL(1, feed(m, true, now, 2000));  // the third pulse within the window confirms motion
}

void test_motion_glitch_is_ignored() {
    MotionDetector m;
    Millis now = 0;
    for (int i = 0; i < 5; ++i) {  // 20 ms pulses are shorter than the debounce period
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
