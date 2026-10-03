// Справка HELP и справочник docs/sms-commands.md описывают один и тот же набор команд (задача 2.5).

#include <unity.h>

#include <fstream>
#include <set>
#include <sstream>
#include <string>

#include "alarm/commands.h"
#include "alarm/messages.h"
#include "alarm/text.h"

using namespace alarmcore;

void setUp() {}
void tearDown() {}

namespace {

std::string readDoc() {
    // Тесты запускаются из каталога firmware/.
    for (const char* path : {"../docs/sms-commands.md", "docs/sms-commands.md"}) {
        std::ifstream f(path);
        if (f) {
            std::stringstream ss;
            ss << f.rdbuf();
            return ss.str();
        }
    }
    return "";
}

// Ключевые слова из первой колонки таблиц: строки вида «| `KEYWORD ...` |».
std::set<std::string> docKeywords(const std::string& doc) {
    std::set<std::string> out;
    std::istringstream in(doc);
    std::string line;
    while (std::getline(in, line)) {
        if (line.rfind("| `", 0) != 0) continue;
        size_t start = 3;
        size_t end = start;
        while (end < line.size() && line[end] >= 'A' && line[end] <= 'Z') ++end;
        if (end > start) out.insert(line.substr(start, end - start));
    }
    return out;
}

bool helpMentions(const std::string& help, const std::string& kw) {
    for (const auto& w : text::splitWords(help)) {
        std::string clean;
        for (char c : w)
            if (c >= 'A' && c <= 'Z') clean.push_back(c);
            else break;
        if (clean == kw) return true;
    }
    return false;
}

}  // namespace

void test_doc_lists_exactly_the_supported_commands() {
    std::string doc = readDoc();
    TEST_ASSERT_FALSE_MESSAGE(doc.empty(), "docs/sms-commands.md не найден");
    auto documented = docKeywords(doc);

    std::set<std::string> supported;
    for (const auto& c : commandList()) supported.insert(c.keyword);

    for (const auto& kw : supported) TEST_ASSERT_TRUE_MESSAGE(documented.count(kw) == 1, kw.c_str());
    for (const auto& kw : documented) TEST_ASSERT_TRUE_MESSAGE(supported.count(kw) == 1, kw.c_str());
}

void test_help_mentions_every_command_except_itself() {
    std::string help = msg::help();
    for (const auto& c : commandList()) {
        if (std::string(c.keyword) == "HELP") continue;
        TEST_ASSERT_TRUE_MESSAGE(helpMentions(help, c.keyword), c.keyword);
    }
}

void test_help_fits_three_sms_segments() { TEST_ASSERT_LESS_OR_EQUAL(3, text::smsSegments(msg::help())); }

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_doc_lists_exactly_the_supported_commands);
    RUN_TEST(test_help_mentions_every_command_except_itself);
    RUN_TEST(test_help_fits_three_sms_segments);
    return UNITY_END();
}
