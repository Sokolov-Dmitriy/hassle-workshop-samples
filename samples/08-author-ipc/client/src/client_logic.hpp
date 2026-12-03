#pragma once
// ─────────────────────────────────────────────────────────────────
//  client_logic.hpp — чистая логика IPC-клиента (без WinAPI).
// ─────────────────────────────────────────────────────────────────
#include <cstdint>
#include <string>
#include <string_view>

#include "nlohmann/json.hpp"

namespace sample_ipc_client {

inline constexpr const char* kPageId = "sample_ipc_client_win";
inline constexpr const char* kCtrlOpen = "open_ipc_client";
inline constexpr const char* kHubId = "sample.ipc-hub";
inline constexpr const char* kTopicStatus = "status";
inline constexpr const char* kTopicPing = "ping";
inline constexpr const char* kTopicClientCmd = "client_cmd";

inline std::string SummarizeSharedFile(std::string_view raw)
{
    if (raw.empty()) return "файл shared_state.json пуст или не найден";
    const nlohmann::json j = nlohmann::json::parse(raw.begin(), raw.end(), nullptr, false);
    if (!j.is_object()) return "некорректный JSON в shared_state.json";
    const std::string sender = j.value("sender", "?");
    const uint64_t seq = j.value("seq", uint64_t{0});
    const std::string st = j.value("status", "?");
    return "shared_state.json -> от " + sender + ", seq=" + std::to_string(seq) + ", статус: " + st;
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
           "#ws-s08c-wrap{position:fixed;left:74%;top:50%;transform:translate(-50%,-50%);"
           "width:420px;background-color:#131720;border:1px solid #2D3748;border-radius:10px;"
           "color:#EDF2F7;font-family:'Hassle Open Sans',sans-serif;padding:16px;}"
           ".ws-s08c-head{display:flex;justify-content:space-between;align-items:center;margin-bottom:10px;}"
           ".ws-s08c-title{font-size:15px;font-weight:bold;color:#F6E05E;}"
           ".ws-s08c-row{display:flex;flex-wrap:wrap;margin-bottom:6px;}"
           ".ws-s08c-btn{display:inline-block;padding:6px 10px;border-radius:6px;"
           "background-color:#2B6CB0;color:#FFFFFF;font-size:12px;cursor:pointer;"
           "user-select:none;margin-right:6px;margin-bottom:6px;}"
           ".ws-s08c-ok{background-color:#2F855A;}"
           ".ws-s08c-sec{background-color:#2D3748;}"
           "#ws-s08c-out{background-color:#1A202C;border:1px solid #2D3748;border-radius:6px;"
           "padding:10px;font-size:12px;color:#E2E8F0;min-height:86px;white-space:pre-wrap;word-break:break-word;}"
           "</style>"
           "<div id=\"ws-s08c-wrap\">"
           "<div class=\"ws-s08c-head\">"
           "<div class=\"ws-s08c-title\">IPC-клиент (sample.ipc-client)</div>"
           "<div class=\"ws-s08c-btn ws-s08c-sec\" data-ws-action=\"close\">Закрыть</div>"
           "</div>"
           "<div class=\"ws-s08c-row\">"
           "<div class=\"ws-s08c-btn ws-s08c-ok\" data-ws-action=\"send_cmd\">Отправить команду хабу</div>"
           "<div class=\"ws-s08c-btn\" data-ws-action=\"read_file\">Прочитать shared_state.json</div>"
           "<div class=\"ws-s08c-btn ws-s08c-sec\" data-ws-action=\"resub_status\">Переподписаться на status</div>"
           "</div>"
           "<div id=\"ws-s08c-out\">Ожидание сообщений от хаба...</div>"
           "</div>";
}

inline std::string BuildOutputScript(std::string_view text)
{
    return "(function(){if(!root)return;var o=root.querySelector('#ws-s08c-out');"
           "if(o)o.textContent=" + JsStringLiteral(text) + ";})();";
}

} // namespace sample_ipc_client
