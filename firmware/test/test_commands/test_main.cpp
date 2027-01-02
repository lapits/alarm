// SMS roles, names, responses and errors (task 2.3, remote-configuration specification).

#include <unity.h>

#include <string>

#include "alarm/commands.h"

using namespace alarmcore;

namespace {

class FakeHost : public CommandHost {
public:
    std::string statusReply() override {
        ++statusCalls;
        return "STATUS-REPLY";
    }
    std::string acknowledge(const CommandSource& src) override {
        lastAckSource = src;
        return "ACK-REPLY";
    }
    std::string sendTest() override {
        ++testCalls;
        return "TEST-REPLY";
    }
    std::string pause(Millis d) override {
        lastPause = d;
        return "PAUSE-REPLY";
    }
    std::string resume() override {
        ++resumeCalls;
        return "RESUME-REPLY";
    }
    explicit FakeHost(Settings& settings) : current(settings) {}
    bool applySettings(const Settings& next) override {
        current = next;
        ++changes;
        return true;
    }

    Settings& current;

    int statusCalls = 0;
    int testCalls = 0;
    int resumeCalls = 0;
    int changes = 0;
    Millis lastPause = 0;
    CommandSource lastAckSource;
};

const char* kAdmin = "+79001234567";
const char* kUser = "+79007654321";

Settings settings;
FakeHost* host = nullptr;
CommandProcessor* proc = nullptr;

bool contains(const std::string& s, const std::string& part) { return s.find(part) != std::string::npos; }

std::string sms(const char* from, const char* text) {
    auto r = proc->handleSms(from, text);
    TEST_ASSERT_TRUE_MESSAGE(r.has_value(), text);
    return *r;
}

}  // namespace

void setUp() {
    settings = Settings();
    settings.contacts.push_back({kAdmin, "Alex", true});
    settings.contacts.push_back({kUser, "", false});
    host = new FakeHost(settings);
    proc = new CommandProcessor(settings, *host);
}

void tearDown() {
    delete proc;
    delete host;
}

// --- Trusted numbers and roles ---

void test_unknown_sender_ignored() {
    auto r = proc->handleSms("+70000000000", "STATUS");
    TEST_ASSERT_FALSE(r.has_value());
    TEST_ASSERT_EQUAL(0, host->statusCalls);
}

void test_regular_contact_cannot_change_timeout() {
    std::string r = sms(kUser, "TIMEOUT 12");
    TEST_ASSERT_TRUE(contains(r, "Only an administrator"));
    TEST_ASSERT_EQUAL(24, settings.timeoutHours);
    TEST_ASSERT_EQUAL(0, host->changes);
}

void test_cannot_delete_last_admin() {
    std::string r = sms(kAdmin, "DEL +79001234567");
    TEST_ASSERT_TRUE(contains(r, "At least one administrator"));
    TEST_ASSERT_EQUAL(2, (int)settings.contacts.size());
}

void test_sms_not_accepted_when_unconfigured() {
    settings.contacts.clear();
    TEST_ASSERT_FALSE(proc->handleSms(kAdmin, "STATUS").has_value());
}

// --- Contact numbers and names ---

void test_add_foreign_number_with_name() {
    std::string r = sms(kAdmin, "ADD +4915112345678 Anna");
    TEST_ASSERT_TRUE(contains(r, "Contact added"));
    TEST_ASSERT_EQUAL(3, (int)settings.contacts.size());
    TEST_ASSERT_EQUAL_STRING("+4915112345678", settings.contacts[2].phone.c_str());
    TEST_ASSERT_EQUAL_STRING("Anna", settings.contacts[2].name.c_str());
    TEST_ASSERT_FALSE(settings.contacts[2].admin);
    TEST_ASSERT_EQUAL(1, host->changes);
}

void test_add_russian_number_with_8() {
    sms(kAdmin, "ADD 89001112233");
    TEST_ASSERT_EQUAL_STRING("+79001112233", settings.contacts[2].phone.c_str());
    TEST_ASSERT_TRUE(settings.contacts[2].name.empty());
}

void test_add_admin_with_multiword_name() {
    sms(kAdmin, "add +79001112233 admin Aunt May");
    TEST_ASSERT_TRUE(settings.contacts[2].admin);
    TEST_ASSERT_EQUAL_STRING("Aunt May", settings.contacts[2].name.c_str());
}

void test_sender_in_national_format_recognized() {
    std::string r = sms("89001234567", "STATUS");
    TEST_ASSERT_EQUAL_STRING("STATUS-REPLY", r.c_str());
}

void test_sixth_contact_rejected() {
    sms(kAdmin, "ADD +79000000003");
    sms(kAdmin, "ADD +79000000004");
    sms(kAdmin, "ADD +79000000005");
    std::string r = sms(kAdmin, "ADD +79000000006");
    TEST_ASSERT_TRUE(contains(r, "limit"));
    TEST_ASSERT_EQUAL(5, (int)settings.contacts.size());
}

