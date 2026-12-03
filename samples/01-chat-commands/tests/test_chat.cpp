#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest/doctest.h"

#include "chat_logic.hpp"

TEST_CASE("Поиск ключевых слов и защита от зацикливания на собственных сообщениях")
{
    std::string reason;
    CHECK_FALSE(sample_chat::MatchInterestingLine("[Чат-пример] Найдено (упоминание ника)", "Dmitriy", reason));
    CHECK_FALSE(sample_chat::MatchInterestingLine("", "Dmitriy", reason));

    CHECK(sample_chat::MatchInterestingLine("[Объявление] Продам дом в Арзамасе", "Dmitriy", reason));
    CHECK(reason == "объявление о продаже");

    CHECK(sample_chat::MatchInterestingLine("Игрок dmitriy_test зашёл на сервер", "Dmitriy", reason));
    CHECK(reason == "упоминание ника");

    CHECK(sample_chat::MatchInterestingLine("куплю бизнес срочно", "", reason));
    CHECK(reason == "объявление о покупке");
}

TEST_CASE("Форматирование сводки сессии")
{
    const std::string text = sample_chat::FormatSessionLine("Ivan_Ivanov", 20, 42, 3, true, 3);
    CHECK(text.find("Ivan_Ivanov") != std::string::npos);
    CHECK(text.find("Сервер: 20") != std::string::npos);
    CHECK(text.find("Строк чата: 42") != std::string::npos);
    CHECK(text.find("совпадений: 3") != std::string::npos);
    CHECK(text.find("Прослушка: вкл") != std::string::npos);
}
