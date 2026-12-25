qt_add_plugin(question_extractor
    question_extractor.h
    question_extractor.cpp
)
target_link_libraries(question_extractor PRIVATE qe_api)
