#pragma once
// ─────────────────────────────────────────────────────────────────
//  chat_logic.hpp — чистая логика примера 01 (без WinAPI).
//  Покрывает разбор аргументов, поиск ключевых слов в строке чата
//  и форматирование сообщений на русском языке.
// ─────────────────────────────────────────────────────────────────
#include <cctype>
#include <cstdint>
#include <string>
#include <string_view>

namespace sample_chat {

inline constexpr const char* kChatPrefix = "[Чат-пример]";
inline constexpr const char* kCtrlListen = "listen_chat";

inline std::string TrimAscii(std::string_view sv)
{
    size_t b = 0;
    while (b < sv.size() && std::isspace(static_cast<unsigned char>(sv[b]))) ++b;
    size_t e = sv.size();
    while (e > b && std::isspace(static_cast<unsigned char>(sv[e - 1]))) --e;
    return std::string(sv.substr(b, e - b));
}

inline bool ContainsCaseInsensitive(std::string_view haystack, std::string_view needle)
{
    if (needle.empty() || haystack.size() < needle.size()) return false;
    for (size_t i = 0; i + needle.size() <= haystack.size(); ++i) {
        bool match = true;
        for (size_t j = 0; j < needle.size(); ++j) {
            const unsigned char a = static_cast<unsigned char>(haystack[i + j]);
            const unsigned char b = static_cast<unsigned char>(needle[j]);
            if (std::tolower(a) != std::tolower(b)) {
                match = false;
                break;
            }
        }
        if (match) return true;
    }
    return false;
}

inline bool IsOwnLocalMessage(std::string_view line)
{
    return line.find(kChatPrefix) != std::string_view::npos;
}

inline bool MatchInterestingLine(std::string_view line, std::string_view nickname, std::string& outReason)
{
    outReason.clear();
    if (line.empty() || IsOwnLocalMessage(line)) return false;

    if (!nickname.empty() && ContainsCaseInsensitive(line, nickname)) {
        outReason = "упоминание ника";
        return true;
    }
    if (line.find("продам") != std::string_view::npos ||
        line.find("Продам") != std::string_view::npos) {
        outReason = "объявление о продаже";
        return true;
    }
    if (line.find("куплю") != std::string_view::npos ||
        line.find("Куплю") != std::string_view::npos) {
        outReason = "объявление о покупке";
        return true;
    }
    return false;
}

inline std::string FormatSessionLine(const char* nickname, int32_t server,
                                     uint64_t totalLines, uint64_t matchedLines,
                                     bool listening, uint32_t conflictRc)
{
    const std::string nick = (nickname && *nickname) ? nickname : "не определён";
    const std::string srv = (server > 0) ? std::to_string(server) : "неизвестен";
    return std::string(kChatPrefix) + " Игрок: " + nick +
           " | Сервер: " + srv +
           " | Строк чата: " + std::to_string(totalLines) +
           " (совпадений: " + std::to_string(matchedLines) + ")" +
           " | Прослушка: " + (listening ? "вкл" : "выкл") +
           " | Проверка конфликта /help: код " + std::to_string(conflictRc);
}

inline std::string FormatHelpLine()
{
    return std::string(kChatPrefix) +
           " Команды: /shelp, /ws_sample_chat_commands_info,"
           " /ws_sample_chat_commands_listen [on|off], /ws_sample_chat_commands_time";
}

} // namespace sample_chat
