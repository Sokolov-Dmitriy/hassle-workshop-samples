#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest/doctest.h"

#include "bridge_logic.hpp"

TEST_CASE("Извлечение имени интерфейса из openInterface")
{
    CHECK(sample_bridge::ExtractOpenInterfaceName("openInterface('Inventory')") == "Inventory");
    CHECK(sample_bridge::ExtractOpenInterfaceName("window.openInterface( \"MainMenu\" );") == "MainMenu");
    CHECK(sample_bridge::ExtractOpenInterfaceName("console.log('noop')") == "");
}

TEST_CASE("Формирование скрипта обновления журнала")
{
    std::deque<std::string> lines = {"Открыто окно: Hud"};
    const std::string js = sample_bridge::BuildRenderScript(15, 2, "Статус ОК", lines);
    CHECK(js.find("15") != std::string::npos);
    CHECK(js.find("Открыто окно: Hud") != std::string::npos);
}
