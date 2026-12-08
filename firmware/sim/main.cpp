// Симулятор прибора на ПК: то же ядро (lib/alarm_core), что и в прошивке,
// но вместо железа — фейки из test/support и команды с клавиатуры.
// Время виртуальное: оно идёт только при выполнении команд (`wait 24h` и т. п.).
//
// Запуск: .\firmware\tools\sim.ps1 [файл сценария]
// Без файла — диалог; с файлом — команды читаются из него (строки с # — комментарии).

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
        case DeviceState::Unconfigured: return "не настроен";
        case DeviceState::Monitoring: return "наблюдение";
        case DeviceState::PreAlert: return "предтревога";
        case DeviceState::Paused: return "пауза";
        case DeviceState::AlertInactivity: return "ТРЕВОГА (нет активности)";
        case DeviceState::AlertSos: return "ТРЕВОГА (SOS)";
    }
    return "?";
}

const char* ledName(LedPattern p) {
    switch (p) {
        case LedPattern::Off: return "выключен";
        case LedPattern::Normal: return "норма";
        case LedPattern::NoNetwork: return "нет сети";
        case LedPattern::Unconfigured: return "не настроен";
        case LedPattern::PreAlert: return "предтревога";
        case LedPattern::AlertActive: return "тревога";
        case LedPattern::LowBattery: return "низкий заряд";
    }
    return "?";
}

const char* buzzerName(BuzzerPattern p) {
    switch (p) {
        case BuzzerPattern::Off: return "молчит";
        case BuzzerPattern::PreAlert: return "прерывистый сигнал предтревоги";
        case BuzzerPattern::AlertReminder: return "напоминание о тревоге раз в минуту";
    }
    return "?";
}

const char* beepName(Beep b) {
    switch (b) {
        case Beep::Click: return "щелчок (нажатие засчитано)";
        case Beep::SosConfirm: return "сигнал запуска SOS";
    }
    return "?";
}

const char* kHelp =
    "Команды симулятора:\n"
    "  ok                     короткое нажатие кнопки «Я в порядке»\n"
    "  sos [сек]              удержание кнопки SOS (по умолчанию 3 с)\n"
    "  motion                 одно срабатывание датчика движения\n"
    "  wait <время>           перемотать время: 30s, 10m, 24h, 7d\n"
    "  sms <номер> <текст>    входящая SMS на прибор, например: sms +79001234567 STATUS\n"
    "  con <команда>          команда в USB-консоль, например: con ADD +79001234567 ADMIN Саша\n"
    "  net on|off             сотовая сеть есть / пропала\n"
    "  signal <0-100>         уровень сигнала, %\n"
    "  power on|off           сетевое питание 5 В есть / пропало\n"
    "  battery <0-100>        заряд аккумулятора, %\n"
    "  answer <номер> on|off  будет ли контакт отвечать на звонок прибора (номер как в STATUS)\n"
    "  reboot [время]         перезапуск прибора; время — сколько он был выключен\n"
    "  state                  что сейчас с прибором\n"
    "  help                   эта справка\n"
    "  quit                   выход\n"
    "Команды самого прибора (ADD, STATUS, TIMEOUT...) описаны в docs/sms-commands.md.\n";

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

// Первое слово и остаток строки.
void split(const std::string& s, std::string& head, std::string& rest) {
    size_t sp = s.find_first_of(" \t");
    head = s.substr(0, sp);
    rest = sp == std::string::npos ? "" : trim(s.substr(sp));
}

