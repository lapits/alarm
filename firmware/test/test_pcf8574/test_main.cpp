#include <unity.h>
#include "bench.h"
#include "fakes.h"

using namespace alarmcore;
using alarmbench::Pcf8574;

namespace {
// Пины с нулём в защёлке остаются низкими независимо от внешнего сигнала.
struct Bus final : alarmbench::ByteBus {
    uint8_t pins = 0xfb; // обе кнопки отпущены, PIR в покое
    uint8_t latch = 0;
    bool nack = false, shortRead = false, badWrite = false;
    int reads = 0, writes = 0;
    bool writeByte(uint8_t addr, uint8_t data) override {
        ++writes;
        if (addr != 0x20 || (data & 0xc7) != 0xc7) badWrite = true;
        if (nack) return false;
        latch = data;
        return true;
    }
    bool readByte(uint8_t addr, uint8_t& data) override {
        ++reads;
        if (shortRead || addr != 0x20) return false;
        data = pins & latch;
        return true;
    }
};

struct Rig {
    Bus bus;
    fakes::FakeStorage store;
    fakes::FakeConsole out;
    Pcf8574 panel{bus, 0x20, out};
    alarmbench::Bench bench{store, out, &panel};

    void start() {
        bench.begin();
        bench.command("con ADD +70000000001 ADMIN Тест");
        run(100);
    }
    void run(Millis duration) {
        for (Millis t = 0; t < duration; t += 10) bench.tick(10);
    }
    void pulse() {
        bus.pins |= 4;
        run(200);
        bus.pins &= ~4;
        run(200);
    }
    bool monitoring() { return bench.device().state() == DeviceState::Monitoring; }
    Millis idle() { return bench.device().snapshot().sinceActivity; }
};
Rig* r;
}

void setUp() { r = new Rig; }
void tearDown() {
    const bool bad = r->bus.badWrite;
    delete r;
    TEST_ASSERT_FALSE(bad);
}

void test_latch_is_independent_of_inputs_and_unchanged_outputs_are_cached() {
    r->bench.begin();
    TEST_ASSERT_EQUAL_HEX8(0xff, r->bus.latch);
    r->bench.tick(1);
    TEST_ASSERT_EQUAL_HEX8(0xe7, r->bus.latch); // обе лампы, нет администратора
    TEST_ASSERT_EQUAL_INT(1, r->bus.reads);
    r->bench.command("con ADD +70000000001 ADMIN Тест");
    r->run(100);
    TEST_ASSERT_EQUAL_HEX8(0xf7, r->bus.latch);
    TEST_ASSERT_EQUAL_INT(3, r->bus.writes);
    TEST_ASSERT_EQUAL_INT(11, r->bus.reads);
    r->bus.pins &= ~2;
    r->bench.command("net off");
    r->run(100);
    TEST_ASSERT_EQUAL_HEX8(0xef, r->bus.latch);
    r->run(1000);
    TEST_ASSERT_EQUAL_HEX8(0xf7, r->bus.latch);
}

void test_physical_ok_bounce_click_and_repeat_only_on_new_press() {
    r->start();
    r->bus.pins &= ~1;
    r->run(20);
    r->bus.pins |= 1;
    r->run(60);
    TEST_ASSERT_FALSE(r->out.contains("OK засчитано"));
    r->bus.pins &= ~1;
    r->run(40);
    TEST_ASSERT_EQUAL_INT64(0, r->idle());
    TEST_ASSERT_EQUAL_HEX8(0xdf, r->bus.latch);
    r->run(110);
    TEST_ASSERT_EQUAL_HEX8(0xf7, r->bus.latch);
    r->run(110);
    TEST_ASSERT_EQUAL_HEX8(0xff, r->bus.latch);
    r->run(1000);
    TEST_ASSERT_EQUAL_INT64(1220, r->idle());
    TEST_ASSERT_EQUAL_UINT32(1, r->panel.okCount());
    r->bus.pins |= 1;
    r->run(60);
    r->bus.pins &= ~1;
    r->run(40);
    TEST_ASSERT_EQUAL_INT64(0, r->idle());
}

