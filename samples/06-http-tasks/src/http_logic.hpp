#pragma once
// ─────────────────────────────────────────────────────────────────
//  http_logic.hpp — разбор ответов httpbin.org через yyjson и UI
//  окна тестирования сети (без WinAPI).
// ─────────────────────────────────────────────────────────────────
#include <cstdint>
#include <string>
#include <string_view>

#include "yyjson.h"

namespace sample_http {

inline constexpr const char* kPageId = "sample_http_client";
inline constexpr const char* kCtrlOpen = "open_http_client";
inline constexpr const char* kCtrlAutoTimer = "auto_ping_timer";

inline std::string SummarizeHttpBinJson(std::string_view body)
{
    if (body.empty()) return "пустой ответ";
    yyjson_doc* doc = yyjson_read(body.data(), body.size(), 0);
    if (!doc) return "ответ не является JSON (" + std::to_string(body.size()) + " Б)";

    std::string summary;
    yyjson_val* root = yyjson_doc_get_root(doc);
    if (yyjson_is_obj(root)) {
        yyjson_val* urlVal = yyjson_obj_get(root, "url");
        if (yyjson_is_str(urlVal)) {
            summary += std::string("url=") + yyjson_get_str(urlVal);
        }
        yyjson_val* hdrs = yyjson_obj_get(root, "headers");
        if (yyjson_is_obj(hdrs)) {
            yyjson_val* xhdr = yyjson_obj_get(hdrs, "X-Workshop-Sample");
            if (yyjson_is_str(xhdr)) {
                summary += std::string(" | X-Workshop-Sample=") + yyjson_get_str(xhdr);
            }
        }
        yyjson_val* jsonObj = yyjson_obj_get(root, "json");
        if (yyjson_is_obj(jsonObj)) {
            yyjson_val* pl = yyjson_obj_get(jsonObj, "plugin");
            if (yyjson_is_str(pl)) {
                summary += std::string(" | json.plugin=") + yyjson_get_str(pl);
            }
        }
    }
    yyjson_doc_free(doc);
    if (summary.empty()) {
        summary = "JSON разобран (" + std::to_string(body.size()) + " Б)";
    }
    return summary;
}

inline const char* HttpErrorName(uint32_t err)
{
    switch (err) {
        case 0: return "WS_HTTP_OK";
        case 1: return "WS_HTTP_ERR_NETWORK";
        case 2: return "WS_HTTP_ERR_TIMEOUT";
        case 3: return "WS_HTTP_ERR_DENIED";
        case 4: return "WS_HTTP_ERR_ABORTED";
        default: return "UNKNOWN";
    }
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
           "#ws-s06-wrap{position:fixed;left:50%;top:50%;transform:translate(-50%,-50%);"
           "width:540px;background-color:#131720;border:1px solid #2D3748;border-radius:10px;"
           "color:#EDF2F7;font-family:'Hassle Open Sans',sans-serif;padding:16px;}"
           ".ws-s06-head{display:flex;justify-content:space-between;align-items:center;margin-bottom:10px;}"
           ".ws-s06-title{font-size:16px;font-weight:bold;color:#68D391;}"
           ".ws-s06-sub{font-size:11px;color:#A0AEC0;margin-bottom:10px;}"
           ".ws-s06-row{display:flex;flex-wrap:wrap;margin-bottom:6px;}"
           ".ws-s06-btn{display:inline-block;padding:6px 11px;border-radius:6px;"
           "background-color:#2B6CB0;color:#FFFFFF;font-size:12px;cursor:pointer;"
           "user-select:none;margin-right:6px;margin-bottom:6px;}"
           ".ws-s06-ok{background-color:#2F855A;}"
           ".ws-s06-warn{background-color:#B7791F;}"
           ".ws-s06-sec{background-color:#2D3748;}"
           "#ws-s06-out{background-color:#1A202C;border:1px solid #2D3748;border-radius:6px;"
           "padding:10px;font-size:12px;color:#E2E8F0;min-height:86px;white-space:pre-wrap;word-break:break-word;}"
           "</style>"
           "<div id=\"ws-s06-wrap\">"
           "<div class=\"ws-s06-head\">"
           "<div class=\"ws-s06-title\">HTTP-клиент и фоновые задачи (Пример 06)</div>"
           "<div class=\"ws-s06-btn ws-s06-sec\" data-ws-action=\"close\">Закрыть</div>"
           "</div>"
           "<div class=\"ws-s06-sub\">Разрешённый домен в network_allowlist: httpbin.org</div>"
           "<div class=\"ws-s06-row\">"
           "<div class=\"ws-s06-btn ws-s06-ok\" data-ws-action=\"req_get\">GET /get</div>"
           "<div class=\"ws-s06-btn\" data-ws-action=\"req_post\">POST /post (JSON)</div>"
           "<div class=\"ws-s06-btn ws-s06-warn\" data-ws-action=\"req_timeout\">Таймаут (/delay/3)</div>"
           "<div class=\"ws-s06-btn ws-s06-sec\" data-ws-action=\"req_denied\">Домен вне allowlist</div>"
           "<div class=\"ws-s06-btn ws-s06-sec\" data-ws-action=\"req_gamethread\">Вызов из потока игры</div>"
           "</div>"
           "<div id=\"ws-s06-out\">Выберите тест выше для выполнения запроса.</div>"
           "</div>";
}

inline std::string BuildOutputScript(std::string_view text)
{
    return "(function(){if(!root)return;var o=root.querySelector('#ws-s06-out');"
           "if(o)o.textContent=" + JsStringLiteral(text) + ";})();";
}

} // namespace sample_http
