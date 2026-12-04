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

add_library(bejeweled_demo_fixture STATIC src/demo.cpp)
target_link_libraries(bejeweled_demo_fixture PUBLIC bejeweled_core)

add_executable(bejeweled_demo src/demo_main.cpp)
target_link_libraries(bejeweled_demo PRIVATE bejeweled_demo_fixture)

if(WIN32)
    add_library(bejeweled_view STATIC src/game_view.cpp)
    target_compile_definitions(bejeweled_view PUBLIC UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
    target_link_libraries(bejeweled_view PUBLIC bejeweled_core PRIVATE user32 gdi32)

    add_executable(bejeweled WIN32 src/windows_main.cpp)
    target_link_libraries(bejeweled PRIVATE bejeweled_demo_fixture bejeweled_view)
    if(MINGW)
        target_link_options(bejeweled PRIVATE -municode)
    endif()
endif()

include(CTest)
if(BUILD_TESTING)
    function(add_game_test name)
        add_executable(${name} tests/${name}.cpp)
        target_link_libraries(${name} PRIVATE ${ARGN})
        add_test(NAME ${name} COMMAND ${name})
    endfunction()

    add_test(NAME demo_smoke COMMAND bejeweled_demo)
    add_game_test(test_board_model bejeweled_core)
    add_game_test(test_game_controller bejeweled_core)
    add_game_test(test_move_history bejeweled_core)
    add_game_test(test_demo bejeweled_demo_fixture)
    if(WIN32)
        add_game_test(test_game_view bejeweled_demo_fixture bejeweled_view)
    endif()
endif()
