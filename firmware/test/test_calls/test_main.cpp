// Calls during alerts (task 4.4, call requirement in the alert-delivery specification).

#include <unity.h>

#include "alarm/calls.h"
#include "rig.h"

using namespace fakes;
using namespace alarmcore;

static Rig* rig = nullptr;
static const Millis kRaise = 24 * kHour + 15 * kMinute;

void setUp() {
    rig = new Rig();
    rig->clock.setUtc(kSomeUtc);
    rig->start();
    rig->configure();
}

void tearDown() { delete rig; }

namespace {

void runUntil(Millis t) {
    if (t > rig->clock.monoMs()) rig->runFor(t - rig->clock.monoMs());
}

}  // namespace

// --- Calling order (unit tests) ---

void test_sequencer_moves_on_after_timeout_and_stops_on_answer() {
    FakeGateway gw;
    gw.answerOn["+2"] = true;
    CallSequencer seq;
    seq.start({"+1", "+2", "+3"});
    Millis now = 0;
    while (seq.active() && now < 5 * kMinute) {
        seq.tick(now, gw);
        now += 100;
    }
    TEST_ASSERT_EQUAL(2, (int)gw.dialed.size());
    TEST_ASSERT_EQUAL_STRING("+1", gw.dialed[0].c_str());
    TEST_ASSERT_EQUAL_STRING("+2", gw.dialed[1].c_str());
    TEST_ASSERT_TRUE(now >= CallSequencer::kRingTimeout);  // the first contact had 30 s
    TEST_ASSERT_TRUE(now < CallSequencer::kRingTimeout + 2 * kSecond);
    TEST_ASSERT_TRUE(gw.status == CallStatus::Idle);  // hung up
}

void test_sequencer_skips_failed_dial_and_ends_after_last() {
    FakeGateway gw;
    gw.network = true;
    CallSequencer seq;
    seq.start({"+1", "+2"});
    Millis now = 0;
    while (seq.active() && now < 5 * kMinute) {
        seq.tick(now, gw);
        if (now == 10 * kSecond) gw.status = CallStatus::Ended;  // the first contact declined
        now += 100;
    }
    TEST_ASSERT_EQUAL(2, (int)gw.dialed.size());
    TEST_ASSERT_FALSE(seq.active());
}

// --- Device tests ---

// The first contact does not answer.
void test_first_contact_silent_second_answers() {
    rig->sms(kAdminPhone, "CALL ON");
    rig->gw.answerOn[kUserPhone] = true;
    runUntil(kRaise + 55 * kSecond);  // before the second broadcast
    TEST_ASSERT_EQUAL(2, (int)rig->gw.dialed.size());
    TEST_ASSERT_EQUAL_STRING(kAdminPhone, rig->gw.dialed[0].c_str());
    TEST_ASSERT_EQUAL_STRING(kUserPhone, rig->gw.dialed[1].c_str());
}

// Calls are disabled.
void test_no_calls_when_disabled() {
    runUntil(kRaise + 2 * kHour);
    TEST_ASSERT_TRUE(rig->gw.dialed.empty());
    TEST_ASSERT_TRUE(rig->countTo(kAdminPhone, "ALERT!") > 1);
}

void test_calls_follow_every_round() {
    rig->sms(kAdminPhone, "CALL ON");  // nobody answers
    runUntil(kRaise + 12 * kMinute);
    // Call both contacts after each of three broadcasts (immediate, +1 min, +11 min).
    TEST_ASSERT_EQUAL(3, (int)rig->countTo(kAdminPhone, "ALERT!"));
    TEST_ASSERT_EQUAL(6, (int)rig->gw.dialed.size());
}

void test_sms_sent_before_calls() {
    rig->sms(kAdminPhone, "CALL ON");
    runUntil(kRaise + 5 * kSecond);
    TEST_ASSERT_EQUAL(1, (int)rig->countTo(kUserPhone, "ALERT!"));
    TEST_ASSERT_EQUAL(1, (int)rig->gw.dialed.size());  // call started after SMS
}

void test_ack_stops_calls() {
    rig->sms(kAdminPhone, "CALL ON");
    runUntil(kRaise + 10 * kSecond);  // calling the first contact
    TEST_ASSERT_TRUE(rig->gw.status == CallStatus::Ringing);
    rig->sms(kUserPhone, "OK");
    TEST_ASSERT_TRUE(rig->gw.status == CallStatus::Idle);
    rig->runFor(2 * kHour);
    TEST_ASSERT_EQUAL(1, (int)rig->gw.dialed.size());
}

void test_test_command_does_not_call() {
    rig->sms(kAdminPhone, "CALL ON");
    rig->sms(kAdminPhone, "TEST");
    rig->runFor(kMinute);
    TEST_ASSERT_TRUE(rig->gw.dialed.empty());
}

void test_pending_gateway_does_not_block_sos_or_ack() {
    rig->console_("CALL ON");
    rig->gw.holdSend = true;
    rig->console_("TEST");
    rig->tick();
    rig->holdSos(2200);
    TEST_ASSERT_TRUE(rig->dev->state() == DeviceState::AlertSos);
    TEST_ASSERT_TRUE(loadState(rig->storage).alertActive);
    TEST_ASSERT_EQUAL(1, rig->gw.sendAttempts);
    TEST_ASSERT_TRUE(rig->gw.dialed.empty());
    rig->gw.holdSend = false;
    rig->tick();
    rig->gw.holdSend = true;
    rig->tick();
    TEST_ASSERT_TRUE(rig->gw.pending && contains(rig->gw.pending->text, "SOS!"));
    rig->sms(kAdminPhone, "OK");
    TEST_ASSERT_TRUE(rig->dev->state() == DeviceState::Monitoring);
    TEST_ASSERT_EQUAL(1, rig->gw.cancellations);
    rig->gw.holdSend = false;
    rig->flush();
    TEST_ASSERT_TRUE(rig->gw.dialed.empty());
    TEST_ASSERT_EQUAL(0, rig->countTo(kUserPhone, "SOS!"));
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_pending_gateway_does_not_block_sos_or_ack);
    RUN_TEST(test_sequencer_moves_on_after_timeout_and_stops_on_answer);
    RUN_TEST(test_sequencer_skips_failed_dial_and_ends_after_last);
    RUN_TEST(test_first_contact_silent_second_answers);
    RUN_TEST(test_no_calls_when_disabled);
    RUN_TEST(test_calls_follow_every_round);
    RUN_TEST(test_sms_sent_before_calls);
    RUN_TEST(test_ack_stops_calls);
    RUN_TEST(test_test_command_does_not_call);
    return UNITY_END();
}
