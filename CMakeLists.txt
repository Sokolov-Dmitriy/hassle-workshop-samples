cmake_minimum_required(VERSION 3.20)
project(HassleWorkshopSamples LANGUAGES C CXX)

if(NOT WIN32 OR NOT MSVC OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
    message(FATAL_ERROR "Требуется MSVC x64 на Windows")
endif()

if(NOT DEFINED WS_SDK_DIR)
    set(WS_SDK_DIR "${CMAKE_CURRENT_SOURCE_DIR}/v1" CACHE PATH "Папка с rh_workshop_sdk.h")
endif()
if(NOT DEFINED WS_DEPS_DIR)
    set(WS_DEPS_DIR "${CMAKE_CURRENT_SOURCE_DIR}/.workshop-deps" CACHE PATH "Общий кэш зависимостей")
endif()
if(NOT DEFINED WS_DEPS_MANIFEST)
    set(WS_DEPS_MANIFEST "${CMAKE_CURRENT_SOURCE_DIR}/deps/deps.json" CACHE FILEPATH "Путь к deps.json")
endif()
if(NOT DEFINED WS_DEV_DIR)
    file(TO_CMAKE_PATH "$ENV{USERPROFILE}/Documents/Hassle Online/Workshop/dev" _DEFAULT_DEV_DIR)
    set(WS_DEV_DIR "${_DEFAULT_DEV_DIR}" CACHE PATH "Папка dev плагинов игры")
endif()

enable_testing()
include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/workshop_sample.cmake")

ws_add_sample_plugin("samples/01-chat-commands"      sample_01_chat_commands)
ws_add_sample_plugin("samples/02-hud-settings-prefs" sample_02_hud_prefs)
ws_add_sample_plugin("samples/03-interactive-notes"  sample_03_notes)
ws_add_sample_plugin("samples/04-notifications-lab"  sample_04_notifications)
ws_add_sample_plugin("samples/05-position-compass"   sample_05_compass)
ws_add_sample_plugin("samples/06-http-tasks"         sample_06_http_client)
ws_add_sample_plugin("samples/07-game-ui-bridge"     sample_07_game_bridge)
ws_add_sample_plugin("samples/08-author-ipc/hub"     sample_08_ipc_hub)
ws_add_sample_plugin("samples/08-author-ipc/client"  sample_08_ipc_client)
ws_add_sample_plugin("samples/09-api-selftest"       sample_09_selftest)

add_custom_target(deploy-dev
    DEPENDS
        sample_01_chat_commands_deploy
        sample_02_hud_prefs_deploy
        sample_03_notes_deploy
        sample_04_notifications_deploy
        sample_05_compass_deploy
        sample_06_http_client_deploy
        sample_07_game_bridge_deploy
        sample_08_ipc_hub_deploy
        sample_08_ipc_client_deploy
        sample_09_selftest_deploy
    COMMENT "Deploying all 10 sample plugins to ${WS_DEV_DIR}")
