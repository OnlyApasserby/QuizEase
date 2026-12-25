qt_add_executable(QuizEase WIN32
    main.cpp
    PluginManager.h
    PluginManager.cpp
    MainWindow.h
    MainWindow.cpp
    ImportDialog.h
    ImportDialog.cpp
)
target_link_libraries(QuizEase PRIVATE qe_api qe_core Qt6::Widgets)
qe_add_resources(QuizEase)
