set(FILEDEDUPER_TEST_NAMES
    test_hash_calculator
    test_duplicate_finder
    test_parallel_pipeline
    test_file_scanner
    test_result_repository
    test_command_line
    test_file_mover
)

foreach(test_name IN LISTS FILEDEDUPER_TEST_NAMES)
    add_executable(${test_name} ${test_name}.cpp)
    target_link_libraries(${test_name} PRIVATE FileDeduperCore)
    add_test(NAME ${test_name} COMMAND ${test_name})
endforeach()

# GUI 冒烟测试：离屏创建主窗口、执行一次真实扫描并校验结果与筛选
if(TARGET FileDeduperGui)
    add_executable(test_gui_smoke
        test_gui_smoke.cpp
        ../gui/main_window.cpp
        ../gui/main_window.h
        ../gui/scan_thread.cpp
        ../gui/scan_thread.h
        ../gui/move_thread.cpp
        ../gui/move_thread.h
    )
    set_target_properties(test_gui_smoke PROPERTIES AUTOMOC ON)
    target_include_directories(test_gui_smoke PRIVATE ../gui)
    target_link_libraries(test_gui_smoke PRIVATE FileDeduperCore Qt6::Widgets)
    add_test(NAME test_gui_smoke COMMAND test_gui_smoke)
    set_tests_properties(test_gui_smoke PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
endif()
