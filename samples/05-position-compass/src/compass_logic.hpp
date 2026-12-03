#pragma once
// ─────────────────────────────────────────────────────────────────
//  compass_logic.hpp — чистая математика координат и HUD (без WinAPI).
//  Использует библиотеку fmt из allowlist deps.json.
// ─────────────────────────────────────────────────────────────────
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <string_view>

#include "fmt/format.h"

namespace sample_compass {

inline constexpr const char* kPageId = "sample_compass_hud";
inline constexpr const char* kCtrlVisible = "compass_visible";
inline constexpr const char* kCtrlInterval = "compass_interval_ms";
inline constexpr const char* kCtrlMinDist = "compass_min_dist";
inline constexpr const char* kCtrlMark = "compass_mark";
inline constexpr const char* kCtrlClearMark = "compass_clear_mark";
inline constexpr const char* kCtrlResetPath = "compass_reset_path";

inline constexpr const char* kPrefVisible = "visible";
inline constexpr const char* kPrefInterval = "interval_ms";
inline constexpr const char* kPrefMinDist = "min_dist";
inline constexpr const char* kPrefMarkX = "mark_x";
inline constexpr const char* kPrefMarkY = "mark_y";
inline constexpr const char* kPrefMarkZ = "mark_z";

struct Vec3 {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
};

struct CompassState {
    bool hasPos = false;
    Vec3 pos{};
    int interior = 0;

    bool hasMark = false;
    Vec3 mark{};

    double totalDistance = 0.0;
    uint32_t intervalMs = 1000;
    float minDistM = 2.0f;
};

inline uint32_t ClampIntervalMs(double v)
{
    if (!std::isfinite(v)) return 1000u;
    const int iv = std::clamp(static_cast<int>(std::lround(v)), 500, 5000);
    return static_cast<uint32_t>(iv);
}

inline float ClampMinDist(double v)
{
    if (!std::isfinite(v)) return 2.0f;
    return static_cast<float>(std::clamp(static_cast<int>(std::lround(v)), 1, 20));
}

inline double Distance3D(Vec3 a, Vec3 b)
{
    const double dx = static_cast<double>(b.x) - static_cast<double>(a.x);
    const double dy = static_cast<double>(b.y) - static_cast<double>(a.y);
    const double dz = static_cast<double>(b.z) - static_cast<double>(a.z);
    return std::sqrt(dx * dx + dy * dy + dz * dz);
}

inline double Distance2D(Vec3 a, Vec3 b)
{
    const double dx = static_cast<double>(b.x) - static_cast<double>(a.x);
    const double dy = static_cast<double>(b.y) - static_cast<double>(a.y);
    return std::sqrt(dx * dx + dy * dy);
}

// Направление по координатам GTA: +Y = Север, +X = Восток.
inline const char* CardinalDirection(Vec3 from, Vec3 to)
{
    const double dx = static_cast<double>(to.x) - static_cast<double>(from.x);
    const double dy = static_cast<double>(to.y) - static_cast<double>(from.y);
    if (dx * dx + dy * dy < 0.25) return "на месте";

    constexpr double kPi = 3.14159265358979323846;
    double deg = std::atan2(dx, dy) * (180.0 / kPi);
    if (deg < 0.0) deg += 360.0;

    static constexpr const char* kDirs[] = {"С", "СВ", "В", "ЮВ", "Ю", "ЮЗ", "З", "СЗ"};
    const int idx = static_cast<int>(std::lround(deg / 45.0)) % 8;
    return kDirs[idx];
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

inline std::string CompassPageHtml()
{
    return "<style>"
           "#ws-s05-box{position:fixed;top:170px;left:24px;min-width:250px;max-width:340px;"
           "padding:10px 14px;border-radius:8px;background-color:rgba(15,18,24,0.78);"
           "border:1px solid rgba(255,255,255,0.14);color:#EDF1F7;"
           "font-family:'Hassle Open Sans',sans-serif;font-size:13px;pointer-events:none;}"
           ".ws-s05-title{font-weight:bold;color:#90CDF4;margin-bottom:5px;}"
           ".ws-s05-row{color:#E2E8F0;margin-bottom:3px;}"
           ".ws-s05-muted{color:#A0AEC0;font-size:12px;}"
           "</style>"
           "<div id=\"ws-s05-box\">"
           "<div class=\"ws-s05-title\">Навигатор (Пример 05)</div>"
           "<div id=\"ws-s05-coords\" class=\"ws-s05-row\">Координаты: ожидание...</div>"
           "<div id=\"ws-s05-mark\" class=\"ws-s05-row\">Метка: не задана</div>"
           "<div id=\"ws-s05-path\" class=\"ws-s05-muted\">Пройдено: 0.0 м</div>"
           "</div>";
}

inline std::string BuildUpdateScript(const CompassState& st)
{
    const std::string coordsLine = st.hasPos
        ? fmt::format("XYZ: {:.1f}, {:.1f}, {:.1f} | Инт: {}",
                      st.pos.x, st.pos.y, st.pos.z, st.interior)
        : std::string("Координаты: ожидание позиции игрока...");

    std::string markLine = "Метка: не задана (/ws_sample_compass_mark)";
    if (st.hasMark && st.hasPos) {
        markLine = fmt::format("До метки: {:.1f} м ({})",
                               Distance2D(st.pos, st.mark),
                               CardinalDirection(st.pos, st.mark));
    } else if (st.hasMark) {
        markLine = fmt::format("Метка: {:.1f}, {:.1f}, {:.1f}",
                               st.mark.x, st.mark.y, st.mark.z);
    }

    const std::string pathLine = fmt::format(
        "Путь: {:.1f} м | Порог: {} мс / {:.0f} м",
        st.totalDistance, st.intervalMs, st.minDistM);

    return "(function(){"
           "if(!root)return;"
           "root.style.pointerEvents='none';"
           "var c=root.querySelector('#ws-s05-coords');"
           "if(c)c.textContent=" + JsStringLiteral(coordsLine) + ";"
           "var m=root.querySelector('#ws-s05-mark');"
           "if(m)m.textContent=" + JsStringLiteral(markLine) + ";"
           "var p=root.querySelector('#ws-s05-path');"
           "if(p)p.textContent=" + JsStringLiteral(pathLine) + ";"
           "})();";
}

} // namespace sample_compass
