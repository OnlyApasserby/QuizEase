# 单元测试：每个测试必须声明 TIMEOUT（qt-msvc-cmake 超时纪律）
function(qe_add_test name timeout)
    add_executable(${name} ${name}.cpp)
    target_link_libraries(${name} PRIVATE qe_api qe_core Qt6::Test Qt6::Widgets)
    qe_add_resources(${name})
    target_compile_definitions(${name} PRIVATE
        QE_PLUGIN_DIR="${CMAKE_BINARY_DIR}/bin/plugins")
    add_test(NAME ${name} COMMAND ${name})
    set_tests_properties(${name} PROPERTIES TIMEOUT ${timeout})
endfunction()

qe_add_test(tst_grading 60)
qe_add_test(tst_database 60)
qe_add_test(tst_extractor 60)
