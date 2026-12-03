#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest/doctest.h"

#include "hud_prefs_logic.hpp"

TEST_CASE("Ограничение размера шрифта и экранирование строк JS")
{
    CHECK(sample_hud::ClampFontSize(8.0) == sample_hud::kMinFontSize);
    CHECK(sample_hud::ClampFontSize(40.0) == sample_hud::kMaxFontSize);
    CHECK(sample_hud::ClampFontSize(18.4) == 18);

    const std::string lit = sample_hud::JsStringLiteral("Привет \"мир\"\nстрока");
    CHECK(lit == "\"Привет \\\"мир\\\"\\nстрока\"");
}

TEST_CASE("Генерация HTML и скрипта обновления HUD")
{
    const std::string html = sample_hud::HudPageHtml();
    CHECK(html.find("ws-s02-box") != std::string::npos);
    CHECK(html.find("<script") == std::string::npos);

    sample_hud::HudSnapshot snap;
    snap.label = "Мой HUD";
    snap.nickname = "Tester";
    snap.server = 5;
    snap.sessionActive = true;
    snap.gameFocused = true;
    snap.inventoryOpen = true;
    snap.phoneOpen = true;
    snap.savedRecords = 7;
    snap.fontSize = 16;

    const std::string js = sample_hud::BuildHudUpdateScript(snap);
    CHECK(js.find("Мой HUD") != std::string::npos);
    CHECK(js.find("Tester") != std::string::npos);
    CHECK(js.find("Сервер: 5") != std::string::npos);
    CHECK(js.find("Инвентарь: да") != std::string::npos);
    CHECK(js.find("Телефон: да") != std::string::npos);
    CHECK(js.find("16px") != std::string::npos);
}
