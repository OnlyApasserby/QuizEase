# 共享数据层：宿主与测试使用，插件不依赖本层
qt_add_library(qe_core STATIC
    Database.h
    Database.cpp
    AppConfig.h
    AppConfig.cpp
    QuestionDao.h
    QuestionDao.cpp
    PaperTemplates.h
    PaperTemplates.cpp
    QuestionLink.h
    QuestionLink.cpp
)
target_include_directories(qe_core PUBLIC "${CMAKE_SOURCE_DIR}/src")
target_link_libraries(qe_core PUBLIC qe_api Qt6::Sql)
