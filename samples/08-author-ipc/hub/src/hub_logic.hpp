#pragma once
// ─────────────────────────────────────────────────────────────────
//  hub_logic.hpp — чистая логика IPC-хаба (без WinAPI).
// ─────────────────────────────────────────────────────────────────
#include <cstdint>
#include <string>
#include <string_view>

#include "nlohmann/json.hpp"

namespace sample_ipc_hub {

inline constexpr const char* kPageId = "sample_ipc_hub_win";
inline constexpr const char* kCtrlOpen = "open_ipc_hub";
inline constexpr const char* kClientId = "sample.ipc-client";
inline constexpr const char* kTopicStatus = "status";
inline constexpr const char* kTopicPing = "ping";
inline constexpr const char* kTopicClientCmd = "client_cmd";

inline std::string BuildSharedStateJson(uint64_t seq, std::string_view statusText)
{
    nlohmann::json j = {
        {"sender", "sample.ipc-hub"},
        {"seq", seq},
        {"status", statusText},
    };
    return j.dump(2);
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
           "#ws-s08h-wrap{position:fixed;left:24%;top:50%;transform:translate(-50%,-50%);"
           "width:420px;background-color:#131720;border:1px solid #2D3748;border-radius:10px;"
           "color:#EDF2F7;font-family:'Hassle Open Sans',sans-serif;padding:16px;}"
           ".ws-s08h-head{display:flex;justify-content:space-between;align-items:center;margin-bottom:10px;}"
           ".ws-s08h-title{font-size:15px;font-weight:bold;color:#4FD1C5;}"
           ".ws-s08h-row{display:flex;flex-wrap:wrap;margin-bottom:6px;}"
           ".ws-s08h-btn{display:inline-block;padding:6px 10px;border-radius:6px;"
           "background-color:#2B6CB0;color:#FFFFFF;font-size:12px;cursor:pointer;"
           "user-select:none;margin-right:6px;margin-bottom:6px;}"
           ".ws-s08h-ok{background-color:#2F855A;}"
           ".ws-s08h-warn{background-color:#B7791F;}"
           ".ws-s08h-sec{background-color:#2D3748;}"
           "#ws-s08h-out{background-color:#1A202C;border:1px solid #2D3748;border-radius:6px;"
           "padding:10px;font-size:12px;color:#E2E8F0;min-height:86px;white-space:pre-wrap;word-break:break-word;}"
           "</style>"
           "<div id=\"ws-s08h-wrap\">"
           "<div class=\"ws-s08h-head\">"
           "<div class=\"ws-s08h-title\">IPC-хаб (sample.ipc-hub)</div>"
           "<div class=\"ws-s08h-btn ws-s08h-sec\" data-ws-action=\"close\">Закрыть</div>"
           "</div>"
           "<div class=\"ws-s08h-row\">"
           "<div class=\"ws-s08h-btn ws-s08h-ok\" data-ws-action=\"pub_sticky\">Отправить sticky</div>"
           "<div class=\"ws-s08h-btn\" data-ws-action=\"pub_ping\">Отправить ping</div>"
           "<div class=\"ws-s08h-btn ws-s08h-warn\" data-ws-action=\"clear_sticky\">Очистить sticky (NULL)</div>"
           "<div class=\"ws-s08h-btn ws-s08h-sec\" data-ws-action=\"write_file\">Записать shared_state.json</div>"
           "<div class=\"ws-s08h-btn ws-s08h-sec\" data-ws-action=\"check_client\">Проверить клиента</div>"
           "</div>"
           "<div id=\"ws-s08h-out\">Хаб готов к работе.</div>"
           "</div>";
}

inline std::string BuildOutputScript(std::string_view text)
{
    return "(function(){if(!root)return;var o=root.querySelector('#ws-s08h-out');"
           "if(o)o.textContent=" + JsStringLiteral(text) + ";})();";
}

} // namespace sample_ipc_hub
