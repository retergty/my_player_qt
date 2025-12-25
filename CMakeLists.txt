cmake_minimum_required(VERSION 3.16)

project(my_player VERSION 0.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Qt6 REQUIRED COMPONENTS Quick)
find_package(Qt6 REQUIRED COMPONENTS Multimedia)
find_package(Qt6 REQUIRED COMPONENTS OpenGL)
find_package(Qt6 REQUIRED COMPONENTS Core)
find_package(Qt6 REQUIRED COMPONENTS Widgets)
find_package(Qt6 REQUIRED COMPONENTS OpenGLWidgets)
find_package(Eigen3 REQUIRED)
find_package(ALSA REQUIRED)

# 查找 FFmpeg 组件
find_package(PkgConfig REQUIRED)
pkg_check_modules(AVCODEC REQUIRED libavcodec)
pkg_check_modules(AVFORMAT REQUIRED libavformat)
pkg_check_modules(AVUTIL REQUIRED libavutil)
pkg_check_modules(AVFILTER REQUIRED libavfilter)
pkg_check_modules(SWSCALE REQUIRED libswscale)

# 包含头文件目录
include_directories(
    ${AVCODEC_INCLUDE_DIRS}
    ${AVFORMAT_INCLUDE_DIRS}
    ${AVUTIL_INCLUDE_DIRS}
    ${SWSCALE_INCLUDE_DIRS}
    ${AVFILTER_INCLUDE_DIRS}
)

qt_standard_project_setup(REQUIRES 6.8)

qt_add_executable(appmy_player
    main.cpp
)

qt_add_qml_module(appmy_player
    URI my_player
    QML_FILES
        Main.qml
        SOURCES Demuxer.h Demuxer.cpp
        SOURCES SpscQueue.h
        SOURCES FFmpegWarper.h
        SOURCES MyPlayer.h MyPlayer.cpp
        SOURCES helper_function.h
        SOURCES Config.h
        SOURCES AudioDecoder.h AudioDecoder.cpp
        SOURCES Types.h
        SOURCES AudioOutput.h AudioOutput.cpp
        SOURCES VideoDecoder.h VideoDecoder.cpp
        SOURCES
        SOURCES
        SOURCES VideoSync.h VideoSync.cpp
        SOURCES VideoWidget.h VideoWidget.cpp
        SOURCES VideoWidgetNV12.h VideoWidgetNV12.cpp
        SOURCES KalmanClock1D.h KalmanClock1D.cpp
        SOURCES KalmanClock2D.h KalmanClock2D.cpp
        SOURCES AudioOutputALSA.h AudioOutputALSA.cpp
        SOURCES
)

# Qt for iOS sets MACOSX_BUNDLE_GUI_IDENTIFIER automatically since Qt 6.1.
# If you are developing for iOS or macOS you should consider setting an
# explicit, fixed bundle identifier manually though.
set_target_properties(appmy_player PROPERTIES
#    MACOSX_BUNDLE_GUI_IDENTIFIER com.example.appmy_player
    MACOSX_BUNDLE_BUNDLE_VERSION ${PROJECT_VERSION}
    MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR}
    MACOSX_BUNDLE TRUE
    WIN32_EXECUTABLE TRUE
)

target_link_libraries(appmy_player
    PRIVATE Qt6::Quick
    Qt6::Multimedia
    Qt6::OpenGL
    Qt6::Core
    Qt6::Widgets
    Qt6::OpenGLWidgets
    ${AVCODEC_LIBRARIES}
    ${AVFORMAT_LIBRARIES}
    ${AVUTIL_LIBRARIES}
    ${SWSCALE_LIBRARIES}
    ${AVFILTER_LIBRARIES}
    Eigen3::Eigen
    ALSA::ALSA
)

include(GNUInstallDirs)
install(TARGETS appmy_player
    BUNDLE DESTINATION .
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)
