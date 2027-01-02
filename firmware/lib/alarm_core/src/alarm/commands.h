#pragma once

// Parse and run SMS and USB console commands.

#include <optional>
#include <string>
#include <vector>

#include "alarm/ports.h"
#include "alarm/settings.h"

namespace alarmcore {

struct CommandSource {
    bool console = false;  // USB console with physical access and administrator privileges
    int contact = -1;      // index of the contact who sent the SMS
};

// Device actions that require more than a settings change.
class CommandHost {
public:
    virtual ~CommandHost() = default;
    virtual std::string statusReply() = 0;
    virtual std::string acknowledge(const CommandSource& src) = 0;
    virtual std::string sendTest() = 0;
    virtual std::string pause(Millis duration) = 0;
    virtual std::string resume() = 0;
    // Save first, then replace the active settings.
    virtual bool applySettings(const Settings& next) = 0;
};

struct CommandInfo {
    const char* keyword;
    bool adminOnly;
};

// All supported commands. Also used to check help and documentation.
const std::vector<CommandInfo>& commandList();

class CommandProcessor {
public:
    CommandProcessor(const Settings& settings, CommandHost& host);

    // SMS command. An empty result means the device is unconfigured or the sender is unknown.
    // In either case the device takes no action and sends no reply.
    std::optional<std::string> handleSms(const std::string& sender, const std::string& text);

    // USB console commands always run with administrator privileges.
    std::string handleConsole(const std::string& text);

private:
    std::string execute(const CommandSource& src, const std::string& text);
    std::string add(const std::vector<std::string>& words);
    std::string del(const std::vector<std::string>& words);
    int findExact(const std::string& phoneE164) const;

    std::string commit(const Settings& next, const std::string& reply);

    const Settings& settings_;
    CommandHost& host_;
};

}  // namespace alarmcore
