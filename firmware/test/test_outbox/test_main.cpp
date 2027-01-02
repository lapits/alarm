// Outgoing SMS queue priorities, retries and offline behavior (task 4.1,
// retry requirement from the alert-delivery specification).

#include <unity.h>

#include "alarm/outbox.h"
#include "fakes.h"

using namespace alarmcore;
using fakes::FakeGateway;

void setUp() {}
void tearDown() {}

namespace {

// Process the queue once per second for the specified duration.
void run(Outbox& box, FakeGateway& gw, Millis& now, Millis duration) {
    Millis end = now + duration;
    while (now < end) {
        box.process(now, gw);
        now += kSecond;
    }
}

}  // namespace

// Temporary send failure.
void test_temporary_failure_delivers_once() {
    Outbox box;
    FakeGateway gw;
    Millis now = 0;
    gw.sendResults = {false, true};
    box.push("+79001234567", "ALERT", MsgKind::AlertRound);

    box.process(now, gw);
    TEST_ASSERT_EQUAL(0, (int)gw.sent.size());

    // Wait at least a minute before retrying.
    run(box, gw, now, 59 * kSecond);
    TEST_ASSERT_EQUAL(1, gw.sendAttempts);
    run(box, gw, now, 2 * kSecond);
    TEST_ASSERT_EQUAL(2, gw.sendAttempts);
    TEST_ASSERT_EQUAL(1, (int)gw.sent.size());
    TEST_ASSERT_EQUAL(0, (int)box.size());
}

void test_gives_up_after_three_retries() {
    Outbox box;
    FakeGateway gw;
    Millis now = 0;
    gw.sendResults = {false, false, false, false, false};
    box.push("+79001234567", "ALERT", MsgKind::AlertRound);
    run(box, gw, now, 10 * kMinute);
    TEST_ASSERT_EQUAL(4, gw.sendAttempts);  // initial attempt plus three retries
    TEST_ASSERT_EQUAL(0, (int)box.size());
}

// Network unavailable when the alert starts.
void test_no_network_holds_messages_and_sends_alerts_first() {
    Outbox box;
    FakeGateway gw;
    Millis now = 0;
    gw.network = false;
    box.push("+79001234567", "service", MsgKind::Service);
    box.push("+79001234567", "reply", MsgKind::Reply);
    box.push("+79001234567", "ALERT", MsgKind::AlertRound);

    run(box, gw, now, 20 * kMinute);
    TEST_ASSERT_EQUAL(0, gw.sendAttempts);  // offline periods do not consume attempts
    TEST_ASSERT_EQUAL(3, (int)box.size());

    gw.network = true;
    run(box, gw, now, 5 * kSecond);
    TEST_ASSERT_EQUAL(3, (int)gw.sent.size());
    TEST_ASSERT_EQUAL_STRING("ALERT", gw.sent[0].text.c_str());
    TEST_ASSERT_EQUAL_STRING("reply", gw.sent[1].text.c_str());
    TEST_ASSERT_EQUAL_STRING("service", gw.sent[2].text.c_str());
}

void test_same_priority_is_fifo() {
    Outbox box;
    FakeGateway gw;
    Millis now = 0;
    box.push("+1", "a", MsgKind::AlertRound);
    box.push("+2", "b", MsgKind::AlertClear);
    box.push("+3", "c", MsgKind::AlertRound);
    run(box, gw, now, 5 * kSecond);
    TEST_ASSERT_EQUAL_STRING("a", gw.sent[0].text.c_str());
    TEST_ASSERT_EQUAL_STRING("b", gw.sent[1].text.c_str());
    TEST_ASSERT_EQUAL_STRING("c", gw.sent[2].text.c_str());
}

void test_overflow_evicts_service_first() {
    Outbox box;
    for (size_t i = 0; i < Outbox::kCapacity; ++i) box.push("+1", "service", MsgKind::Service);
    box.push("+1", "ALERT", MsgKind::AlertRound);
    TEST_ASSERT_EQUAL((int)Outbox::kCapacity, (int)box.size());
    TEST_ASSERT_TRUE(box.hasPending(MsgKind::AlertRound));

    // A queue full of alerts rejects a service message.
    Outbox full;
    for (size_t i = 0; i < Outbox::kCapacity; ++i) full.push("+1", "ALERT", MsgKind::AlertRound);
    full.push("+1", "service", MsgKind::Service);
    TEST_ASSERT_FALSE(full.hasPending(MsgKind::Service));
}

void test_drop_removes_pending_kind() {
    Outbox box;
    box.push("+1", "round", MsgKind::AlertRound);
    box.push("+1", "reply", MsgKind::Reply);
    box.drop(MsgKind::AlertRound);
    TEST_ASSERT_FALSE(box.hasPending(MsgKind::AlertRound));
    TEST_ASSERT_TRUE(box.hasPending(MsgKind::Reply));
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_temporary_failure_delivers_once);
    RUN_TEST(test_gives_up_after_three_retries);
    RUN_TEST(test_no_network_holds_messages_and_sends_alerts_first);
    RUN_TEST(test_same_priority_is_fifo);
    RUN_TEST(test_overflow_evicts_service_first);
    RUN_TEST(test_drop_removes_pending_kind);
    return UNITY_END();
}
