cmake_minimum_required(VERSION 3.21)
project(WindyPics VERSION 1.0.0 LANGUAGES CXX)

# ── C++ 标准 ──────────────────────────────────────────
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# ── VSCode IntelliSense：始终导出编译命令数据库 ────────
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# ── Qt 自动处理 ───────────────────────────────────────
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

# ── 查找 Qt6 ──────────────────────────────────────────
# 如果 CMAKE_PREFIX_PATH 未设置，尝试默认安装位置
if(NOT DEFINED CMAKE_PREFIX_PATH)
    set(CMAKE_PREFIX_PATH "C:/Qt/6.8.3/mingw_64")
endif()

find_package(Qt6 6.8 REQUIRED COMPONENTS Core Gui Widgets Concurrent)

# ── 源文件 ────────────────────────────────────────────
set(SOURCES
    main.cpp
    MainWindow.cpp
    ThumbnailGrid.cpp
    ImageViewer.cpp
    FolderTree.cpp
    SlideshowManager.cpp
    ExifPanel.cpp
    ThemeManager.cpp
    Worker.cpp
    LogManager.cpp
    LogPanel.cpp
    SettingsDialog.cpp
    Utils/ImageUtils.cpp
)

set(HEADERS
    MainWindow.h
    ThumbnailGrid.h
    ImageViewer.h
    FolderTree.h
    SlideshowManager.h
    ExifPanel.h
    ThemeManager.h
    Worker.h
    LogManager.h
    LogPanel.h
    SettingsDialog.h
    Utils/ImageUtils.h
)

set(RESOURCES
    resources/windy.qrc
)

# ── 可执行文件 ────────────────────────────────────────
qt_add_executable(${PROJECT_NAME}
    ${SOURCES}
    ${HEADERS}
    ${RESOURCES}
)

# ── 链接 Qt 库 ────────────────────────────────────────
target_link_libraries(${PROJECT_NAME} PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Widgets
    Qt6::Concurrent
)

# ── 包含路径 ──────────────────────────────────────────
target_include_directories(${PROJECT_NAME} PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/Utils
)

# ── Windows 特定 ──────────────────────────────────────
if(WIN32)
    set_target_properties(${PROJECT_NAME} PROPERTIES
        WIN32_EXECUTABLE TRUE
    )
    # 高 DPI 感知（Qt6 默认启用，此处显式声明）
    target_compile_definitions(${PROJECT_NAME} PRIVATE
        QT_DISABLE_DEPRECATED_BEFORE=0x060000
    )

    # 嵌入 .ico 到 exe（使文件资源管理器显示图标）
    target_sources(${PROJECT_NAME} PRIVATE resources/windy.rc)
endif()

# ── 编译选项 ──────────────────────────────────────────
target_compile_options(${PROJECT_NAME} PRIVATE
    $<$<CXX_COMPILER_ID:MSVC>:/utf-8 /W4>
    $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-Wall -Wextra -Wpedantic>
)

# ── 复制 Qt DLL 到构建目录 (Windows) ──────────────────
if(WIN32)
    # 使用 windeployqt 自动部署
    # 用户可在构建后手动运行或通过以下命令
    add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E echo "Run windeployqt manually:"
        COMMAND ${CMAKE_COMMAND} -E echo "  windeployqt ${CMAKE_BINARY_DIR}/\$<CONFIG>/${PROJECT_NAME}.exe"
    )
endif()

message(STATUS "WindyPics v${PROJECT_VERSION} - CMake configured successfully")
message(STATUS "  Qt version: ${Qt6_VERSION}")
message(STATUS "  Build type: ${CMAKE_BUILD_TYPE}")
message(STATUS "  C++ Standard: ${CMAKE_CXX_STANDARD}")
