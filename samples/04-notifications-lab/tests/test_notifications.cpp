#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest/doctest.h"

#include "notif_logic.hpp"

TEST_CASE("Проверка лимитов байт полей уведомлений")
{
    CHECK(std::string_view(sample_notif::kTagCompact).size() <= sample_notif::kMaxTagBytes);
    CHECK(std::string_view(sample_notif::kTagLarge).size() <= sample_notif::kMaxTagBytes);
    CHECK(std::string_view(sample_notif::kTagProgress).size() <= sample_notif::kMaxTagBytes);

    CHECK(std::string_view("Расширенная карточка").size() <= sample_notif::kMaxTitleBytes);
    CHECK(std::string_view("ПРОГРЕСС").size() <= sample_notif::kMaxBadgeBytes);
    CHECK(sample_notif::ValidateFactsLimits("Сервер: 20\nРежим: Тест\nСтатус: ОК"));
    CHECK_FALSE(sample_notif::ValidateFactsLimits("1\n2\n3\n4"));
}

TEST_CASE("Тексты шагов и HTML без запрещённых тегов")
{
    CHECK(sample_notif::CompactText(3).find("№3") != std::string::npos);
    CHECK(sample_notif::ProgressText(100).find("завершена") != std::string::npos);
    const std::string html = sample_notif::PageHtml();
    CHECK(html.find("<button") == std::string::npos);
    CHECK(html.find("gap:") == std::string::npos);
}
