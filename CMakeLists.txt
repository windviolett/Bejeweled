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
endif()
