#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest/doctest.h"

#include "notes_logic.hpp"

TEST_CASE("Сериализация и разбор заметок через nlohmann_json")
{
    const std::vector<sample_notes::NoteItem> items = {
        {"Важно", "Проверить рынок в 20:00"},
        {"Сделка", "Купить кейс до 1.2кк"},
    };
    const std::string dumped = sample_notes::SerializeNotesJson(items);
    const auto parsed = sample_notes::ParseNotesJson(dumped);
    REQUIRE(parsed.size() == 2);
    CHECK(parsed[0].tag == "Важно");
    CHECK(parsed[0].text == "Проверить рынок в 20:00");
    CHECK(parsed[1].tag == "Сделка");
    CHECK(parsed[1].text == "Купить кейс до 1.2кк");
}

TEST_CASE("Защита от некорректного JSON и длинных строк")
{
    CHECK(sample_notes::ParseNotesJson("{broken").empty());
    CHECK(sample_notes::SanitizeTag("Неизвестно") == "Обычная");

    const std::string html = sample_notes::NotesPageHtml();
    CHECK(html.find("<button") == std::string::npos);
    CHECK(html.find("<select") == std::string::npos);
    CHECK(html.find("font-family:'Hassle Open Sans',sans-serif") != std::string::npos);
    CHECK(html.find("data-ws-action=\"add\"") != std::string::npos);
    CHECK(html.find("data-ws-action=\"tag\"") != std::string::npos);

    const std::string js = sample_notes::BuildRenderScript({}, "черновик", "Важно", "ОК");
    CHECK(js.find("черновик") != std::string::npos);
}
