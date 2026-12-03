#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest/doctest.h"

#include "hub_logic.hpp"

TEST_CASE("Формирование общего JSON состояния хаба")
{
    const std::string raw = sample_ipc_hub::BuildSharedStateJson(12, "Готов");
    const auto parsed = nlohmann::json::parse(raw);
    CHECK(parsed["sender"] == "sample.ipc-hub");
    CHECK(parsed["seq"] == 12);
    CHECK(parsed["status"] == "Готов");
}
