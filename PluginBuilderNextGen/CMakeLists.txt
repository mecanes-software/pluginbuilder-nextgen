
cmake_minimum_required(VERSION 3.21.1)

option(LINK_INSIGHT "Link Qt Insight Tracker library" ON)
option(BUILD_QDS_COMPONENTS "Build design studio components" ON)
option(BUILD_PB_TESTS "Build Plugin Builder unit tests" ON)

project(PluginBuilderNextGenApp LANGUAGES CXX)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}" "${CMAKE_CURRENT_SOURCE_DIR}/cmake")

set(CMAKE_AUTOMOC ON)
set(CMAKE_INCLUDE_CURRENT_DIR ON)
set(QT_QML_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/qml)
set(QML_IMPORT_PATH ${QT_QML_OUTPUT_DIRECTORY}
    CACHE STRING "Import paths for Qt Creator's code model"
    FORCE
)

find_package(Qt6 6.8 REQUIRED COMPONENTS Core Gui Widgets Qml Quick QuickTimeline ShaderTools)
qt_standard_project_setup()


# Business logic lives in its own Qt-Core-only static library so that the
# unit tests can link it without dragging in QML or Widgets.
add_subdirectory(App/core)

qt_add_executable(${CMAKE_PROJECT_NAME}
    App/buildjob.h App/buildjob.cpp
    App/buildjobmodel.h App/buildjobmodel.cpp
    App/buildqueue.h App/buildqueue.cpp
    App/buildrunner.h App/buildrunner.cpp
    App/jobstorage.h App/jobstorage.cpp
    App/logmodel.h App/logmodel.cpp
    App/settingsmanager.h App/settingsmanager.cpp
    App/ziphelper.h App/ziphelper.cpp)
qt_add_resources(${CMAKE_PROJECT_NAME} "configuration"
    PREFIX "/"
    FILES
        qtquickcontrols2.conf)

include(qds)

if (BUILD_QDS_COMPONENTS)
    include(qmlcomponents OPTIONAL)
endif()

if (LINK_INSIGHT)
    include(insight OPTIONAL)
endif ()

target_link_libraries(${CMAKE_PROJECT_NAME} PRIVATE PbCore)

if (BUILD_PB_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()

include(GNUInstallDirs)
install(TARGETS ${CMAKE_PROJECT_NAME}
  BUNDLE DESTINATION .
  LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
  RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)
