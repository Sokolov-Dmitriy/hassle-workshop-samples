#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest/doctest.h"

#include "selftest_logic.hpp"

TEST_CASE("Подсчёт статистики и формирование отчёта автотеста")
{
    const std::vector<sample_selftest::TestCaseResult> rows = {
        {"get_data_dir", true, "len=42"},
        {"prefs_get_str", false, "код=6"},
    };
    const auto rep = sample_selftest::BuildReport(rows, false);
    CHECK(rep.passedCount == 1);
    CHECK(rep.failedCount == 1);
    CHECK(rep.summaryLine.find("Пройдено: 1") != std::string::npos);
    CHECK(rep.summaryLine.find("Ошибок: 1") != std::string::npos);
    CHECK(rep.bodyText.find("[ОК] get_data_dir") != std::string::npos);
    CHECK(rep.bodyText.find("[ОШИБКА] prefs_get_str") != std::string::npos);

    const std::string js = sample_selftest::BuildRenderScript(rep);
    CHECK(js.find("Пройдено: 1") != std::string::npos);
}
