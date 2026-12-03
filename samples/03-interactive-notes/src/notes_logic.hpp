#pragma once
// ─────────────────────────────────────────────────────────────────
//  notes_logic.hpp — чистая логика блокнота (без WinAPI).
//  Использует nlohmann_json для сериализации заметок и строит
//  интерфейс под Coherent Gameface (без <button> с кириллицей и gap).
// ─────────────────────────────────────────────────────────────────
#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

#include "nlohmann/json.hpp"

namespace sample_notes {

inline constexpr const char* kPageId = "sample_notes_window";
inline constexpr const char* kCtrlOpen = "notes_open";
inline constexpr const char* kCtrlHotkey = "notes_hotkey";
inline constexpr size_t kMaxNotes = 30;
inline constexpr size_t kMaxNoteLen = 160;

struct NoteItem {
    std::string tag;
    std::string text;
};

inline std::string SanitizeTag(std::string_view tag)
{
    if (tag == "Важно" || tag == "Сделка" || tag == "Обычная") {
        return std::string(tag);
    }
    return "Обычная";
}

inline std::string TrimAndClamp(std::string_view sv, size_t maxBytes)
{
    size_t b = 0;
    while (b < sv.size() && (sv[b] == ' ' || sv[b] == '\t' || sv[b] == '\r' || sv[b] == '\n')) ++b;
    size_t e = sv.size();
    while (e > b && (sv[e - 1] == ' ' || sv[e - 1] == '\t' || sv[e - 1] == '\r' || sv[e - 1] == '\n')) --e;
    std::string res(sv.substr(b, e - b));
    if (res.size() > maxBytes) {
        size_t cut = maxBytes;
        while (cut > 0 && (static_cast<unsigned char>(res[cut]) & 0xC0u) == 0x80u) {
            --cut;
        }
        res.resize(cut);
    }
    return res;
}

inline std::string SerializeNotesJson(const std::vector<NoteItem>& notes)
{
    nlohmann::json arr = nlohmann::json::array();
    for (const auto& n : notes) {
        arr.push_back({{"tag", SanitizeTag(n.tag)}, {"text", n.text}});
    }
    return arr.dump(2);
}

inline std::vector<NoteItem> ParseNotesJson(std::string_view raw)
{
    std::vector<NoteItem> out;
    if (raw.empty()) return out;
    const nlohmann::json parsed = nlohmann::json::parse(raw.begin(), raw.end(), nullptr, false);
    if (!parsed.is_array()) return out;

    for (const auto& item : parsed) {
        if (!item.is_object()) continue;
        if (!item.contains("text") || !item["text"].is_string()) continue;
        std::string txt = TrimAndClamp(item["text"].get<std::string>(), kMaxNoteLen);
        if (txt.empty()) continue;
        std::string tg = "Обычная";
        if (item.contains("tag") && item["tag"].is_string()) {
            tg = SanitizeTag(item["tag"].get<std::string>());
        }
        out.push_back({std::move(tg), std::move(txt)});
        if (out.size() >= kMaxNotes) break;
    }
    return out;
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

inline std::string NotesPageHtml()
{
    return "<style>"
           "#ws-s03-wrap,#ws-s03-wrap *{box-sizing:border-box;font-family:'Hassle Open Sans',sans-serif;}"
           "#ws-s03-wrap{position:fixed;left:50%;top:50%;transform:translate(-50%,-50%);"
           "width:560px;background-color:#131720;border:1px solid #2D3748;border-radius:10px;"
           "color:#EDF2F7;font-family:'Hassle Open Sans',sans-serif;padding:16px;"
           "box-shadow:0 16px 40px rgba(0,0,0,0.55);}"
           ".ws-s03-head{display:flex;flex-direction:row;justify-content:space-between;align-items:center;margin-bottom:12px;}"
           ".ws-s03-title{font-size:17px;font-weight:bold;color:#63B3ED;}"
           ".ws-s03-hint{font-size:11px;color:#A0AEC0;margin-top:2px;}"
           ".ws-s03-btn{display:inline-block;padding:6px 12px;border-radius:6px;"
           "background-color:#2B6CB0;color:#FFFFFF;font-size:13px;cursor:pointer;user-select:none;white-space:nowrap;flex-shrink:0;}"
           ".ws-s03-btn-sec{background-color:#2D3748;}"
           ".ws-s03-btn-del{background-color:#9B2C2C;padding:4px 9px;font-size:12px;}"
           ".ws-s03-btn-copy{background-color:#2F855A;padding:4px 9px;font-size:12px;margin-right:6px;}"
           ".ws-s03-form{display:flex;flex-direction:row;align-items:center;margin-bottom:8px;}"
           "#ws-s03-input{flex:1 1 0%;min-width:0;padding:7px 10px;border-radius:6px;border:1px solid #4A5568;"
           "background-color:#1A202C;color:#FFFFFF;font-family:'Hassle Open Sans',sans-serif;font-size:13px;margin-right:8px;}"
           ".ws-s03-tags{display:flex;flex-direction:row;align-items:center;margin-bottom:10px;}"
           ".ws-s03-tag-lbl{font-size:12px;color:#A0AEC0;margin-right:8px;white-space:nowrap;}"
           ".ws-s03-tag-btn{display:inline-block;padding:4px 10px;border-radius:5px;border:1px solid #4A5568;"
           "background-color:#1A202C;color:#CBD5E0;font-size:12px;cursor:pointer;user-select:none;"
           "margin-right:6px;white-space:nowrap;flex-shrink:0;}"
           ".ws-s03-tag-on{background-color:#2C5282;border-color:#63B3ED;color:#FFFFFF;font-weight:bold;}"
           ".ws-s03-bar{display:flex;flex-direction:row;align-items:center;margin-bottom:10px;}"
           ".ws-s03-bar .ws-s03-btn{margin-right:8px;}"
           "#ws-s03-status{font-size:12px;color:#81E6D9;margin-bottom:8px;min-height:16px;}"
           "#ws-s03-list{max-height:240px;overflow-y:auto;border-top:1px solid #2D3748;padding-top:8px;}"
           ".ws-s03-row{display:flex;flex-direction:row;justify-content:space-between;align-items:center;"
           "padding:6px 8px;background-color:#1A202C;border-radius:6px;margin-bottom:6px;}"
           ".ws-s03-row-txt{display:flex;flex-direction:row;align-items:center;flex:1 1 0%;min-width:0;"
           "font-size:13px;color:#E2E8F0;margin-right:8px;}"
           ".ws-s03-badge{display:inline-block;flex-shrink:0;white-space:nowrap;padding:2px 7px;border-radius:4px;"
           "background-color:#2C5282;font-size:11px;margin-right:8px;color:#BEE3F8;}"
           ".ws-s03-text{flex:1 1 0%;min-width:0;word-wrap:break-word;overflow-wrap:break-word;}"
           ".ws-s03-acts{display:flex;flex-direction:row;align-items:center;flex-shrink:0;}"
           "</style>"
           "<div id=\"ws-s03-wrap\">"
           "<div class=\"ws-s03-head\">"
           "<div><div class=\"ws-s03-title\">Блокнот игрока (Пример 03)</div>"
           "<div class=\"ws-s03-hint\">Горячая клавиша: Alt+N | Закрыть: Esc</div></div>"
           "<div class=\"ws-s03-btn ws-s03-btn-sec\" data-ws-action=\"close\">Закрыть</div>"
           "</div>"
           "<div class=\"ws-s03-form\">"
           "<input id=\"ws-s03-input\" type=\"text\" placeholder=\"Введите текст заметки...\" data-ws-change=\"draft\" />"
           "<div class=\"ws-s03-btn\" data-ws-action=\"add\">Добавить</div>"
           "</div>"
           "<div class=\"ws-s03-tags\">"
           "<div class=\"ws-s03-tag-lbl\">Категория:</div>"
           "<div class=\"ws-s03-tag-btn ws-s03-tag-on\" data-ws-tag=\"Обычная\" data-ws-action=\"tag\" data-ws-payload=\"Обычная\">Обычная</div>"
           "<div class=\"ws-s03-tag-btn\" data-ws-tag=\"Важно\" data-ws-action=\"tag\" data-ws-payload=\"Важно\">Важно</div>"
           "<div class=\"ws-s03-tag-btn\" data-ws-tag=\"Сделка\" data-ws-action=\"tag\" data-ws-payload=\"Сделка\">Сделка</div>"
           "</div>"
           "<div class=\"ws-s03-bar\">"
           "<div class=\"ws-s03-btn ws-s03-btn-sec\" data-ws-action=\"paste\">Вставить из буфера</div>"
           "<div class=\"ws-s03-btn ws-s03-btn-sec\" data-ws-action=\"probe_clip\">Проверить буфер вне UI</div>"
           "</div>"
           "<div id=\"ws-s03-status\">Готово к работе.</div>"
           "<div id=\"ws-s03-list\"></div>"
           "</div>";
}

inline std::string BuildRenderScript(const std::vector<NoteItem>& notes,
                                     std::string_view draft,
                                     std::string_view currentTag,
                                     std::string_view status)
{
    nlohmann::json arr = nlohmann::json::array();
    for (const auto& n : notes) {
        arr.push_back({{"tag", n.tag}, {"text", n.text}});
    }
    const std::string itemsJson = arr.dump();
    const std::string activeTag = SanitizeTag(currentTag);

    return "(function(){"
           "if(!root)return;"
           "var inp=root.querySelector('#ws-s03-input');"
           "if(inp)inp.value=" + JsStringLiteral(draft) + ";"
           "var curTag=" + JsStringLiteral(activeTag) + ";"
           "var tbtns=root.querySelectorAll('.ws-s03-tag-btn');"
           "for(var k=0;k<tbtns.length;k++){"
           "var isOn=(tbtns[k].getAttribute('data-ws-tag')===curTag);"
           "tbtns[k].className=isOn?'ws-s03-tag-btn ws-s03-tag-on':'ws-s03-tag-btn';}"
           "var st=root.querySelector('#ws-s03-status');"
           "if(st)st.textContent=" + JsStringLiteral(status) + ";"
           "var list=root.querySelector('#ws-s03-list');"
           "if(!list)return;"
           "while(list.firstChild)list.removeChild(list.firstChild);"
           "var items=" + itemsJson + ";"
           "if(!items.length){"
           "var empty=document.createElement('div');"
           "empty.className='ws-s03-hint';"
           "empty.textContent='Заметок пока нет. Добавьте первую или вставьте из буфера.';"
           "list.appendChild(empty);return;}"
           "for(var i=0;i<items.length;i++){"
           "var row=document.createElement('div');row.className='ws-s03-row';"
           "var left=document.createElement('div');left.className='ws-s03-row-txt';"
           "var badge=document.createElement('div');badge.className='ws-s03-badge';badge.textContent=items[i].tag;"
           "var txt=document.createElement('div');txt.className='ws-s03-text';txt.textContent=items[i].text;"
           "left.appendChild(badge);left.appendChild(txt);"
           "var acts=document.createElement('div');acts.className='ws-s03-acts';"
           "var cpy=document.createElement('div');cpy.className='ws-s03-btn ws-s03-btn-copy';"
           "cpy.setAttribute('data-ws-action','copy');cpy.setAttribute('data-ws-payload',String(i));cpy.textContent='Копировать';"
           "var del=document.createElement('div');del.className='ws-s03-btn ws-s03-btn-del';"
           "del.setAttribute('data-ws-action','delete');del.setAttribute('data-ws-payload',String(i));del.textContent='Удалить';"
           "acts.appendChild(cpy);acts.appendChild(del);"
           "row.appendChild(left);row.appendChild(acts);list.appendChild(row);"
           "}})();";
}

} // namespace sample_notes
