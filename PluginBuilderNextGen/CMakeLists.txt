
cmake_minimum_required(VERSION 3.21.1)

option(LINK_INSIGHT "Link Qt Insight Tracker library" ON)
#
# Composants Qt Design Studio (Dependencies/Components/) : desactives par
# defaut.
#
# L application n en importe aucun. Les construire genere des cibles aux noms
# tres longs -- par exemple
# QuickUltraLiteStudioComponentsplugin_QtQuickUltralite_Studio_ComponentsPlugin
# -- dont le fichier .moc atteint 263 caracteres des que le dossier de build
# est dans une arborescence un peu profonde. Windows plafonnant a 260, moc ne
# peut pas creer le fichier et la compilation echoue sur
# ".moc: No such file or directory", une erreur qui ressemble a un probleme de
# code sans en etre un.
#
# Les remettre a ON si un composant QDS est reellement utilise dans le QML.
option(BUILD_QDS_COMPONENTS "Build design studio components" OFF)
option(BUILD_PB_TESTS "Build Plugin Builder unit tests" ON)

project(PluginBuilderNextGenApp LANGUAGES CXX)

# Version de l application.
#
# Volontairement une variable simple, et NON le mot-cle VERSION de project() :
# qt_add_qml_module utilise ${PROJECT_VERSION} comme version par defaut des
# modules QML. Renseigner project(VERSION 0.3.0) faisait donc passer tous les
# modules -- y compris ceux de Qt Design Studio dans Dependencies/ -- en
# version 0.3, et les imports attendant la 1.0 echouaient au demarrage avec
# "StudioApplication is not a type".
set(PB_VERSION "0.3.0")

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}" "${CMAKE_CURRENT_SOURCE_DIR}/cmake")

set(CMAKE_AUTOMOC ON)
set(CMAKE_INCLUDE_CURRENT_DIR ON)
set(QT_QML_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/qml)
set(QML_IMPORT_PATH ${QT_QML_OUTPUT_DIRECTORY}
    CACHE STRING "Import paths for Qt Creator's code model"
    FORCE
)

find_package(Qt6 6.8 REQUIRED COMPONENTS Core Gui Widgets Qml Quick QuickTimeline ShaderTools Network LinguistTools)
qt_standard_project_setup()


# Business logic lives in its own Qt-Core-only static library so that the
# unit tests can link it without dragging in QML or Widgets.
add_subdirectory(App/core)

qt_add_executable(${CMAKE_PROJECT_NAME}
    App/buildjob.h App/buildjob.cpp
    App/buildjobmodel.h App/buildjobmodel.cpp
    App/buildqueue.h App/buildqueue.cpp
    App/jobstorage.h App/jobstorage.cpp
    App/logmodel.h App/logmodel.cpp
    App/settingsmanager.h App/settingsmanager.cpp
    App/unrealinstallmodel.h App/unrealinstallmodel.cpp
    App/updatechecker.h App/updatechecker.cpp
    App/diagnosticmodel.h App/diagnosticmodel.cpp)
qt_add_resources(${CMAKE_PROJECT_NAME} "configuration"
    PREFIX "/"
    FILES
        qtquickcontrols2.conf)

# qds.cmake est genere par Qt Design Studio et lie QtQuickDesignerComponents
# sans condition. Plutot que de modifier un fichier regenere par l outil, on
# fournit une cible vide quand les composants ne sont pas construits : le lien
# reste valide et la modification survit a une regeneration par QDS.
if (NOT BUILD_QDS_COMPONENTS AND NOT TARGET QtQuickDesignerComponents)
    add_library(QtQuickDesignerComponents INTERFACE)
endif()

include(qds)

if (BUILD_QDS_COMPONENTS)
    include(qmlcomponents OPTIONAL)
endif()

if (LINK_INSIGHT)
    include(insight OPTIONAL)
endif ()

# ── QApi ──────────────────────────────────────────────────────────────────
# Bibliotheque maison de requetes HTTP, integree en submodule (libs/QApi).
# Elle est declaree ici plutot que via add_subdirectory(libs/QApi) : le
# CMakeLists de QApi enregistre aussi sa propre suite de tests, qui interroge
# de vrais points d acces reseau. La tirer telle quelle rendrait notre ctest
# dependant d une connexion. On compile donc ses sources en statique, ce qui
# evite en prime une DLL a livrer.
# Un clone sans --recurse-submodules laisse libs/QApi vide, et CMake echouait
# alors sur un "Cannot find source file" peu parlant. Mieux vaut dire quoi
# faire.
if (NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../libs/QApi/qapi.h")
    message(FATAL_ERROR
        "The QApi submodule is missing.
"
        "Run:  git submodule update --init
"
        "or clone with:  git clone --recurse-submodules <url>")
endif()

qt_add_library(QApi STATIC
    ${CMAKE_CURRENT_SOURCE_DIR}/../libs/QApi/QApi_global.h
    ${CMAKE_CURRENT_SOURCE_DIR}/../libs/QApi/qapi.h
    ${CMAKE_CURRENT_SOURCE_DIR}/../libs/QApi/qapi.cpp
)
target_include_directories(QApi PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/../libs/QApi)
target_link_libraries(QApi PUBLIC
    Qt${QT_VERSION_MAJOR}::Core
    Qt${QT_VERSION_MAJOR}::Network
)
# En statique, les deux cotes doivent voir la meme macro d export : sans cela
# QAPI_EXPORT vaudrait dllimport chez le consommateur et le lien echouerait.
target_compile_definitions(QApi PUBLIC QAPI_LIBRARY)

target_link_libraries(${CMAKE_PROJECT_NAME} PRIVATE PbCore QApi)

# La version du projet est lue a l execution par UpdateChecker.
target_compile_definitions(${CMAKE_PROJECT_NAME} PRIVATE
    PB_APP_VERSION="${PB_VERSION}")

# ── Traductions ───────────────────────────────────────────────────────────
# L interface est ecrite en anglais : l outil s adresse a la communaute FAB.
# Le francais est fourni en traduction, sur le meme modele que les README
# bilingues des autres projets Mecanes.
#
# qt_add_translations compile les .ts en .qm et les embarque dans les
# ressources ; `cmake --build . --target update_translations` rafraichit les
# .ts depuis les sources.
qt_add_translations(${CMAKE_PROJECT_NAME}
    TS_FILES i18n/PluginBuilderNextGen_fr_FR.ts
    LUPDATE_OPTIONS -no-obsolete
)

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
