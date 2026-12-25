qt_add_plugin(mineru_parser
    mineru_parser.h
    mineru_parser.cpp
)
target_link_libraries(mineru_parser PRIVATE qe_api Qt6::Network Qt6::CorePrivate)
