cmake_minimum_required(VERSION 3.16)

project(ChessUCI VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS ON)

file(GLOB_RECURSE ENGINE_SOURCES
    CONFIGURE_DEPENDS
    "src/core/*.cpp"
    "src/debug/*.cpp"
    "src/engine/*.cpp"
)

add_executable(ChessUCI
    src/uci_main.cpp
    ${ENGINE_SOURCES}
)

target_include_directories(ChessUCI PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

if(MSVC)
    target_compile_options(ChessUCI PRIVATE /O2 /W4)
else()
    target_compile_options(ChessUCI PRIVATE -O3 -Wall -Wextra)
endif()