#pragma once
// ─────────────────────────────────────────────────────────────────
//  selftest_logic.hpp — учёт результатов автотеста и UI (без WinAPI).
// ─────────────────────────────────────────────────────────────────
#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

namespace sample_selftest {

inline constexpr const char* kPageId = "sample_selftest_win";
inline constexpr const char* kCtrlOpen = "open_selftest";

struct TestCaseResult {
    std::string name;
    bool passed = false;
    std::string detail;
};

struct TestReport {
    size_t passedCount = 0;
    size_t failedCount = 0;
    std::string summaryLine;
    std::string bodyText;
};

inline TestReport BuildReport(const std::vector<TestCaseResult>& results, bool running)
{
    TestReport r;
    for (const auto& item : results) {
        if (item.passed) ++r.passedCount;
        else ++r.failedCount;
    }

    r.summaryLine = std::string(running ? "Выполняется... " : "Готово. ") +
                    "Пройдено: " + std::to_string(r.passedCount) +
                    " | Ошибок: " + std::to_string(r.failedCount) +
                    " | Всего: " + std::to_string(results.size());

    if (results.empty()) {
        r.bodyText = "Нажмите «Запустить все проверки», чтобы проверить контракты SDK v1 в игре.";
        return r;
    }

    for (size_t i = 0; i < results.size(); ++i) {
        if (i > 0) r.bodyText += "\n";
        r.bodyText += std::to_string(i + 1) + ". ";
        r.bodyText += results[i].passed ? "[ОК] " : "[ОШИБКА] ";
        r.bodyText += results[i].name;
        if (!results[i].detail.empty()) {
            r.bodyText += " — " + results[i].detail;
        }
    }
    return r;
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
           "#ws-s09-wrap{position:fixed;left:50%;top:50%;transform:translate(-50%,-50%);"
           "width:620px;background-color:#131720;border:1px solid #2D3748;border-radius:10px;"
           "color:#EDF2F7;font-family:'Hassle Open Sans',sans-serif;padding:16px;}"
           ".ws-s09-head{display:flex;justify-content:space-between;align-items:center;margin-bottom:10px;}"
           ".ws-s09-title{font-size:16px;font-weight:bold;color:#FC8181;}"
           ".ws-s09-row{display:flex;flex-wrap:wrap;margin-bottom:8px;}"
           ".ws-s09-btn{display:inline-block;padding:6px 12px;border-radius:6px;"
           "background-color:#2F855A;color:#FFFFFF;font-size:12px;cursor:pointer;"
           "user-select:none;margin-right:8px;margin-bottom:4px;}"
           ".ws-s09-sec{background-color:#2D3748;}"
           "#ws-s09-sum{font-size:13px;font-weight:bold;color:#81E6D9;margin-bottom:8px;}"
           "#ws-s09-log{background-color:#1A202C;border:1px solid #2D3748;border-radius:6px;"
           "padding:10px;font-size:12px;color:#E2E8F0;height:300px;overflow-y:auto;"
           "white-space:pre-wrap;word-break:break-word;}"
           "</style>"
           "<div id=\"ws-s09-wrap\">"
           "<div class=\"ws-s09-head\">"
           "<div class=\"ws-s09-title\">Автотест SDK v1 в игре (Пример 09)</div>"
           "<div class=\"ws-s09-btn ws-s09-sec\" data-ws-action=\"close\">Закрыть</div>"
           "</div>"
           "<div class=\"ws-s09-row\">"
           "<div class=\"ws-s09-btn\" data-ws-action=\"run_all\">Запустить все проверки</div>"
           "<div class=\"ws-s09-btn ws-s09-sec\" data-ws-action=\"clear\">Очистить отчёт</div>"
           "</div>"
           "<div id=\"ws-s09-sum\">Готово к запуску.</div>"
           "<div id=\"ws-s09-log\">Нажмите «Запустить все проверки», чтобы проверить все подсистемы SDK.</div>"
           "</div>";
}

inline std::string BuildRenderScript(const TestReport& rep)
{
    return "(function(){"
           "if(!root)return;"
           "var s=root.querySelector('#ws-s09-sum');"
           "if(s)s.textContent=" + JsStringLiteral(rep.summaryLine) + ";"
           "var l=root.querySelector('#ws-s09-log');"
           "if(l)l.textContent=" + JsStringLiteral(rep.bodyText) + ";"
           "})();";
}

} // namespace sample_selftest
