# ============================================================================
#  QuizEase —— 插件化练习平台
#  环境基线：CMake 4.4.2 + Visual Studio 18 2026 (MSVC x64) + Qt 6.8.4
#  分层：api（契约）/ core（共享数据层）/ plugins（插件）/ host（宿主）
# ============================================================================
cmake_minimum_required(VERSION 3.22)

project(QuizEase
    VERSION 1.0.0
    DESCRIPTION "插件化练习平台：PDF/Word/Excel 题目导入 + 六题型练习"
    LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# 多配置生成器（VS）下按配置分别固定输出目录，避免落到 bin/Debug、bin/Release
foreach(cfg DEBUG RELEASE RELWITHDEBINFO MINSIZEREL)
    string(TOUPPER "${cfg}" cfg_upper)
    set(CMAKE_RUNTIME_OUTPUT_DIRECTORY_${cfg_upper} "${CMAKE_BINARY_DIR}/bin")
    set(CMAKE_LIBRARY_OUTPUT_DIRECTORY_${cfg_upper} "${CMAKE_BINARY_DIR}/bin/plugins")
    set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY_${cfg_upper} "${CMAKE_BINARY_DIR}/lib")
endforeach()
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/plugins")
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib")

find_package(Qt6 6.8 REQUIRED COMPONENTS Core Gui Widgets Sql Network)
find_package(Qt6 6.8 QUIET COMPONENTS Test)

qt_standard_project_setup()

if(NOT Qt6Test_FOUND)
    message(STATUS "[QuizEase] 未找到 Qt6::Test，单元测试目标将被跳过")
endif()

# SQL / QSS 资源（挂到最终目标，避免静态库资源被链接器丢弃）
function(qe_add_resources target)
    qt_add_resources(${target} "qe_sql"
        PREFIX "/sql"
        BASE "${CMAKE_SOURCE_DIR}/sql"
        FILES
            "${CMAKE_SOURCE_DIR}/sql/schema.sql"
            "${CMAKE_SOURCE_DIR}/sql/seed.sql"
    )
    qt_add_resources(${target} "qe_style"
        PREFIX "/qt-ui"
        BASE "${CMAKE_SOURCE_DIR}/resources/qt-ui"
        FILES "${CMAKE_SOURCE_DIR}/resources/qt-ui/default.qss"
    )
endfunction()

add_subdirectory(src/api)
add_subdirectory(src/core)
add_subdirectory(src/plugins)
add_subdirectory(src/host)

# 安装规则：插件放到 exe 同级 plugins/ 目录
install(TARGETS QuizEase RUNTIME DESTINATION .)

if(Qt6Test_FOUND)
    enable_testing()
    add_subdirectory(tests)
endif()

message(STATUS "[QuizEase] 配置完成：Qt6 ${Qt6_VERSION} / 生成器 ${CMAKE_GENERATOR}")
