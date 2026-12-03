#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest/doctest.h"

#include "compass_logic.hpp"

TEST_CASE("Расчёт расстояния и сторон света")
{
    const sample_compass::Vec3 a{0.0f, 0.0f, 10.0f};
    const sample_compass::Vec3 north{0.0f, 100.0f, 10.0f};
    const sample_compass::Vec3 east{50.0f, 0.0f, 10.0f};
    const sample_compass::Vec3 sw{-10.0f, -10.0f, 10.0f};

    CHECK(sample_compass::Distance2D(a, north) == doctest::Approx(100.0));
    CHECK(std::string_view(sample_compass::CardinalDirection(a, north)) == "С");
    CHECK(std::string_view(sample_compass::CardinalDirection(a, east)) == "В");
    CHECK(std::string_view(sample_compass::CardinalDirection(a, sw)) == "ЮЗ");
}

TEST_CASE("Форматирование HUD через fmt")
{
    sample_compass::CompassState st;
    st.hasPos = true;
    st.pos = {120.5f, -45.2f, 14.0f};
    st.hasMark = true;
    st.mark = {120.5f, 54.8f, 14.0f};
    st.totalDistance = 234.6;
    st.intervalMs = 1500;
    st.minDistM = 3.0f;

    const std::string js = sample_compass::BuildUpdateScript(st);
    CHECK(js.find("120.5") != std::string::npos);
    CHECK(js.find("100.0 м (С)") != std::string::npos);
    CHECK(js.find("234.6 м") != std::string::npos);
}