void test_sos_boundary_and_acknowledgement() {
    r->start();
    r->bus.pins &= ~2;
    r->run(1990);
    r->bus.pins |= 2;
    r->run(80);
    TEST_ASSERT_TRUE(r->monitoring());
    r->bus.pins &= ~2;
    r->run(2000);
    TEST_ASSERT_TRUE(r->monitoring());
    r->run(10);
    TEST_ASSERT_TRUE(r->bench.device().state() == DeviceState::AlertSos);
    TEST_ASSERT_EQUAL_HEX8(0xcf, r->bus.latch);
    r->run(200);
    TEST_ASSERT_EQUAL_HEX8(0xff, r->bus.latch);
    r->run(80);
    TEST_ASSERT_EQUAL_HEX8(0xcf, r->bus.latch);
    r->bus.pins &= ~1;
    r->run(500);
    TEST_ASSERT_TRUE(r->bench.device().state() == DeviceState::AlertSos);
    r->bench.command("sms +70000000001 OK");
    r->run(2500);
    TEST_ASSERT_TRUE(r->monitoring()); // SOS всё ещё удерживается
    TEST_ASSERT_EQUAL_UINT32(1, r->panel.sosCount());
}

void test_hold_requires_fresh_read_and_fails_closed_after_poll_gap() {
    r->start();
    r->bus.pins &= ~2;
    r->run(2000);
    r->bench.tick(9);
    r->bench.tick(1); // ровно две секунды с первого чтения
    TEST_ASSERT_EQUAL_UINT32(1, r->panel.sosCount());
    r->bus.pins |= 2;
    r->run(100);
    r->bench.command("sms +70000000001 OK");
    r->bus.pins &= ~2;
    r->run(1960);
    r->bench.tick(200);
    TEST_ASSERT_FALSE(r->panel.valid());
    r->run(3500);
    TEST_ASSERT_TRUE(r->monitoring());
    TEST_ASSERT_EQUAL_UINT32(1, r->panel.sosCount());
}

void test_stale_sample_cannot_finish_hold_between_polls() {
    r->start();
    r->bus.pins &= ~2;
    r->run(1990);
    r->bench.tick(16);
    r->bus.pins |= 2;
    r->bench.tick(4); // две секунды с начала, но нового чтения ещё нет
    r->run(50);
    TEST_ASSERT_TRUE(r->monitoring());
    TEST_ASSERT_EQUAL_UINT32(0, r->panel.sosCount());
}

void test_pir_needs_quiet_after_warmup_and_two_new_rising_edges() {
    r->bus.pins |= 4;
    r->start();
    r->bench.command("con MOTION ON");
    r->run(31000);
    TEST_ASSERT_FALSE(r->panel.pirReady());
    r->bus.pins &= ~4;
    r->run(100);
    TEST_ASSERT_TRUE(r->panel.pirReady());
    r->pulse();
    TEST_ASSERT_TRUE(r->idle() > 30000);
    r->bus.pins |= 4;
    r->run(300);
    TEST_ASSERT_TRUE(r->idle() < 300);
    r->run(3000);
    TEST_ASSERT_TRUE(r->idle() > 3000);
}

void test_disabled_pir_does_not_prime_motion_window() {
    r->start();
    r->run(31000);
    r->bus.pins |= 4;
    r->run(300);
    r->bench.command("con MOTION ON");
    r->run(300);
    r->bus.pins &= ~4;
    r->run(100);
    r->pulse();
    TEST_ASSERT_TRUE(r->idle() > 30000);
    r->bench.command("con MOTION OFF");
    r->bench.command("con MOTION ON");
    r->pulse();
    TEST_ASSERT_TRUE(r->idle() > 30000);
    r->pulse();
    TEST_ASSERT_TRUE(r->idle() < 400);
    TEST_ASSERT_EQUAL_UINT32(4, r->panel.pirCount());
}

void test_offline_start_retries_and_ignores_held_keys_until_release() {
    r->bus.nack = true;
    r->start();
    r->bench.command("gui on");
    TEST_ASSERT_TRUE(r->out.contains("\"online\":false"));
    TEST_ASSERT_TRUE(r->out.contains("\"port\":null"));
    r->run(800);
    TEST_ASSERT_EQUAL_INT(1, r->bus.writes);
    r->bus.nack = false;
    r->bus.pins &= ~3;
    r->run(3000);
    TEST_ASSERT_TRUE(r->panel.valid());
    TEST_ASSERT_TRUE(r->monitoring());
    TEST_ASSERT_FALSE(r->out.contains("OK засчитано"));
    r->bus.pins |= 3;
    r->run(50);
    r->bus.pins &= ~2;
    r->run(2100);
    TEST_ASSERT_TRUE(r->bench.device().state() == DeviceState::AlertSos);
}

