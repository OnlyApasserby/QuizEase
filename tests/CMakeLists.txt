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
qe_add_test(tst_link 60)

# 实际链路集成测试（手动运行，不注册到 CTest，避免依赖网络与配额）
qt_add_executable(e2e_mineru e2e_mineru.cpp)
target_link_libraries(e2e_mineru PRIVATE qe_api Qt6::Core)
target_compile_definitions(e2e_mineru PRIVATE
    QE_PLUGIN_DIR="${CMAKE_BINARY_DIR}/bin/plugins")
