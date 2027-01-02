#include <unity.h>
#include "bench.h"
#include "fakes.h"

using namespace alarmcore;
using alarmbench::Bench;

static fakes::FakeStorage store;
static fakes::FakeConsole output;
static Bench* bench;
void setUp() { store = {}; output = {}; bench = new Bench(store, output); bench->begin(); }
void tearDown() { delete bench; }
static void advance(Millis ms) {
    for (Millis i = 0; i < ms; i += 10) bench->tick(10);
}
static void configure() { bench->command("con ADD +70000000001 ADMIN Test"); }
static void feed(const std::string& s) { for (char c : s) bench->accept(c); }
static void warp(const std::string& duration) {
    bench->command("wait " + duration);
    int iterations = 0;
    while (bench->busy() && iterations++ < 7000) bench->pump();
    TEST_ASSERT_FALSE(bench->busy());
}

void test_sos_and_sms_ack_use_real_core() {
    configure();
    bench->command("sos");
    advance(3600);
    TEST_ASSERT_TRUE(bench->device().state() == DeviceState::AlertSos);
    TEST_ASSERT_TRUE(output.contains("[SIMULATED SMS -> +70000000001]"));
    bench->command("sms +70000000002 OK");
    TEST_ASSERT_TRUE(bench->device().state() == DeviceState::AlertSos);
    bench->command("sms +70000000001 OK");
    TEST_ASSERT_TRUE(bench->device().state() == DeviceState::Monitoring);
}
void test_inactivity_prealert_cancel_and_alarm() {
    configure();
    warp("24h");
    TEST_ASSERT_TRUE(bench->device().state() == DeviceState::PreAlert);
    bench->command("ok");
    advance(200);
    TEST_ASSERT_TRUE(bench->device().state() == DeviceState::Monitoring);
    warp("24h");
    warp("15m");
    TEST_ASSERT_TRUE(bench->device().state() == DeviceState::AlertInactivity);
    TEST_ASSERT_TRUE(output.contains("[SIMULATED SMS ->"));
}
void test_offline_holds_messages_until_reconnect() {
    configure();
    bench->command("net off");
    bench->command("con TEST");
    advance(5000);
    TEST_ASSERT_FALSE(output.contains("[SIMULATED SMS ->"));
    bench->command("net on");
    advance(200);
    TEST_ASSERT_TRUE(output.contains("[SIMULATED SMS ->"));
}
void test_line_overflow_rejects_whole_command_and_recovers() {
    feed(std::string(513, ' ') + "con ADD +70000000001 ADMIN\r\n");
    TEST_ASSERT_FALSE(bench->device().settings().configured());
    feed("con ADD +70000000001 ADMIN Test\r\n");
    TEST_ASSERT_EQUAL(1, bench->device().settings().contacts.size());
    TEST_ASSERT_TRUE(output.contains("entire command was discarded"));
}
void test_settings_and_active_sos_survive_restart_without_wall_time() {
    configure();
    bench->command("sos");
    advance(3600);
    delete bench;
    bench = new Bench(store, output);
    bench->begin();
    TEST_ASSERT_TRUE(bench->device().state() == DeviceState::AlertSos);
    TEST_ASSERT_EQUAL(1, bench->device().settings().contacts.size());
}
void test_duration_validation_and_stop_keep_console_responsive() {
    configure();
    for (const auto& value : {"-1s", "0s", "8d", "999999d", "1h garbage", "s", "1"}) {
        bench->command(std::string("wait ") + value);
        TEST_ASSERT_FALSE(bench->busy());
    }
    bench->command("wait 7d");
    bench->pump();
    TEST_ASSERT_TRUE(bench->busy());
    bench->command("stop");
    TEST_ASSERT_FALSE(bench->busy());
    TEST_ASSERT_EQUAL_INT64(100 * kSecond, bench->now());
}
void test_inbox_is_bounded_and_call_answer_is_explicit() {
    alarmbench::UsbGateway gateway(output);
    gateway.setOnline(false);
    for (int i = 0; i < 8; ++i) TEST_ASSERT_TRUE(gateway.inject("+70000000001", "STATUS"));
    TEST_ASSERT_FALSE(gateway.inject("+70000000001", "STATUS"));
    IncomingSms sms;
    TEST_ASSERT_FALSE(gateway.receiveSms(sms));
    TEST_ASSERT_FALSE(gateway.answer());
    gateway.setOnline(true);
    TEST_ASSERT_TRUE(gateway.receiveSms(sms));
    TEST_ASSERT_TRUE(gateway.dial("+70000000001"));
    TEST_ASSERT_TRUE(gateway.answer());
    TEST_ASSERT_TRUE(gateway.callStatus() == CallStatus::Answered);
    gateway.hangup();
    TEST_ASSERT_TRUE(gateway.callStatus() == CallStatus::Idle);
}
void test_gui_snapshot_and_sms_preserve_json_text() {
    configure();
    bench->command("gui on");
    TEST_ASSERT_TRUE(output.contains("\"mode\":\"usb-bench\""));
    TEST_ASSERT_TRUE(output.contains("\"contacts\":[{\"phone\":\"+70000000001\""));
    bench->command("con TEST");
    TEST_ASSERT_TRUE(output.contains("@ALARM {\"event\":\"sms\""));
    TEST_ASSERT_EQUAL_STRING("\"a\\u000a\\\"\\\\\"", alarmbench::jsonQuote("a\n\"\\").c_str());
}
void test_gui_short_sos_is_ignored_and_hold_triggers() {
    configure();
    bench->command("button sos down");
    advance(500);
    bench->command("button sos up");
    advance(2000);
    TEST_ASSERT_TRUE(bench->device().state() == DeviceState::Monitoring);
    bench->command("button sos down");
    advance(2100);
    TEST_ASSERT_TRUE(bench->device().state() == DeviceState::AlertSos);
    bench->command("button sos up");
}
void test_presence_creates_separate_confirmed_motion_and_stops() {
    configure();
    bench->command("con MOTION ON");
    bench->command("presence on");
    advance(8000);
    TEST_ASSERT_LESS_THAN(2500, bench->device().snapshot().sinceActivity);
    bench->command("presence off");
    warp("24h");
    TEST_ASSERT_TRUE(bench->device().state() == DeviceState::PreAlert);
    TEST_ASSERT_GREATER_THAN(14 * kMinute, bench->device().preAlertRemaining());
}
void test_snapshot_reports_state_write_error_and_recovery() {
    configure();
    store.failWrites = true;
    bench->command("sos");
    advance(2200);
    bench->snapshot();
    TEST_ASSERT_TRUE(output.contains("\"state_write_failed\":true"));
    store.failWrites = false;
    advance(1000);
    bench->snapshot();
    TEST_ASSERT_TRUE(output.contains("\"state_write_failed\":false"));
}

