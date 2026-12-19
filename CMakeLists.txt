cmake_minimum_required(VERSION 3.20)

project(FileDeduper VERSION 2.0.0 LANGUAGES CXX)

if(WIN32)
    enable_language(RC)
endif()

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

target_compile_definitions(FileDeduperCore PUBLIC
    FILEDEDUPER_VERSION="${PROJECT_VERSION}"
)

if(MSVC)
    target_compile_options(FileDeduperCore PUBLIC /utf-8 /W4)
endif()

add_executable(FileDeduper
    src/main.cpp
)
if(WIN32)
    target_sources(FileDeduper PRIVATE resources/cli.rc)
endif()

target_link_libraries(FileDeduper PRIVATE FileDeduperCore)
if(MSVC AND WIN32)
    # 清单已通过 resources/*.rc 以 RT_MANIFEST 资源嵌入，关闭链接器自动生成
    target_link_options(FileDeduper PRIVATE /MANIFEST:NO)
endif()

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
        if(WIN32)
            target_sources(FileDeduperGui PRIVATE resources/app.rc)
        endif()
        target_link_libraries(FileDeduperGui PRIVATE FileDeduperCore Qt6::Widgets)
        if(MSVC AND WIN32)
            target_link_options(FileDeduperGui PRIVATE /MANIFEST:NO)
        endif()
    else()
        message(STATUS "未找到 Qt6 Widgets，跳过 FileDeduperGui；如需 GUI 请配置 -DCMAKE_PREFIX_PATH=<Qt6 msvc 目录>")
    endif()
endif()

# 单元测试（仅当本地存在 tests/ 开发目录时接入；公开仓库只保留纯净源码）
include(CTest)
if(BUILD_TESTING AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/tests/CMakeLists.txt")
    add_subdirectory(tests)
endif()
