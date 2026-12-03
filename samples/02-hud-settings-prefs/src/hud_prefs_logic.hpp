#pragma once
// ─────────────────────────────────────────────────────────────────
//  hud_prefs_logic.hpp — чистая логика примера 02 (без WinAPI).
// ─────────────────────────────────────────────────────────────────
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <string_view>

namespace sample_hud {

inline constexpr const char* kPageId = "sample_hud_status";
inline constexpr const char* kCtrlVisible = "hud_visible";
inline constexpr const char* kCtrlFontSize = "hud_font_size";
inline constexpr const char* kCtrlWriteLog = "write_log_btn";
inline constexpr const char* kCtrlReset = "reset_btn";

inline constexpr const char* kPrefVisible = "hud_visible";
inline constexpr const char* kPrefFontSize = "hud_font_size";
inline constexpr const char* kPrefCustomLabel = "hud_label";

inline constexpr int kMinFontSize = 12;
inline constexpr int kMaxFontSize = 24;
inline constexpr int kDefaultFontSize = 14;
inline constexpr const char* kDefaultLabel = "Статус сессии";

struct HudSnapshot {
    std::string label = kDefaultLabel;
    std::string nickname;
    int32_t server = 0;
    bool sessionActive = false;
    bool gameFocused = false;
    bool inventoryOpen = false;
    bool phoneOpen = false;
    bool mainMenuOpen = false;
    std::string lastWindowEvent = "нет";
    uint64_t savedRecords = 0;
    int fontSize = kDefaultFontSize;
};

inline int ClampFontSize(double v)
{
    if (!std::isfinite(v)) return kDefaultFontSize;
    return std::clamp(static_cast<int>(std::lround(v)), kMinFontSize, kMaxFontSize);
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
        } else if (c == '\t') {
            out += "\\t";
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

inline std::string HudPageHtml()
{
    return "<style>"
           "#ws-s02-box{position:fixed;top:24px;left:24px;min-width:250px;max-width:420px;"
           "padding:10px 14px;border-radius:8px;background-color:rgba(15,18,24,0.78);"
           "border:1px solid rgba(255,255,255,0.14);color:#EDF1F7;"
           "font-family:'Hassle Open Sans',sans-serif;pointer-events:none;}"
           "#ws-s02-title{font-weight:bold;color:#4FD1C5;margin-bottom:6px;}"
           ".ws-s02-row{color:#D5DCE6;margin-bottom:3px;}"
           ".ws-s02-muted{color:#8E9BAE;font-size:12px;}"
           "</style>"
           "<div id=\"ws-s02-box\">"
           "<div id=\"ws-s02-title\">Статус сессии</div>"
           "<div id=\"ws-s02-player\" class=\"ws-s02-row\">Игрок: —</div>"
           "<div id=\"ws-s02-focus\" class=\"ws-s02-row\">Фокус: — | Инвентарь: — | Телефон: — | Меню: —</div>"
           "<div id=\"ws-s02-win\" class=\"ws-s02-muted\">Событие окна: нет</div>"
           "<div id=\"ws-s02-file\" class=\"ws-s02-muted\">Записей в журнале: 0</div>"
           "</div>";
}

inline std::string BuildHudUpdateScript(const HudSnapshot& s)
{
    const std::string title = s.label.empty() ? std::string(kDefaultLabel) : s.label;
    const std::string playerLine =
        "Игрок: " + (s.nickname.empty() ? std::string("не в игре") : s.nickname) +
        " | Сервер: " + (s.server > 0 ? std::to_string(s.server) : std::string("—")) +
        (s.sessionActive ? " (в сессии)" : " (ожидание)");
    const std::string focusLine =
        std::string("Фокус: ") + (s.gameFocused ? "да" : "нет") +
        " | Инвентарь: " + (s.inventoryOpen ? "да" : "нет") +
        " | Телефон: " + (s.phoneOpen ? "да" : "нет") +
        " | Меню: " + (s.mainMenuOpen ? "да" : "нет");
    const std::string winLine = "Последнее окно: " + s.lastWindowEvent;
    const std::string fileLine = "Записей в session_log.txt: " + std::to_string(s.savedRecords);
    const int fontPx = ClampFontSize(s.fontSize);

    return "(function(){"
           "if(!root)return;"
           "root.style.pointerEvents='none';"
           "var box=root.querySelector('#ws-s02-box');"
           "if(box)box.style.fontSize='" + std::to_string(fontPx) + "px';"
           "var t=root.querySelector('#ws-s02-title');"
           "if(t)t.textContent=" + JsStringLiteral(title) + ";"
           "var p=root.querySelector('#ws-s02-player');"
           "if(p)p.textContent=" + JsStringLiteral(playerLine) + ";"
           "var f=root.querySelector('#ws-s02-focus');"
           "if(f)f.textContent=" + JsStringLiteral(focusLine) + ";"
           "var w=root.querySelector('#ws-s02-win');"
           "if(w)w.textContent=" + JsStringLiteral(winLine) + ";"
           "var fl=root.querySelector('#ws-s02-file');"
           "if(fl)fl.textContent=" + JsStringLiteral(fileLine) + ";"
           "})();";
}

} // namespace sample_hud
