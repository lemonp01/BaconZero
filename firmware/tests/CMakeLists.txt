add_executable(bzero_stage1_tests test_stage1.c)
target_link_libraries(bzero_stage1_tests PRIVATE baconzero_firmware)

add_test(NAME bzero_stage1_tests COMMAND bzero_stage1_tests)

find_package(Python3 QUIET COMPONENTS Interpreter)
if(Python3_Interpreter_FOUND)
    add_test(
        NAME bzero_uf2pack_tests
        COMMAND ${Python3_EXECUTABLE} ${PROJECT_SOURCE_DIR}/tools/test_uf2pack.py
    )
    set_tests_properties(bzero_uf2pack_tests PROPERTIES
        ENVIRONMENT "PYTHONPATH=${PROJECT_SOURCE_DIR}/tools"
    )
endif()
