#pragma once

// Разбор и выполнение SMS-команд и команд USB-консоли.

#include <optional>
#include <string>
#include <vector>

#include "alarm/ports.h"
#include "alarm/settings.h"

namespace alarmcore {

struct CommandSource {
    bool console = false;  // USB-консоль: физический доступ, права администратора
    int contact = -1;      // индекс контакта, приславшего SMS
};

// Действия, которые выполняет сам прибор (их нельзя сделать, просто поменяв настройки).
class CommandHost {
public:
    virtual ~CommandHost() = default;
    virtual std::string statusReply() = 0;
    virtual std::string acknowledge(const CommandSource& src) = 0;
    virtual std::string sendTest() = 0;
    virtual std::string pause(Millis duration) = 0;
    virtual std::string resume() = 0;
    // Сначала сохранить, затем заменить действующие настройки.
    virtual bool applySettings(const Settings& next) = 0;
};

struct CommandInfo {
    const char* keyword;
    bool adminOnly;
};

// Все поддерживаемые команды (по ним же проверяется справка и документация).
const std::vector<CommandInfo>& commandList();

class CommandProcessor {
public:
    CommandProcessor(const Settings& settings, CommandHost& host);

    // Команда из SMS. Пусто — отправитель не из списка контактов или прибор не настроен:
    // команда не выполняется, ответа нет.
    std::optional<std::string> handleSms(const std::string& sender, const std::string& text);

    // Команда из USB-консоли: всегда выполняется с правами администратора.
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
