add_subdirectory(common)

# 每个题型一个独立插件目标（MODULE = Qt 插件动态库，输出到 bin/plugins）
function(qe_add_qtype_plugin name)
    qt_add_plugin(${name}
        ${name}/${name}.cpp
    )
    target_link_libraries(${name} PRIVATE qe_api qe_qtype_common)
endfunction()

qe_add_qtype_plugin(single)
qe_add_qtype_plugin(multiple)
qe_add_qtype_plugin(judge)
qe_add_qtype_plugin(fillblank)
qe_add_qtype_plugin(shortanswer)
qe_add_qtype_plugin(proof)
