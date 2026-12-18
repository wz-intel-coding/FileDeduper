cmake_minimum_required(VERSION 3.20)

project(FileDeduper LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# 核心逻辑编成静态库：扫描、查重、哈希、命令行、报告、结果存取
add_library(FileDeduperCore STATIC
    src/file_scanner.cpp
    src/duplicate_finder.cpp
    src/hash_calculator.cpp
    src/file_mover.cpp
    src/command_line.cpp
    src/reporter.cpp
    src/result_repository.cpp
)

target_include_directories(FileDeduperCore PUBLIC
    include/dedicated
)

if(MSVC)
    target_compile_options(FileDeduperCore PUBLIC /utf-8 /W4)
endif()

add_executable(FileDeduper
    src/main.cpp
)

target_link_libraries(FileDeduper PRIVATE FileDeduperCore)

# 单元测试：ctest --test-dir build -C Debug --output-on-failure
include(CTest)
if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
