cmake_minimum_required(VERSION 3.20)
project(Bejeweled LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(MSVC)
    add_compile_options(/W4 /utf-8)
else()
    add_compile_options(-Wall -Wextra -Wpedantic)
endif()

add_library(bejeweled_core STATIC
    src/board_model.cpp
    src/match_engine.cpp
    src/game_controller.cpp
    src/move_history.cpp
)
target_include_directories(bejeweled_core PUBLIC include)

if(WIN32)
    add_library(bejeweled_view STATIC src/game_view.cpp)
    target_compile_definitions(bejeweled_view PUBLIC UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
    target_link_libraries(bejeweled_view PUBLIC bejeweled_core PRIVATE user32 gdi32 gdiplus uuid)

    add_executable(bejeweled WIN32 src/main.cpp)
    target_link_libraries(bejeweled PRIVATE bejeweled_view)

    # D 岗离线自测 / 演示驱动：使用 GameActions 替身，不需要真实窗口。
    add_executable(gameview_demo tools/gameview_demo.cpp tests/fake_game_actions.cpp)
    target_include_directories(gameview_demo PRIVATE tests)
    target_link_libraries(gameview_demo PRIVATE bejeweled_view shell32)
endif()

include(CTest)
if(BUILD_TESTING)
    add_executable(acceptance_tests tests/acceptance_tests.cpp)
    target_link_libraries(acceptance_tests PRIVATE bejeweled_core)
    add_test(NAME acceptance COMMAND acceptance_tests)

    # C 岗：游戏控制器单元测试
    add_executable(game_controller_tests tests/game_controller_tests.cpp)
    target_link_libraries(game_controller_tests PRIVATE bejeweled_core)
    add_test(NAME game_controller COMMAND game_controller_tests)

    # E 岗：游戏状态快照管理单元测试
    add_executable(move_history_tests tests/move_history_tests.cpp)
    target_link_libraries(move_history_tests PRIVATE bejeweled_core)
    add_test(NAME move_history COMMAND move_history_tests)

    # D 岗：GameView 自测与联调
    if(WIN32)
        add_test(NAME game_view_selftest COMMAND gameview_demo --selftest)
        add_test(NAME game_view_playtest COMMAND gameview_demo --playtest)

        # D 岗联调回归：真实控制器 + 真实匹配/补珠
        add_executable(game_view_integration_tests tests/game_view_integration_tests.cpp)
        target_link_libraries(game_view_integration_tests PRIVATE bejeweled_view)
        add_test(NAME game_view_integration COMMAND game_view_integration_tests)
    endif()
endif()
