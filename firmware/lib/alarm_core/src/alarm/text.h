#pragma once

// Работа с текстом в UTF-8: разбор команд, проверка имён, подсчёт длины SMS.

#include <cstddef>
#include <string>
#include <vector>

namespace alarmcore::text {

// Декодирует UTF-8 в кодовые точки. false — битая последовательность.
bool decodeUtf8(const std::string& s, std::u32string& out);

// Число символов (кодовых точек) в строке UTF-8; для битой строки — число байтов.
size_t charCount(const std::string& s);

// Убирает пробельные символы ASCII по краям.
std::string trim(const std::string& s);

// Делит строку на слова по пробельным символам ASCII.
std::vector<std::string> splitWords(const std::string& s);

// Склеивает слова через один пробел, начиная с позиции from.
std::string joinWords(const std::vector<std::string>& words, size_t from);

// Переводит латиницу в верхний регистр, остальные байты не трогает.
std::string upperAscii(std::string s);

// Ключевое слово команды: верхний регистр, без знаков препинания в конце,
// кириллические «О» и «К» заменены латинскими (чтобы «ок» читалось как OK).
std::string commandKeyword(const std::string& word);

// Имя контакта или прибора: 1–maxChars символов, только кириллица, латиница, цифры и пробелы.
bool isValidName(const std::string& name, size_t maxChars);

// Число сегментов SMS: GSM-7 (160/153 символа) для ASCII, иначе UCS2 (70/67).
int smsSegments(const std::string& s);

}  // namespace alarmcore::text