// «30s», «10m», «24h», «7d» (или с, м, ч, д) -> миллисекунды. false, если не разобрать.
bool parseDuration(const std::string& s, Millis& out) {
    size_t i = 0;
    while (i < s.size() && std::isdigit(static_cast<unsigned char>(s[i]))) ++i;
    if (i == 0 || i > 6) return false;
    Millis n = std::stoll(s.substr(0, i));
    std::string unit = s.substr(i);
    if (unit == "s" || unit == "с") out = n * kSecond;
    else if (unit == "m" || unit == "м") out = n * kMinute;
    else if (unit == "h" || unit == "ч") out = n * kHour;
    else if (unit == "d" || unit == "д") out = n * kDay;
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
        rig.clock.setTz(180);  // Москва
        rig.start();
        say(std::string("Прибор включён. Состояние: ") + stateName(rig.dev->state()));
        state_ = rig.dev->state();
        report();
    }

    // false — пора выходить.
    bool command(const std::string& line) {
        std::string head, rest;
        split(line, head, rest);
        head = lower(head);

        if (head == "quit" || head == "exit") return false;
        if (head == "help" || head == "?") {
            std::cout << kHelp;
        } else if (head == "ok") {
            say("Нажата кнопка «Я в порядке»");
            rig.inputs.ok = true;
            runFor(100, 10);
            rig.inputs.ok = false;
            runFor(100, 10);
        } else if (head == "sos") {
            Millis hold = 3 * kSecond;
            if (!rest.empty() && !parseDuration(rest + "s", hold)) return usage("sos [сек]");
            say("Кнопка SOS удерживается " + std::to_string(hold / kSecond) + " с");
            rig.inputs.sos = true;
            runFor(hold, 10);
            rig.inputs.sos = false;
            runFor(100, 10);
        } else if (head == "motion") {
            say("Датчик движения сработал");
            rig.inputs.motion = true;
            runFor(2 * kSecond, 100);
            rig.inputs.motion = false;
            runFor(500, 100);
        } else if (head == "wait") {
            Millis d = 0;
            if (!parseDuration(rest, d) || d > 60 * kDay) return usage("wait <время>, например 30s, 10m, 24h, 7d (не больше 60d)");
            runFor(d, kSecond);
            say("Прошло " + rest);
        } else if (head == "sms") {
            std::string from, text;
            split(rest, from, text);
            if (from.empty() || text.empty()) return usage("sms <номер> <текст>");
            say("Входящая SMS от " + from + ": " + text);
            rig.gw.receive(from, text);
            runFor(5 * kSecond, 100);
        } else if (head == "con") {
            if (rest.empty()) return usage("con <команда>");
            std::string reply = rig.dev->consoleCommand(rest);
            block("Ответ консоли:", reply);
            runFor(5 * kSecond, 100);
        } else if (head == "net") {
            if (!parseOnOff(rest, rig.gw.network)) return usage("net on|off");
            say(rig.gw.network ? "Сотовая сеть появилась" : "Сотовая сеть пропала");
            runFor(kSecond, 100);
        } else if (head == "signal") {
            if (!parsePercent(rest, rig.gw.signal)) return usage("signal <0-100>");
            runFor(kSecond, 100);
        } else if (head == "power") {
            if (!parseOnOff(rest, rig.power.external)) return usage("power on|off");
            say(rig.power.external ? "Сетевое питание появилось" : "Сетевое питание пропало");
            runFor(kSecond, 100);
        } else if (head == "battery") {
            if (!parsePercent(rest, rig.power.battery)) return usage("battery <0-100>");
            say("Заряд аккумулятора: " + rest + "%");
            runFor(kSecond, 100);
        } else if (head == "answer") {
            std::string number, flag;
            split(rest, number, flag);
            bool on = false;
            if (number.empty() || !parseOnOff(flag, on)) return usage("answer <номер> on|off");
            rig.gw.answerOn[number] = on;
            say(number + (on ? " будет отвечать на звонки" : " не будет отвечать на звонки"));
        } else if (head == "reboot") {
            Millis offline = 0;
            if (!rest.empty() && !parseDuration(rest, offline)) return usage("reboot [время]");
            say("Перезапуск прибора");
            rig.reboot(offline);
            report();
            runFor(5 * kSecond, 100);
        } else if (head == "state") {
            printState();
        } else {
            std::cout << "Неизвестная команда «" << head << "». Список команд: help\n";
        }
        return true;
    }

private:
    bool usage(const char* text) {
        std::cout << "Формат: " << text << "\n";
        return true;
    }

    // Местное время прибора в виде «[дд.мм чч:мм:сс]».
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

    // Заголовок и многострочный текст с отступом.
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

    // Печатает всё, что изменилось снаружи прибора с прошлого вызова.
    void report() {
        for (; seenConsole_ < rig.console.lines.size(); ++seenConsole_)
            block("USB-консоль:", rig.console.lines[seenConsole_]);

        DeviceState st = rig.dev->state();
        if (st != state_) {
            state_ = st;
            say(std::string("Состояние: ") + stateName(st));
        }
        if (rig.ind.led != led_) {
            led_ = rig.ind.led;
            say(std::string("Светодиод: ") + ledName(led_));
        }
        if (rig.ind.buzzer != buzzer_) {
            buzzer_ = rig.ind.buzzer;
            say(std::string("Зуммер: ") + buzzerName(buzzer_));
        }
        for (; seenBeeps_ < rig.ind.beeps.size(); ++seenBeeps_)
            say(std::string("Зуммер: ") + beepName(rig.ind.beeps[seenBeeps_]));

        for (; seenSent_ < rig.gw.sent.size(); ++seenSent_)
            block("SMS от прибора на " + rig.gw.sent[seenSent_].to + ":", rig.gw.sent[seenSent_].text);

        for (; seenDialed_ < rig.gw.dialed.size(); ++seenDialed_) {
            bool answered = rig.gw.status == CallStatus::Answered;
            say("Прибор звонит на " + rig.gw.dialed[seenDialed_] + (answered ? ": ответили" : ": гудки, не отвечают"));
        }
        if (rig.gw.hangups != seenHangups_) {
            seenHangups_ = rig.gw.hangups;
            say("Прибор положил трубку");
        }
    }

    void printState() {
        say(std::string("Состояние: ") + stateName(rig.dev->state()));
        std::cout << "      Светодиод: " << ledName(rig.ind.led) << "; зуммер: " << buzzerName(rig.ind.buzzer) << "\n"
                  << "      Сеть: " << (rig.gw.network ? "есть" : "нет") << ", сигнал " << rig.gw.signal << "%\n"
                  << "      Питание: " << (rig.power.external ? "от сети" : "от аккумулятора") << ", заряд "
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
            std::cerr << "Не удалось открыть сценарий: " << argv[1] << "\n";
            return 1;
        }
    }
    std::istream& in = argc > 1 ? static_cast<std::istream&>(file) : std::cin;
    bool interactive = argc <= 1 && isatty(STDIN_FILENO);

    std::cout << "Симулятор тревожной кнопки. Время виртуальное: идёт только по командам. Справка: help\n\n";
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