void test_re_add_updates_role_and_name() {
    std::string r = sms(kAdmin, "ADD +79007654321 ADMIN Peter");
    TEST_ASSERT_TRUE(contains(r, "Contact updated"));
    TEST_ASSERT_EQUAL(2, (int)settings.contacts.size());
    TEST_ASSERT_TRUE(settings.contacts[1].admin);
    TEST_ASSERT_EQUAL_STRING("Peter", settings.contacts[1].name.c_str());

    // Omitting the name preserves it while allowing the role to change.
    sms(kAdmin, "ADD 89007654321");
    TEST_ASSERT_FALSE(settings.contacts[1].admin);
    TEST_ASSERT_EQUAL_STRING("Peter", settings.contacts[1].name.c_str());
}

void test_re_add_cannot_demote_last_admin() {
    std::string r = sms(kAdmin, "ADD +79001234567 Alex");
    TEST_ASSERT_TRUE(contains(r, "At least one administrator"));
    TEST_ASSERT_TRUE(settings.contacts[0].admin);
}

void test_invalid_phone_and_name() {
    TEST_ASSERT_TRUE(contains(sms(kAdmin, "ADD 12345"), "Invalid number"));
    TEST_ASSERT_TRUE(contains(sms(kAdmin, "ADD"), "Invalid number"));
    TEST_ASSERT_TRUE(contains(sms(kAdmin, "ADD +79001112233 This name exceeds twenty characters"), "Name"));
    TEST_ASSERT_TRUE(contains(sms(kAdmin, "ADD +79001112233 Alex!"), "HELP"));
    TEST_ASSERT_EQUAL(2, (int)settings.contacts.size());
}

void test_delete_contact() {
    std::string r = sms(kAdmin, "DEL 89007654321");
    TEST_ASSERT_TRUE(contains(r, "Contact deleted"));
    TEST_ASSERT_EQUAL(1, (int)settings.contacts.size());
    TEST_ASSERT_TRUE(contains(sms(kAdmin, "DEL +79009999999"), "missing"));
}

// --- Supported commands ---

void test_status() {
    TEST_ASSERT_EQUAL_STRING("STATUS-REPLY", sms(kUser, "status").c_str());
    TEST_ASSERT_EQUAL(1, host->statusCalls);
}

void test_pause() {
    TEST_ASSERT_EQUAL_STRING("PAUSE-REPLY", sms(kUser, "PAUSE 3d").c_str());
    TEST_ASSERT_EQUAL_INT64(3 * kDay, host->lastPause);
    sms(kUser, "pause 12H");
    TEST_ASSERT_EQUAL_INT64(12 * kHour, host->lastPause);
    sms(kUser, "PAUSE 30d");
    TEST_ASSERT_EQUAL_INT64(30 * kDay, host->lastPause);

    host->lastPause = 0;
    TEST_ASSERT_TRUE(contains(sms(kUser, "PAUSE 31d"), "HELP"));
    TEST_ASSERT_TRUE(contains(sms(kUser, "PAUSE 0h"), "HELP"));
    TEST_ASSERT_TRUE(contains(sms(kUser, "PAUSE 3"), "HELP"));
    TEST_ASSERT_TRUE(contains(sms(kUser, "PAUSE"), "HELP"));
    TEST_ASSERT_EQUAL_INT64(0, host->lastPause);
}

void test_ok_test_resume_list_help() {
    TEST_ASSERT_EQUAL_STRING("ACK-REPLY", sms(kUser, "\u041E\u041A").c_str());
    TEST_ASSERT_EQUAL(1, host->lastAckSource.contact);
    TEST_ASSERT_EQUAL_STRING("TEST-REPLY", sms(kUser, "TEST").c_str());
    TEST_ASSERT_EQUAL_STRING("RESUME-REPLY", sms(kUser, "resume").c_str());

    std::string list = sms(kUser, "LIST");
    TEST_ASSERT_TRUE(contains(list, "Alex +79001234567, admin"));
    TEST_ASSERT_TRUE(contains(list, "+79007654321"));

    TEST_ASSERT_TRUE(contains(sms(kUser, "HELP"), "STATUS"));
}

// --- Confirmations and errors ---

void test_timeout_set() {
    TEST_ASSERT_EQUAL_STRING("Timeout: 36 h", sms(kAdmin, "TIMEOUT 36").c_str());
    TEST_ASSERT_EQUAL(36, settings.timeoutHours);
    TEST_ASSERT_EQUAL(1, host->changes);
}

void test_timeout_out_of_range() {
    std::string r = sms(kAdmin, "TIMEOUT 500");
    TEST_ASSERT_TRUE(contains(r, "1 to 168 h"));
    TEST_ASSERT_TRUE(contains(r, "HELP"));
    TEST_ASSERT_EQUAL(24, settings.timeoutHours);
    TEST_ASSERT_TRUE(contains(sms(kAdmin, "TIMEOUT abc"), "1 to 168 h"));
    TEST_ASSERT_EQUAL(0, host->changes);
}

