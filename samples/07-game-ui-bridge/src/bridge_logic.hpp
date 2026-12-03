#pragma once
// ─────────────────────────────────────────────────────────────────
//  bridge_logic.hpp — разбор вызовов openInterface(...) из JS игры
//  и генерация интерфейса окна моста (без WinAPI).
// ─────────────────────────────────────────────────────────────────
#include <cstdint>
#include <deque>
#include <string>
#include <string_view>

namespace sample_bridge {

inline constexpr const char* kPageId = "sample_game_bridge";
inline constexpr const char* kCtrlOpen = "open_game_bridge";

inline std::string ExtractOpenInterfaceName(std::string_view script)
{
    constexpr std::string_view kMarker = "openInterface(";
    const size_t pos = script.find(kMarker);
    if (pos == std::string_view::npos) return {};
    size_t i = pos + kMarker.size();
    while (i < script.size() && (script[i] == ' ' || script[i] == '\t')) ++i;
    if (i >= script.size()) return {};
    const char quote = script[i];
    if (quote != '\'' && quote != '"') return {};
    ++i;
    const size_t start = i;
    while (i < script.size() && script[i] != quote) ++i;
    if (i >= script.size() || i == start) return {};
    return std::string(script.substr(start, i - start));
}

inline std::string JsStringLiteral(std::string_view sv)
{
    std::string out = "\"";
    out.reserve(sv.size() + 8);
    constexpr char hex[] = "0123456789abcdef";
    for (unsigned char c : sv) {
        if (c == '"' || c == '\\') {
            out += '\\';
            out += static_cast<char>(c);
        } else if (c == '\n') {
            out += "\\n";
        } else if (c == '\r') {
            out += "\\r";
        } else if (c < 0x20 || c == 0x7F) {
            out += "\\u00";
            out += hex[(c >> 4) & 0xF];
            out += hex[c & 0xF];
        } else {
            out += static_cast<char>(c);
        }
    }
    out += '"';
    return out;
}

inline std::string PageHtml()
{
    return "<style>"
           "#ws-s07-wrap{position:fixed;left:50%;top:50%;transform:translate(-50%,-50%);"
           "width:540px;background-color:#131720;border:1px solid #2D3748;border-radius:10px;"
           "color:#EDF2F7;font-family:'Hassle Open Sans',sans-serif;padding:16px;}"
           ".ws-s07-head{display:flex;justify-content:space-between;align-items:center;margin-bottom:10px;}"
           ".ws-s07-title{font-size:16px;font-weight:bold;color:#B794F4;}"
           ".ws-s07-sub{font-size:11px;color:#A0AEC0;margin-bottom:10px;}"
           ".ws-s07-row{display:flex;flex-wrap:wrap;margin-bottom:6px;}"
           ".ws-s07-btn{display:inline-block;padding:6px 11px;border-radius:6px;"
           "background-color:#2B6CB0;color:#FFFFFF;font-size:12px;cursor:pointer;"
           "user-select:none;margin-right:6px;margin-bottom:6px;}"
           ".ws-s07-ok{background-color:#2F855A;}"
           ".ws-s07-warn{background-color:#B7791F;}"
           ".ws-s07-sec{background-color:#2D3748;}"
           "#ws-s07-stats{font-size:12px;color:#81E6D9;margin-bottom:8px;}"
           "#ws-s07-log{background-color:#1A202C;border:1px solid #2D3748;border-radius:6px;"
           "padding:10px;font-size:12px;color:#E2E8F0;min-height:96px;white-space:pre-wrap;word-break:break-word;}"
           "</style>"
           "<div id=\"ws-s07-wrap\">"
           "<div class=\"ws-s07-head\">"
           "<div class=\"ws-s07-title\">Мост с UI игры (Пример 07)</div>"
           "<div class=\"ws-s07-btn ws-s07-sec\" data-ws-action=\"close\">Закрыть</div>"
           "</div>"
           "<div class=\"ws-s07-sub\">Разрешённое событие в client_events: OnPlayerClientSideKey</div>"
           "<div class=\"ws-s07-row\">"
           "<div class=\"ws-s07-btn\" data-ws-action=\"refresh\">Обновить статус окон</div>"
           "<div class=\"ws-s07-btn ws-s07-ok\" data-ws-action=\"ui_exec\">Запланировать ui_execute</div>"
           "<div class=\"ws-s07-btn ws-s07-warn\" data-ws-action=\"ev_allowed\">Отправить OnPlayerClientSideKey</div>"
           "<div class=\"ws-s07-btn ws-s07-sec\" data-ws-action=\"ev_denied\">Проверить запрет события</div>"
           "</div>"
           "<div id=\"ws-s07-stats\">Скриптов игры: 0</div>"
           "<div id=\"ws-s07-log\">Ожидание событий UI...</div>"
           "</div>";
}

inline std::string BuildRenderScript(uint64_t scriptCount,
                                     uint64_t uiExecCount,
                                     const std::string& lastStatus,
                                     const std::deque<std::string>& logLines)
{
    const std::string stats = "Скриптов ui_subscribe: " + std::to_string(scriptCount) +
                              " | Выполнено ui_execute: " + std::to_string(uiExecCount);
    std::string body = lastStatus;
    if (!logLines.empty()) {
        body += "\n\nПоследние события окон:";
        for (const auto& l : logLines) {
            body += "\n• " + l;
        }
    }
    return "(function(){"
           "if(!root)return;"
           "var s=root.querySelector('#ws-s07-stats');"
           "if(s)s.textContent=" + JsStringLiteral(stats) + ";"
           "var l=root.querySelector('#ws-s07-log');"
           "if(l)l.textContent=" + JsStringLiteral(body) + ";"
           "})();";
}

} // namespace sample_bridge
