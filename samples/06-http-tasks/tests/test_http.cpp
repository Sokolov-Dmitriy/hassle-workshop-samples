#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest/doctest.h"

#include "http_logic.hpp"

TEST_CASE("Разбор JSON ответа httpbin.org через yyjson")
{
    const char* sampleGet =
        R"({"url":"https://httpbin.org/get","headers":{"X-Workshop-Sample":"06"}})";
    const std::string s1 = sample_http::SummarizeHttpBinJson(sampleGet);
    CHECK(s1.find("https://httpbin.org/get") != std::string::npos);
    CHECK(s1.find("X-Workshop-Sample=06") != std::string::npos);

    const char* samplePost =
        R"({"url":"https://httpbin.org/post","json":{"plugin":"sample.http-client"}})";
    const std::string s2 = sample_http::SummarizeHttpBinJson(samplePost);
    CHECK(s2.find("json.plugin=sample.http-client") != std::string::npos);

    CHECK(sample_http::SummarizeHttpBinJson("") == "пустой ответ");
    CHECK(std::string_view(sample_http::HttpErrorName(2)) == "WS_HTTP_ERR_TIMEOUT");
}
