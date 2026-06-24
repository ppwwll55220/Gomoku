cmake_minimum_required(VERSION 3.16)
project(Gomoku LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

# ── Common source files ──────────────────────────────────
set(GOMOKU_SOURCES
    main.cpp
    mainwindow.cpp mainwindow.h
    boardwidget.cpp boardwidget.h
    game.cpp game.h
    ai.cpp ai.h
    stats.cpp stats.h
    soundmanager.cpp soundmanager.h
    resources.qrc
)

# ── Qt6 dependency ──────────────────────────────────────
find_package(Qt6 REQUIRED COMPONENTS Widgets Multimedia Concurrent)

# ── Platform-specific executable setup ───────────────────
if(ANDROID)
    qt_add_executable(Gomoku MANUAL_FINALIZATION
        ${GOMOKU_SOURCES}
    )

    set_target_properties(Gomoku PROPERTIES
        QT_ANDROID_PACKAGE_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/android"
        QT_ANDROID_MIN_SDK_VERSION 24
        QT_ANDROID_TARGET_SDK_VERSION 34
        QT_ANDROID_APP_NAME "Gomoku"
        QT_ANDROID_PACKAGE_NAME "com.example.gomoku"
        QT_ANDROID_VERSION_CODE 1
        QT_ANDROID_VERSION_NAME "1.0.0"
    )

    target_link_libraries(Gomoku
        PRIVATE
        Qt6::Widgets
        Qt6::Multimedia
        Qt6::Concurrent
    )

    qt_finalize_executable(Gomoku)

elseif(WIN32)
    # 针对 Windows 平台，增加 WIN32 参数来隐藏后台控制台黑框
    qt_add_executable(Gomoku WIN32 ${GOMOKU_SOURCES})

    target_link_libraries(Gomoku
        PRIVATE
        Qt6::Widgets
        Qt6::Multimedia
        Qt6::Concurrent
    )

else()
    # Linux / macOS desktop
    qt_add_executable(Gomoku ${GOMOKU_SOURCES})

    target_link_libraries(Gomoku
        PRIVATE
        Qt6::Widgets
        Qt6::Multimedia
        Qt6::Concurrent
    )
endif()
