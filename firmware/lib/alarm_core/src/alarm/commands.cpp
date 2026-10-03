#include "alarm/commands.h"

#include "alarm/messages.h"
#include "alarm/phone.h"
#include "alarm/text.h"

namespace alarmcore {

namespace {

std::optional<int> parseInt(const std::string& s) {
    if (s.empty() || s.size() > 5) return std::nullopt;
    int v = 0;
    for (char c : s) {
        if (c < '0' || c > '9') return std::nullopt;
        v = v * 10 + (c - '0');
    }
    return v;
}

// «12h» или «3d» (регистр не важен), от 1 часа до 30 суток.
std::optional<Millis> parsePause(const std::string& s) {
    if (s.size() < 2) return std::nullopt;
    char unit = s.back();
    auto n = parseInt(s.substr(0, s.size() - 1));
    if (!n || *n <= 0) return std::nullopt;
    Millis ms;
    if (unit == 'h' || unit == 'H')
        ms = *n * kHour;
    else if (unit == 'd' || unit == 'D')
        ms = *n * kDay;
    else
        return std::nullopt;
    if (ms > 30 * kDay) return std::nullopt;
    return ms;
}

std::optional<bool> parseOnOff(const std::string& s) {
    std::string u = text::upperAscii(s);
    if (u == "ON") return true;
    if (u == "OFF") return false;
    return std::nullopt;
}

}  // namespace

const std::vector<CommandInfo>& commandList() {
    static const std::vector<CommandInfo> list = {
        {"HELP", false},  {"STATUS", false},    {"OK", false},   {"TEST", false},   {"PAUSE", false},
        {"RESUME", false}, {"LIST", false},     {"TIMEOUT", true}, {"GRACE", true}, {"MODE", true},
        {"ADD", true},    {"DEL", true},        {"CALL", true},  {"SOUND", true},   {"HEARTBEAT", true},
        {"NAME", true},
    };
    return list;
}

CommandProcessor::CommandProcessor(Settings& settings, CommandHost& host) : settings_(settings), host_(host) {}

std::optional<std::string> CommandProcessor::handleSms(const std::string& sender, const std::string& text) {
    if (!settings_.configured()) return std::nullopt;
    int idx = settings_.findContact(sender);
    if (idx < 0) return std::nullopt;
    CommandSource src;
    src.contact = idx;
    return execute(src, text);
}

std::string CommandProcessor::handleConsole(const std::string& text) {
    CommandSource src;
    src.console = true;
    return execute(src, text);
}

int CommandProcessor::findExact(const std::string& phoneE164) const {
    for (size_t i = 0; i < settings_.contacts.size(); ++i)
        if (settings_.contacts[i].phone == phoneE164) return static_cast<int>(i);
    return -1;
}

std::string CommandProcessor::execute(const CommandSource& src, const std::string& text) {
    auto words = text::splitWords(text);
    if (words.empty()) return msg::unknownCommand();
    std::string kw = text::commandKeyword(words[0]);

    const CommandInfo* info = nullptr;
    for (const auto& c : commandList())
        if (kw == c.keyword) info = &c;
    if (info == nullptr) return msg::unknownCommand();

    bool isAdmin = src.console ||
                   (src.contact >= 0 && static_cast<size_t>(src.contact) < settings_.contacts.size() &&
                    settings_.contacts[static_cast<size_t>(src.contact)].admin);
    if (info->adminOnly && !isAdmin) return msg::adminOnly();

    const std::string arg = words.size() > 1 ? words[1] : std::string();

    if (kw == "HELP") return msg::help();
    if (kw == "STATUS") return host_.statusReply();
    if (kw == "OK") return host_.acknowledge(src);
    if (kw == "TEST") return host_.sendTest();
    if (kw == "LIST") return msg::contactList(settings_);
    if (kw == "RESUME") return host_.resume();

    if (kw == "PAUSE") {
        auto d = parsePause(arg);
        if (!d) return msg::badPause();
        return host_.pause(*d);
    }

    if (kw == "TIMEOUT") {
        auto v = parseInt(arg);
        if (!v || *v < Settings::kMinTimeoutHours || *v > Settings::kMaxTimeoutHours) return msg::badTimeout();
        settings_.timeoutHours = *v;
        host_.settingsChanged();
        return msg::timeoutSet(*v);
    }

    if (kw == "GRACE") {
        auto v = parseInt(arg);
        if (!v || *v < Settings::kMinGraceMinutes || *v > Settings::kMaxGraceMinutes) return msg::badGrace();
        settings_.graceMinutes = *v;
        host_.settingsChanged();
        return msg::graceSet(*v);
    }

    if (kw == "MODE") {
        std::string u = text::upperAscii(arg);
        ActivityMode m;
        if (u == "BUTTON")
            m = ActivityMode::Button;
        else if (u == "PIR")
            m = ActivityMode::Pir;
        else if (u == "BOTH")
            m = ActivityMode::Both;
        else
            return msg::badMode();
        settings_.mode = m;
        host_.settingsChanged();
        return msg::modeSet(m);
    }

    if (kw == "CALL" || kw == "SOUND") {
        auto on = parseOnOff(arg);
        if (!on) return msg::badOnOff();
        if (kw == "CALL") {
            settings_.callOnAlert = *on;
            host_.settingsChanged();
            return msg::callSet(*on);
        }
        settings_.alertSound = *on;
        host_.settingsChanged();
        return msg::soundSet(*on);
    }

    if (kw == "HEARTBEAT") {
        int days;
        if (text::upperAscii(arg) == "OFF") {
            days = 0;
        } else {
            auto v = parseInt(arg);
            if (!v || *v < Settings::kMinHeartbeatDays || *v > Settings::kMaxHeartbeatDays) return msg::badHeartbeat();
            days = *v;
        }
        settings_.heartbeatDays = days;
        host_.settingsChanged();
        return msg::heartbeatSet(days);
    }

    if (kw == "NAME") {
        std::string name = text::joinWords(words, 1);
        if (!text::isValidName(name, Settings::kMaxNameChars)) return msg::badName();
        settings_.deviceName = name;
        host_.settingsChanged();
        return msg::nameSet(name);
    }

    if (kw == "ADD") return add(words);
    if (kw == "DEL") return del(words);

    return msg::unknownCommand();
}

std::string CommandProcessor::add(const std::vector<std::string>& words) {
    if (words.size() < 2) return msg::badPhone();
    auto phone = phone::normalize(words[1]);
    if (!phone) return msg::badPhone();

    bool admin = false;
    size_t nameFrom = 2;
    if (words.size() > 2 && text::upperAscii(words[2]) == "ADMIN") {
        admin = true;
        nameFrom = 3;
    }
    std::string name = text::joinWords(words, nameFrom);
    if (!name.empty() && !text::isValidName(name, Settings::kMaxNameChars)) return msg::badName();

    int idx = findExact(*phone);
    if (idx < 0) {
        if (settings_.contacts.size() >= Settings::kMaxContacts) return msg::contactLimit();
        if (!admin && settings_.adminCount() == 0) return msg::needAdminFirst();
        Contact c;
        c.phone = *phone;
        c.name = name;
        c.admin = admin;
        settings_.contacts.push_back(c);
        host_.settingsChanged();
        return msg::contactSaved(c, true);
    }

    Contact& c = settings_.contacts[static_cast<size_t>(idx)];
    if (c.admin && !admin && settings_.adminCount() == 1) return msg::lastAdmin();
    c.admin = admin;
    if (!name.empty()) c.name = name;  // без имени в команде — имя не меняется
    host_.settingsChanged();
    return msg::contactSaved(c, false);
}

std::string CommandProcessor::del(const std::vector<std::string>& words) {
    if (words.size() < 2) return msg::badPhone();
    auto phone = phone::normalize(words[1]);
    if (!phone) return msg::badPhone();
    int idx = findExact(*phone);
    if (idx < 0) return msg::contactNotFound();
    Contact c = settings_.contacts[static_cast<size_t>(idx)];
    if (c.admin && settings_.adminCount() == 1) return msg::lastAdmin();
    settings_.contacts.erase(settings_.contacts.begin() + idx);
    host_.settingsChanged();
    return msg::contactDeleted(c);
}

}  // namespace alarmcore
