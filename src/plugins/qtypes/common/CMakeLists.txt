qt_add_library(qe_qtype_common STATIC
    common.h
    common.cpp
)
target_include_directories(qe_qtype_common PUBLIC "${CMAKE_SOURCE_DIR}/src")
target_link_libraries(qe_qtype_common PUBLIC qe_api)