static void restart() {
    delete bench;
    bench = new Bench(store, output);
    bench->begin();
    bench->tick(0);
}

void test_clockless_checkpoint_warp_and_real_downtime() {
    configure();
    bench->command("clock 1800000000000");
    warp("10h");
    restart();
    TEST_ASSERT_EQUAL_INT64(14 * kHour, *bench->device().snapshot().untilPreAlert);
    bench->tick(5000);
    bench->command("clock 1800003600000");
    TEST_ASSERT_EQUAL_INT64(13 * kHour, *bench->device().snapshot().untilPreAlert);
    bench->command("clock 1800007200000");
    TEST_ASSERT_EQUAL_INT64(13 * kHour, *bench->device().snapshot().untilPreAlert);
    bench->command("ok");
    advance(300);
    restart();
    bench->command("clock 1800007200000");
    TEST_ASSERT_TRUE(*bench->device().snapshot().untilPreAlert >= 23 * kHour);
}

void test_no_host_periodic_checkpoint_and_fresh_checkin() {
    configure();
    bench->command("clock 1800000000000");
    bench->tick(10 * kMinute);
    restart();
    TEST_ASSERT_EQUAL_INT64(10 * kMinute, bench->device().snapshot().sinceActivity);
    bench->command("ok");
    advance(250);
    bench->command("clock 1800090000000");
    TEST_ASSERT_TRUE(bench->device().snapshot().sinceActivity < 300);
}

