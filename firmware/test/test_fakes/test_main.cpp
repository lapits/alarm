// Проверка тестовой инфраструктуры: фейки портов ведут себя предсказуемо.

#include <unity.h>

#include "fakes.h"

using namespace fakes;
using alarmcore::kHour;
using alarmcore::kMinute;

void setUp() {}
void tearDown() {}

void test_sanity() { TEST_ASSERT_EQUAL(4, 2 + 2); }

void test_clock_rewinds_mono_and_utc_together() {
    FakeClock clock;
    TEST_ASSERT_FALSE(clock.utcSeconds().has_value());

    clock.advance(5 * kMinute);
    clock.setUtc(1'000'000);
    clock.advance(24 * kHour);

    TEST_ASSERT_EQUAL_INT64(5 * kMinute + 24 * kHour, clock.monoMs());
    TEST_ASSERT_EQUAL_INT64(1'000'000 + 24 * 3600, *clock.utcSeconds());
}

void test_gateway_scripted_failures_and_inbox() {
    FakeGateway gw;
    gw.sendResults = {false, true};

    TEST_ASSERT_TRUE(gw.startSms("+79001234567", "раз") == SmsResult::Failed);
    TEST_ASSERT_TRUE(gw.startSms("+79001234567", "два") == SmsResult::Accepted);
    TEST_ASSERT_EQUAL(1, (int)gw.sent.size());
    TEST_ASSERT_EQUAL_STRING("два", gw.sent[0].text.c_str());

    gw.network = false;
    TEST_ASSERT_TRUE(gw.startSms("+79001234567", "без сети") == SmsResult::Failed);

    gw.receive("+79001234567", "STATUS");
    alarmcore::IncomingSms in;
    TEST_ASSERT_TRUE(gw.receiveSms(in));
    TEST_ASSERT_EQUAL_STRING("STATUS", in.text.c_str());
    TEST_ASSERT_FALSE(gw.receiveSms(in));
}

void test_storage_round_trip() {
    FakeStorage st;
    std::vector<uint8_t> out;
    TEST_ASSERT_FALSE(st.load("cfg", out));
    st.save("cfg", {1, 2, 3});
    TEST_ASSERT_TRUE(st.load("cfg", out));
    TEST_ASSERT_EQUAL(3, (int)out.size());
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_sanity);
    RUN_TEST(test_clock_rewinds_mono_and_utc_together);
    RUN_TEST(test_gateway_scripted_failures_and_inbox);
    RUN_TEST(test_storage_round_trip);
    return UNITY_END();
}