void test_unknown_command() {
    std::string r = sms(kUser, "HELLO");
    TEST_ASSERT_TRUE(contains(r, "Unknown command"));
    TEST_ASSERT_TRUE(contains(r, "HELP"));
}

void test_other_settings_commands() {
    TEST_ASSERT_EQUAL_STRING("Grace period: 20 min", sms(kAdmin, "GRACE 20").c_str());
    TEST_ASSERT_EQUAL(20, settings.graceMinutes);
    TEST_ASSERT_TRUE(contains(sms(kAdmin, "GRACE 0"), "1 to 120 min"));

    TEST_ASSERT_TRUE(contains(sms(kAdmin, "MOTION on"), "Motion: on"));
    TEST_ASSERT_TRUE(settings.motionSensor);
    TEST_ASSERT_TRUE(contains(sms(kAdmin, "MOTION xyz"), "ON or OFF"));

    TEST_ASSERT_TRUE(contains(sms(kAdmin, "CALL ON"), "on"));
    TEST_ASSERT_TRUE(settings.callOnAlert);
    TEST_ASSERT_TRUE(contains(sms(kAdmin, "SOUND on"), "on"));
    TEST_ASSERT_TRUE(settings.alertSound);
    TEST_ASSERT_TRUE(contains(sms(kAdmin, "SOUND maybe"), "ON or OFF"));

    TEST_ASSERT_TRUE(contains(sms(kAdmin, "HEARTBEAT OFF"), "off"));
    TEST_ASSERT_EQUAL(0, settings.heartbeatDays);
    TEST_ASSERT_TRUE(contains(sms(kAdmin, "HEARTBEAT 3"), "every 3 d"));
    TEST_ASSERT_TRUE(contains(sms(kAdmin, "HEARTBEAT 31"), "HELP"));
    TEST_ASSERT_EQUAL(3, settings.heartbeatDays);

    TEST_ASSERT_EQUAL_STRING("Device name: Grandma May", sms(kAdmin, "NAME Grandma   May").c_str());
    TEST_ASSERT_EQUAL_STRING("Grandma May", settings.deviceName.c_str());
    TEST_ASSERT_TRUE(contains(sms(kAdmin, "NAME"), "HELP"));

    // A regular contact cannot change any of these settings.
    for (const char* cmd : {"GRACE 5", "MOTION ON", "CALL OFF", "SOUND OFF", "HEARTBEAT 1", "NAME X", "ADD +79001112233", "DEL +79001234567"})
        TEST_ASSERT_TRUE_MESSAGE(contains(sms(kUser, cmd), "Only an administrator"), cmd);
}

// --- USB console ---

void test_console_has_admin_rights() {
    TEST_ASSERT_EQUAL_STRING("Timeout: 48 h", proc->handleConsole("TIMEOUT 48").c_str());
}

void test_console_first_contact_must_be_admin() {
    settings.contacts.clear();
    TEST_ASSERT_TRUE(contains(proc->handleConsole("ADD +79001234567"), "Add an administrator first"));
    TEST_ASSERT_TRUE(settings.contacts.empty());
    TEST_ASSERT_TRUE(contains(proc->handleConsole("ADD +79001234567 ADMIN Alex"), "Contact added"));
    TEST_ASSERT_TRUE(settings.configured());
    TEST_ASSERT_TRUE(proc->handleSms("+79001234567", "STATUS").has_value());
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_unknown_sender_ignored);
    RUN_TEST(test_regular_contact_cannot_change_timeout);
    RUN_TEST(test_cannot_delete_last_admin);
    RUN_TEST(test_sms_not_accepted_when_unconfigured);
    RUN_TEST(test_add_foreign_number_with_name);
    RUN_TEST(test_add_russian_number_with_8);
    RUN_TEST(test_add_admin_with_multiword_name);
    RUN_TEST(test_sender_in_national_format_recognized);
    RUN_TEST(test_sixth_contact_rejected);
    RUN_TEST(test_re_add_updates_role_and_name);
    RUN_TEST(test_re_add_cannot_demote_last_admin);
    RUN_TEST(test_invalid_phone_and_name);
    RUN_TEST(test_delete_contact);
    RUN_TEST(test_status);
    RUN_TEST(test_pause);
    RUN_TEST(test_ok_test_resume_list_help);
    RUN_TEST(test_timeout_set);
    RUN_TEST(test_timeout_out_of_range);
    RUN_TEST(test_unknown_command);
    RUN_TEST(test_other_settings_commands);
    RUN_TEST(test_console_has_admin_rights);
    RUN_TEST(test_console_first_contact_must_be_admin);
    return UNITY_END();
}