void test_pause_and_prealert_survive_reboot() {
    configure();
    bench->command("clock 1800000000000");
    bench->command("con PAUSE 2h");
    warp("1h");
    restart();
    TEST_ASSERT_EQUAL_INT64(kHour, bench->device().snapshot().pauseRemaining);
    bench->command("clock 1800007200000");
    TEST_ASSERT_EQUAL_INT64(23 * kHour, *bench->device().snapshot().untilPreAlert);
    warp("23h");
    warp("10m");
    restart();
    TEST_ASSERT_TRUE(bench->device().state() == DeviceState::PreAlert);
    TEST_ASSERT_EQUAL_INT64(5 * kMinute, bench->device().preAlertRemaining());
    bench->command("clock 1800007500000");
    TEST_ASSERT_TRUE(bench->device().state() == DeviceState::AlertInactivity);
}

void test_deferred_warp_sms_cannot_cross_forwarding_sessions() {
    configure();
    bench->command("gui on");
    bench->command("forward 112");
    bench->command("con TEST");
    TEST_ASSERT_TRUE(output.contains("\"accelerated\":false,\"forward_id\":\"112\""));
    bench->command("net off");
    warp("24h");
    warp("15m");
    output.lines.clear();
    bench->command("forward 113");
    bench->command("net on");
    TEST_ASSERT_TRUE(output.contains("\"accelerated\":true,\"forward_id\":\"\""));
    TEST_ASSERT_FALSE(output.contains("\"forward_id\":\"113\""));
    restart();
    bench->command("gui on");
    bench->command("forward 114");
    TEST_ASSERT_FALSE(output.contains("\"forward_id\":\"114\""));
    bench->command("ok");
    advance(250);
    bench->command("forward 115");
    bench->command("con TEST");
    TEST_ASSERT_TRUE(output.contains("\"accelerated\":false,\"forward_id\":\"115\""));
}

void test_delayed_inbox_and_outbox_do_not_get_new_forward_id() {
    configure();
    bench->command("gui on");
    bench->command("forward 10");
    bench->command("net off");
    bench->command("sms +70000000001 TEST");
    bench->command("con TEST");
    bench->command("net on");
    bench->command("forward 11");
    advance(30);
    TEST_ASSERT_FALSE(output.contains("\"forward_id\":\"11\""));
    TEST_ASSERT_TRUE(output.contains("\"accelerated\":false,\"forward_id\":\"\""));
    bench->command("forward 12");
    TEST_ASSERT_TRUE(output.contains("\"forward_id\":\"12\""));
}

void test_old_saved_alert_loads_and_truncated_timer_is_rejected() {
    PersistedState s, restored;
    s.alertActive = true;
    s.alertType = AlertType::Sos;
    auto old = serializeState(s);
    old[0] = 1;
    old.pop_back(); // v1 has no timer presence flag
    TEST_ASSERT_TRUE(deserializeState(old, restored));
    TEST_ASSERT_TRUE(restored.alertActive && restored.alertType == AlertType::Sos && !restored.timer);
    s.timer = TimerCheckpoint{};
    auto truncated = serializeState(s);
    truncated.pop_back();
    TEST_ASSERT_FALSE(deserializeState(truncated, restored));
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_clockless_checkpoint_warp_and_real_downtime);
    RUN_TEST(test_no_host_periodic_checkpoint_and_fresh_checkin);
    RUN_TEST(test_pause_and_prealert_survive_reboot);
    RUN_TEST(test_deferred_warp_sms_cannot_cross_forwarding_sessions);
    RUN_TEST(test_delayed_inbox_and_outbox_do_not_get_new_forward_id);
    RUN_TEST(test_old_saved_alert_loads_and_truncated_timer_is_rejected);
    RUN_TEST(test_snapshot_reports_state_write_error_and_recovery);
    RUN_TEST(test_sos_and_sms_ack_use_real_core);
    RUN_TEST(test_inactivity_prealert_cancel_and_alarm);
    RUN_TEST(test_offline_holds_messages_until_reconnect);
    RUN_TEST(test_line_overflow_rejects_whole_command_and_recovers);
    RUN_TEST(test_settings_and_active_sos_survive_restart_without_wall_time);
    RUN_TEST(test_duration_validation_and_stop_keep_console_responsive);
    RUN_TEST(test_inbox_is_bounded_and_call_answer_is_explicit);
    RUN_TEST(test_gui_snapshot_and_sms_preserve_json_text);
    RUN_TEST(test_gui_short_sos_is_ignored_and_hold_triggers);
    RUN_TEST(test_presence_creates_separate_confirmed_motion_and_stops);
    return UNITY_END();
}
