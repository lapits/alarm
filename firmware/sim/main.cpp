// The PC simulator uses the same core as the firmware (lib/alarm_core)
// with test doubles from test/support and keyboard input instead of hardware.
// Simulated time advances only when commands run (for example, wait 24h).
//
// Run .\firmware\tools\sim.ps1 [scenario file]
// Omit the file for interactive mode. In a scenario file, # starts a comment.

#include <unistd.h>

#include <cctype>
#include <cstdio>
#include <ctime>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>

#include "rig.h"

using namespace alarmcore;

namespace {

const char* stateName(DeviceState s) {
    switch (s) {
        case DeviceState::Unconfigured: return "unconfigured";
        case DeviceState::Monitoring: return "monitoring";
        case DeviceState::PreAlert: return "reminder";
        case DeviceState::Paused: return "paused";
        case DeviceState::AlertInactivity: return "ALERT (inactivity)";
        case DeviceState::AlertSos: return "ALERT (SOS)";
    }
    return "?";
}

const char* ledName(LedPattern p) {
    switch (p) {
        case LedPattern::Off: return "off";
        case LedPattern::Normal: return "normal";
        case LedPattern::NoNetwork: return "no network";
        case LedPattern::Unconfigured: return "unconfigured";
        case LedPattern::PreAlert: return "reminder";
        case LedPattern::AlertActive: return "alert";
        case LedPattern::LowBattery: return "low battery";
    }
    return "?";
}

const char* buzzerName(BuzzerPattern p) {
    switch (p) {
        case BuzzerPattern::Off: return "silent";
        case BuzzerPattern::PreAlert: return "intermittent reminder";
        case BuzzerPattern::AlertReminder: return "alert reminder once a minute";
    }
    return "?";
}

const char* beepName(Beep b) {
    switch (b) {
        case Beep::Click: return "click (press registered)";
        case Beep::SosConfirm: return "SOS startup tone";
    }
    return "?";
}

const char* kHelp =
    "Simulator commands:\n"
    "  ok                     Press and release the check-in button\n"
    "  sos [seconds]          Hold SOS (default 3 seconds)\n"
    "  motion                 Trigger the motion sensor once\n"
    "  wait <duration>        Advance time by 30s, 10m, 24h or 7d\n"
    "  sms <number> <text>    Simulate an incoming SMS, e.g. sms +79001234567 STATUS\n"
    "  con <command>          Send a USB console command, e.g. con ADD +79001234567 ADMIN Alex\n"
    "  net on|off             Enable or disable cellular service\n"
    "  signal <0-100>         Set signal strength in percent\n"
    "  power on|off           Connect or disconnect external 5 V power\n"
    "  battery <0-100>        Set battery charge in percent\n"
    "  answer <number> on|off Set whether the contact answers calls (use the saved number)\n"
    "  reboot [duration]      Restart after the specified downtime\n"
    "  state                  Show current device status\n"
    "  help                   Display this help\n"
    "  quit                   Exit\n"
    "See docs/sms-commands.md for device commands such as ADD, STATUS and TIMEOUT.\n";

std::string lower(std::string s) {
    for (auto& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

std::string trim(const std::string& s) {
    size_t b = s.find_first_not_of(" \t\r\n");
    if (b == std::string::npos) return "";
    size_t e = s.find_last_not_of(" \t\r\n");
    return s.substr(b, e - b + 1);
}

// Split into the first word and the rest of the line.
void split(const std::string& s, std::string& head, std::string& rest) {
    size_t sp = s.find_first_of(" \t");
    head = s.substr(0, sp);
    rest = sp == std::string::npos ? "" : trim(s.substr(sp));
}

// Parse 30s, 10m, 24h or 7d as milliseconds. Accept Cyrillic unit aliases. Return false on error.
bool parseDuration(const std::string& s, Millis& out) {
    size_t i = 0;
    while (i < s.size() && std::isdigit(static_cast<unsigned char>(s[i]))) ++i;
    if (i == 0 || i > 6) return false;
    Millis n = std::stoll(s.substr(0, i));
    std::string unit = s.substr(i);
    if (unit == "s" || unit == "\u0441") out = n * kSecond;
    else if (unit == "m" || unit == "\u043C") out = n * kMinute;
    else if (unit == "h" || unit == "\u0447") out = n * kHour;
    else if (unit == "d" || unit == "\u0434") out = n * kDay;
    else return false;
    return true;
}

bool parseOnOff(const std::string& s, bool& out) {
    std::string v = lower(s);
    if (v == "on") out = true;
    else if (v == "off") out = false;
    else return false;
    return true;
}

bool parsePercent(const std::string& s, int& out) {
    if (s.empty() || s.size() > 3) return false;
    for (char c : s)
        if (!std::isdigit(static_cast<unsigned char>(c))) return false;
    out = std::stoi(s);
    return out <= 100;
}

class Sim {
public:
    Sim() {
        rig.clock.setUtc(static_cast<int64_t>(std::time(nullptr)));
        rig.clock.setTz(180);  // Moscow
        rig.start();
        say(std::string("Device powered on. State: ") + stateName(rig.dev->state()));
        state_ = rig.dev->state();
        report();
    }

    // Return false to exit.
    bool command(const std::string& line) {
        std::string head, rest;
        split(line, head, rest);
        head = lower(head);

        if (head == "quit" || head == "exit") return false;
        if (head == "help" || head == "?") {
            std::cout << kHelp;
        } else if (head == "ok") {
            say("Check-in button pressed");
            rig.inputs.ok = true;
            runFor(100, 10);
            rig.inputs.ok = false;
            runFor(100, 10);
        } else if (head == "sos") {
            Millis hold = 3 * kSecond;
            if (!rest.empty() && !parseDuration(rest + "s", hold)) return usage("sos [seconds]");
            say("Holding SOS for " + std::to_string(hold / kSecond) + " s");
            rig.inputs.sos = true;
            runFor(hold, 10);
            rig.inputs.sos = false;
            runFor(100, 10);
        } else if (head == "motion") {
            say("Motion sensor triggered");
            rig.inputs.motion = true;
            runFor(2 * kSecond, 100);
            rig.inputs.motion = false;
            runFor(500, 100);
        } else if (head == "wait") {
            Millis d = 0;
            if (!parseDuration(rest, d) || d > 60 * kDay) return usage("wait <duration>, e.g. 30s, 10m, 24h or 7d (up to 60d)");
            runFor(d, kSecond);
            say("Time advanced by " + rest);
        } else if (head == "sms") {
            std::string from, text;
            split(rest, from, text);
            if (from.empty() || text.empty()) return usage("sms <number> <text>");
            say("Incoming SMS from " + from + ": " + text);
            rig.gw.receive(from, text);
            runFor(5 * kSecond, 100);
        } else if (head == "con") {
            if (rest.empty()) return usage("con <command>");
            std::string reply = rig.dev->consoleCommand(rest);
            block("Console reply:", reply);
            runFor(5 * kSecond, 100);
        } else if (head == "net") {
            if (!parseOnOff(rest, rig.gw.network)) return usage("net on|off");
            say(rig.gw.network ? "Cellular service restored" : "Cellular service lost");
            runFor(kSecond, 100);
        } else if (head == "signal") {
            if (!parsePercent(rest, rig.gw.signal)) return usage("signal <0-100>");
            runFor(kSecond, 100);
        } else if (head == "power") {
            if (!parseOnOff(rest, rig.power.external)) return usage("power on|off");
            say(rig.power.external ? "External power restored" : "External power lost");
            runFor(kSecond, 100);
        } else if (head == "battery") {
            if (!parsePercent(rest, rig.power.battery)) return usage("battery <0-100>");
            say("Battery charge: " + rest + "%");
            runFor(kSecond, 100);
        } else if (head == "answer") {
            std::string number, flag;
            split(rest, number, flag);
            bool on = false;
            if (number.empty() || !parseOnOff(flag, on)) return usage("answer <number> on|off");
            rig.gw.answerOn[number] = on;
            say(number + (on ? " will answer calls" : " will ignore calls"));
        } else if (head == "reboot") {
            Millis offline = 0;
            if (!rest.empty() && !parseDuration(rest, offline)) return usage("reboot [duration]");
            say("Restarting device");
            rig.reboot(offline);
            report();
            runFor(5 * kSecond, 100);
        } else if (head == "state") {
            printState();
        } else {
            std::cout << "Unknown command '" << head << "'. Type help for commands.\n";
        }
        return true;
    }

private:
    bool usage(const char* text) {
        std::cout << "Usage: " << text << "\n";
        return true;
    }

    // Local device time in [DD.MM HH:MM:SS] format.
    std::string stamp() {
        auto utc = rig.clock.utcSeconds();
        std::time_t local = static_cast<std::time_t>(*utc + rig.clock.tzOffsetMinutes() * 60);
        std::tm tm = *std::gmtime(&local);
        char buf[32];
        std::snprintf(buf, sizeof buf, "[%02d.%02d %02d:%02d:%02d]", tm.tm_mday, tm.tm_mon + 1, tm.tm_hour, tm.tm_min,
                      tm.tm_sec);
        return buf;
    }

    void say(const std::string& text) { std::cout << stamp() << " " << text << "\n"; }

    // Heading followed by indented multiline text.
    void block(const std::string& title, const std::string& text) {
        say(title);
        std::istringstream in(text);
        std::string line;
        while (std::getline(in, line)) std::cout << "      | " << line << "\n";
    }

    void runFor(Millis duration, Millis step) {
        Millis end = rig.clock.monoMs() + duration;
        while (rig.clock.monoMs() < end) {
            Millis d = end - rig.clock.monoMs();
            rig.clock.advance(d < step ? d : step);
            rig.tick();
            report();
        }
    }

    // Print external changes since the previous call.
    void report() {
        for (; seenConsole_ < rig.console.lines.size(); ++seenConsole_)
            block("USB console:", rig.console.lines[seenConsole_]);

        DeviceState st = rig.dev->state();
        if (st != state_) {
            state_ = st;
            say(std::string("State: ") + stateName(st));
        }
        if (rig.ind.led != led_) {
            led_ = rig.ind.led;
            say(std::string("LED: ") + ledName(led_));
        }
        if (rig.ind.buzzer != buzzer_) {
            buzzer_ = rig.ind.buzzer;
            say(std::string("Buzzer: ") + buzzerName(buzzer_));
        }
        for (; seenBeeps_ < rig.ind.beeps.size(); ++seenBeeps_)
            say(std::string("Buzzer: ") + beepName(rig.ind.beeps[seenBeeps_]));

        for (; seenSent_ < rig.gw.sent.size(); ++seenSent_)
            block("Device SMS to " + rig.gw.sent[seenSent_].to + ":", rig.gw.sent[seenSent_].text);

        for (; seenDialed_ < rig.gw.dialed.size(); ++seenDialed_) {
            bool answered = rig.gw.status == CallStatus::Answered;
            say("Device calling " + rig.gw.dialed[seenDialed_] + (answered ? ": answered" : ": ringing, no answer"));
        }
        if (rig.gw.hangups != seenHangups_) {
            seenHangups_ = rig.gw.hangups;
            say("Device hung up");
        }
    }

    void printState() {
        say(std::string("State: ") + stateName(rig.dev->state()));
        std::cout << "      LED: " << ledName(rig.ind.led) << ", buzzer: " << buzzerName(rig.ind.buzzer) << "\n"
                  << "      Network: " << (rig.gw.network ? "online" : "offline") << ", signal " << rig.gw.signal << "%\n"
                  << "      Power: " << (rig.power.external ? "external" : "battery") << ", charge "
                  << rig.power.battery << "%\n";
    }

    fakes::Rig rig;
    DeviceState state_ = DeviceState::Unconfigured;
    LedPattern led_ = LedPattern::Off;
    BuzzerPattern buzzer_ = BuzzerPattern::Off;
    size_t seenConsole_ = 0;
    size_t seenBeeps_ = 0;
    size_t seenSent_ = 0;
    size_t seenDialed_ = 0;
    int seenHangups_ = 0;
};

}  // namespace

int main(int argc, char** argv) {
    std::ifstream file;
    if (argc > 1) {
        file.open(argv[1]);
        if (!file) {
            std::cerr << "Could not open scenario: " << argv[1] << "\n";
            return 1;
        }
    }
    std::istream& in = argc > 1 ? static_cast<std::istream&>(file) : std::cin;
    bool interactive = argc <= 1 && isatty(STDIN_FILENO);

    std::cout << "Alarm button simulator. Only commands advance time. Type help for commands.\n\n";
    Sim sim;

    std::string line;
    while (true) {
        if (interactive) std::cout << "\n> " << std::flush;
        if (!std::getline(in, line)) break;
        line = trim(line);
        if (line.empty() || line[0] == '#') continue;
        if (!interactive) std::cout << "\n> " << line << "\n";
        if (!sim.command(line)) break;
    }
    return 0;
}
