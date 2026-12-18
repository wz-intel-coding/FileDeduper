cmake_minimum_required(VERSION 3.20)

project(FileDeduper LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_executable(FileDeduper
    src/main.cpp
)

target_sources(FileDeduper PRIVATE
    src/file_scanner.cpp
    src/duplicate_finder.cpp
)

target_include_directories(FileDeduper PRIVATE
    include/dedicated
)

if(MSVC)
    target_compile_options(FileDeduper PRIVATE /utf-8)
endif()
