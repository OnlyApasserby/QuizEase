qt_add_executable(QuizEase WIN32
    main.cpp
    PluginManager.h
    PluginManager.cpp
    MainWindow.h
    MainWindow.cpp
    ImportDialog.h
    ImportDialog.cpp
    StatisticsDialog.h
    StatisticsDialog.cpp
    BankManagerDialog.h
    BankManagerDialog.cpp
    PaperDialog.h
    PaperDialog.cpp
    WrongBookDialog.h
    WrongBookDialog.cpp
    BrowserLauncher.h
    BrowserLauncher.cpp
)
target_link_libraries(QuizEase PRIVATE qe_api qe_core Qt6::Widgets)
target_compile_definitions(QuizEase PRIVATE QUIZEASE_VERSION="${PROJECT_VERSION}")
qe_add_resources(QuizEase)
