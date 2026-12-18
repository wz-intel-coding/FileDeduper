set(FILEDEDUPER_TEST_NAMES
    test_hash_calculator
    test_duplicate_finder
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
