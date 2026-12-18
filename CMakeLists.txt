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
    target_link_libraries(bejeweled_view PUBLIC bejeweled_core PRIVATE user32 gdi32)

    # 其他模块完成后，显式构建该目标进行窗口联调。
    add_executable(bejeweled WIN32 EXCLUDE_FROM_ALL src/main.cpp)
    target_link_libraries(bejeweled PRIVATE bejeweled_view)
endif()

include(CTest)
if(BUILD_TESTING)
    add_executable(game_controller_tests tests/game_controller_tests.cpp)
    target_link_libraries(game_controller_tests PRIVATE bejeweled_core)
    add_test(NAME game_controller COMMAND game_controller_tests)
        add_executable(move_history_tests tests/move_history_tests.cpp)
    target_link_libraries(move_history_tests PRIVATE bejeweled_core)
    add_test(NAME move_history COMMAND move_history_tests)
endif()
