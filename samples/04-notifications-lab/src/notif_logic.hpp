#pragma once
// ─────────────────────────────────────────────────────────────────
//  notif_logic.hpp — чистая логика примера 04 (без WinAPI).
// ─────────────────────────────────────────────────────────────────
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

namespace sample_notif {

inline constexpr const char* kPageId = "sample_notif_lab";
inline constexpr const char* kCtrlOpen = "open_notif_lab";

inline constexpr const char* kTagCompact = "demo_compact";
inline constexpr const char* kTagLarge = "demo_large";
inline constexpr const char* kTagProgress = "demo_progress";

inline constexpr size_t kMaxTagBytes = 48;
inline constexpr size_t kMaxTitleBytes = 96;
inline constexpr size_t kMaxTextBytes = 320;
inline constexpr size_t kMaxBadgeBytes = 24;
inline constexpr size_t kMaxFactsBytes = 128;
inline constexpr size_t kMaxFactLineBytes = 32;

inline bool ValidateFactsLimits(std::string_view facts)
{
    if (facts.size() > kMaxFactsBytes) return false;
    int lines = 0;
    size_t start = 0;
    while (start <= facts.size()) {
        const size_t nl = facts.find('\n', start);
        const size_t end = (nl == std::string_view::npos) ? facts.size() : nl;
        const std::string_view part = facts.substr(start, end - start);
        if (part.size() > kMaxFactLineBytes) return false;
        ++lines;
        if (nl == std::string_view::npos) break;
        start = nl + 1;
    }
    return lines <= 3;
}

inline std::string CompactText(uint32_t counter)
{
    return "Обновление карточки по общему тегу, шаг №" + std::to_string(counter);
}

inline std::string ProgressText(int percent)
{
    if (percent >= 100) return "Операция успешно завершена";
    return "Выполнение задачи: " + std::to_string(percent) + "%";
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

inline std::string PageHtml()
{
    return "<style>"
           "#ws-s04-wrap{position:fixed;left:50%;top:50%;transform:translate(-50%,-50%);"
           "width:480px;background-color:#131720;border:1px solid #2D3748;border-radius:10px;"
           "color:#EDF2F7;font-family:'Hassle Open Sans',sans-serif;padding:16px;}"
           ".ws-s04-head{display:flex;justify-content:space-between;align-items:center;margin-bottom:12px;}"
           ".ws-s04-title{font-size:16px;font-weight:bold;color:#F6AD55;}"
           ".ws-s04-sec{font-size:12px;color:#A0AEC0;margin-top:10px;margin-bottom:6px;}"
           ".ws-s04-row{display:flex;flex-wrap:wrap;margin-bottom:4px;}"
           ".ws-s04-btn{display:inline-block;padding:6px 11px;border-radius:6px;"
           "background-color:#2B6CB0;color:#FFFFFF;font-size:12px;cursor:pointer;"
           "user-select:none;margin-right:6px;margin-bottom:6px;}"
           ".ws-s04-ok{background-color:#2F855A;}"
           ".ws-s04-warn{background-color:#B7791F;}"
           ".ws-s04-err{background-color:#9B2C2C;}"
           ".ws-s04-secbtn{background-color:#2D3748;}"
           "#ws-s04-status{font-size:12px;color:#81E6D9;margin-top:10px;min-height:16px;}"
           "</style>"
           "<div id=\"ws-s04-wrap\">"
           "<div class=\"ws-s04-head\">"
           "<div class=\"ws-s04-title\">Витрина уведомлений (Пример 04)</div>"
           "<div class=\"ws-s04-btn ws-s04-secbtn\" data-ws-action=\"close\">Закрыть</div>"
           "</div>"
           "<div class=\"ws-s04-sec\">Обычные тосты (notify_toast)</div>"
           "<div class=\"ws-s04-row\">"
           "<div class=\"ws-s04-btn\" data-ws-action=\"toast_info\">Инфо</div>"
           "<div class=\"ws-s04-btn ws-s04-ok\" data-ws-action=\"toast_ok\">Успех</div>"
           "<div class=\"ws-s04-btn ws-s04-warn\" data-ws-action=\"toast_warn\">Предупреждение</div>"
           "<div class=\"ws-s04-btn ws-s04-err\" data-ws-action=\"toast_err\">Ошибка</div>"
           "</div>"
           "<div class=\"ws-s04-sec\">Расширенные карточки (notify_ex)</div>"
           "<div class=\"ws-s04-row\">"
           "<div class=\"ws-s04-btn\" data-ws-action=\"ex_compact\">Компактная (по тегу)</div>"
           "<div class=\"ws-s04-btn ws-s04-ok\" data-ws-action=\"ex_large\">Крупная (3 чипа)</div>"
           "</div>"
           "<div class=\"ws-s04-sec\">Конечная операция с прогрессом и снятие карточек</div>"
           "<div class=\"ws-s04-row\">"
           "<div class=\"ws-s04-btn ws-s04-ok\" data-ws-action=\"prog_start\">Запустить прогресс</div>"
           "<div class=\"ws-s04-btn ws-s04-warn\" data-ws-action=\"prog_cancel\">Прервать прогресс</div>"
           "<div class=\"ws-s04-btn ws-s04-err\" data-ws-action=\"dismiss_all\">Снять все (NULL)</div>"
           "</div>"
           "<div id=\"ws-s04-status\">Нажмите любую кнопку для проверки.</div>"
           "</div>";
}

inline std::string BuildStatusScript(std::string_view status)
{
    return "(function(){if(!root)return;var s=root.querySelector('#ws-s04-status');"
           "if(s)s.textContent=" + JsStringLiteral(status) + ";})();";
}

} // namespace sample_notif
