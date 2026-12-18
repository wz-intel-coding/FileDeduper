cmake_minimum_required(VERSION 3.20)

project(FileDeduper LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# 核心逻辑编成静态库：扫描、查重、哈希、命令行、报告、结果存取
add_library(FileDeduperCore STATIC
    src/file_scanner.cpp
    src/thread_pool.cpp
    src/duplicate_finder.cpp
    src/fast_hash64.cpp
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

# 可选图形界面：仅使用 Qt6 开源许可模块（Widgets/Core/Gui，LGPLv3 动态链接），不使用任何商业模块
option(FILEDEDUPER_BUILD_GUI "Build the Qt6 Widgets GUI" ON)
if(FILEDEDUPER_BUILD_GUI)
    find_package(Qt6 QUIET COMPONENTS Widgets)
    if(Qt6_FOUND)
        add_executable(FileDeduperGui WIN32
            gui/main.cpp
            gui/main_window.cpp
            gui/main_window.h
            gui/scan_thread.cpp
            gui/scan_thread.h
            gui/move_thread.cpp
            gui/move_thread.h
        )
        set_target_properties(FileDeduperGui PROPERTIES AUTOMOC ON)
        target_include_directories(FileDeduperGui PRIVATE gui)
        target_link_libraries(FileDeduperGui PRIVATE FileDeduperCore Qt6::Widgets)
    else()
        message(STATUS "未找到 Qt6 Widgets，跳过 FileDeduperGui；如需 GUI 请配置 -DCMAKE_PREFIX_PATH=<Qt6 msvc 目录>")
    endif()
endif()

# 单元测试：ctest --test-dir build -C Debug --output-on-failure
include(CTest)
if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
