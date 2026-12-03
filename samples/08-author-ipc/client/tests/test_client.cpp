#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest/doctest.h"

#include "client_logic.hpp"

TEST_CASE("Разбор shared_state.json клиентом")
{
    const std::string ok = sample_ipc_client::SummarizeSharedFile(
        R"({"sender":"sample.ipc-hub","seq":7,"status":"Активно"})");
    CHECK(ok.find("sample.ipc-hub") != std::string::npos);
    CHECK(ok.find("seq=7") != std::string::npos);
    CHECK(ok.find("Активно") != std::string::npos);

    CHECK(sample_ipc_client::SummarizeSharedFile("").find("пуст") != std::string::npos);
    CHECK(sample_ipc_client::SummarizeSharedFile("{bad").find("некорректный") != std::string::npos);
}