void test_read_failure_cancels_hold_and_motion_window() {
    r->start();
    r->bench.command("con MOTION ON");
    r->run(31000);
    r->pulse();
    r->bus.pins &= ~2;
    r->run(1990);
    r->bus.shortRead = true;
    r->run(40);
    TEST_ASSERT_FALSE(r->panel.valid());
    TEST_ASSERT_TRUE(r->monitoring());
    r->bus.shortRead = false;
    r->run(32000);
    r->pulse();
    TEST_ASSERT_TRUE(r->idle() > 60000);
    TEST_ASSERT_TRUE(r->monitoring());
}

void test_unexpected_port_or_write_error_marks_panel_offline() {
    r->start();
    r->bus.pins = 0;
    r->run(40);
    TEST_ASSERT_FALSE(r->panel.valid());
    r->bus.pins = 0xfb;
    r->run(1100);
    TEST_ASSERT_TRUE(r->panel.valid());
    r->bus.nack = true;
    r->bench.command("net off");
    r->run(10);
    TEST_ASSERT_FALSE(r->panel.valid());
    r->bus.nack = false;
    r->run(1100);
    TEST_ASSERT_TRUE(r->panel.valid());
    TEST_ASSERT_TRUE(r->monitoring());
}

void test_physical_bench_stays_local_and_cannot_warp_or_simulate_inputs() {
    r->start();
    r->bench.command("gui on");
    r->bench.command("forward 42");
    for (auto cmd : {"ok", "button sos down", "sos", "motion", "presence on", "wait 24h"})
        r->bench.command(cmd);
    r->bench.pump();
    r->run(3000);
    r->bench.snapshot();
    TEST_ASSERT_TRUE(r->monitoring());
    TEST_ASSERT_TRUE(r->idle() >= 3000);
    TEST_ASSERT_FALSE(r->bench.busy());
    TEST_ASSERT_TRUE(r->out.contains("\"can_arm\":false"));
    TEST_ASSERT_FALSE(r->out.contains("\"forward_id\":\"42\""));
    TEST_ASSERT_TRUE(r->out.contains("\"pcf8574\":{\"address\":32,\"online\":true"));
    TEST_ASSERT_TRUE(r->out.contains("\"port\":243"));
}

void test_real_time_prealert_and_alert_outputs() {
    r->start();
    r->bench.command("con TIMEOUT 1");
    r->bench.command("con GRACE 1");
    r->bench.command("con SOUND ON");
    r->run(kHour - 100);
    TEST_ASSERT_TRUE(r->bench.device().state() == DeviceState::PreAlert);
    TEST_ASSERT_EQUAL_HEX8(0xcf, r->bus.latch);
    r->run(250);
    TEST_ASSERT_EQUAL_HEX8(0xef, r->bus.latch);
    r->run(100);
    TEST_ASSERT_EQUAL_HEX8(0xff, r->bus.latch);
    r->run(kMinute - 350);
    TEST_ASSERT_TRUE(r->bench.device().state() == DeviceState::AlertInactivity);
    TEST_ASSERT_EQUAL_HEX8(0xef, r->bus.latch);
    r->run(kMinute);
    TEST_ASSERT_EQUAL_HEX8(0xcf, r->bus.latch);
    r->bench.command("sms +70000000001 OK");
    r->run(10);
    TEST_ASSERT_EQUAL_HEX8(0xef, r->bus.latch);
    r->bus.pins &= ~1;
    r->run(600);
    TEST_ASSERT_TRUE(r->monitoring());
    TEST_ASSERT_EQUAL_HEX8(0xf7, r->bus.latch);
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_latch_is_independent_of_inputs_and_unchanged_outputs_are_cached);
    RUN_TEST(test_physical_ok_bounce_click_and_repeat_only_on_new_press);
    RUN_TEST(test_sos_boundary_and_acknowledgement);
    RUN_TEST(test_hold_requires_fresh_read_and_fails_closed_after_poll_gap);
    RUN_TEST(test_stale_sample_cannot_finish_hold_between_polls);
    RUN_TEST(test_pir_needs_quiet_after_warmup_and_two_new_rising_edges);
    RUN_TEST(test_disabled_pir_does_not_prime_motion_window);
    RUN_TEST(test_offline_start_retries_and_ignores_held_keys_until_release);
    RUN_TEST(test_read_failure_cancels_hold_and_motion_window);
    RUN_TEST(test_unexpected_port_or_write_error_marks_panel_offline);
    RUN_TEST(test_physical_bench_stays_local_and_cannot_warp_or_simulate_inputs);
    RUN_TEST(test_real_time_prealert_and_alert_outputs);
    return UNITY_END();
}
