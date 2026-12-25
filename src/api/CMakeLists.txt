# 契约层：插件与宿主唯一共享的依赖
qt_add_library(qe_api STATIC
    qe_types.h
    qe_types.cpp
    iplugin.h
    ianswerwidget.h
    idocumentparser.h
    iextractor.h
)
target_include_directories(qe_api PUBLIC "${CMAKE_SOURCE_DIR}/src")
target_link_libraries(qe_api PUBLIC Qt6::Core Qt6::Gui Qt6::Widgets)
