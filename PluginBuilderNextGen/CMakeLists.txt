
cmake_minimum_required(VERSION 3.21.1)

# EN: Optional Qt Insight (usage analytics) link switch, consumed below by
# FR: Interrupteur optionnel de liaison Qt Insight (analytics d'usage), utilise
# FR: plus bas par include(insight OPTIONAL).
option(LINK_INSIGHT "Link Qt Insight Tracker library" ON)
# EN: Qt Design Studio components (Dependencies/Components/): disabled by default.
# EN:
# EN: The application imports none of them. Building them creates targets with
# EN: very long names -- for example
# EN: QuickUltraLiteStudioComponentsplugin_QtQuickUltralite_Studio_ComponentsPlugin
# EN: -- whose .moc file reaches 263 characters as soon as the build folder sits
# EN: in a slightly deep tree. Windows caps paths at 260, so moc cannot create
# EN: the file and the build fails on ".moc: No such file or directory", an
# EN: error that looks like a code problem without being one.
# EN:
# EN: Turn them back ON if a QDS component is really used in the QML.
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
# EN: Builds the 11 unit-test suites from tests/ and calls enable_testing().
# EN: This is the switch that keeps the PbCore backend covered without QML.
# FR: Construit les 11 suites de tests unitaires de tests/ et appelle
# FR: enable_testing(). C'est l'interrupteur qui garde le backend PbCore couvert
# FR: sans QML.
option(BUILD_PB_TESTS "Build Plugin Builder unit tests" ON)

project(PluginBuilderNextGenApp LANGUAGES CXX)

# EN: Application version.
# EN:
# EN: Deliberately a plain variable, NOT project()'s VERSION keyword:
# EN: qt_add_qml_module uses ${PROJECT_VERSION} as the default version of QML
# EN: modules. Setting project(VERSION 0.3.0) therefore pushed every module --
# EN: including the Qt Design Studio ones under Dependencies/ -- to version 0.3,
# EN: and imports expecting 1.0 failed at startup with
# EN: "StudioApplication is not a type".
# FR: Version de l application.
#
# Volontairement une variable simple, et NON le mot-cle VERSION de project() :
# qt_add_qml_module utilise ${PROJECT_VERSION} comme version par defaut des
# modules QML. Renseigner project(VERSION 0.3.0) faisait donc passer tous les
# modules -- y compris ceux de Qt Design Studio dans Dependencies/ -- en
# version 0.3, et les imports attendant la 1.0 echouaient au demarrage avec
# "StudioApplication is not a type".
set(PB_VERSION "0.3.0")

# EN: Build setup: make qds.cmake and cmake/insight.cmake findable, run AUTOMOC,
# EN: and place generated QML modules under <build>/qml. QML_IMPORT_PATH is a
# EN: cache entry used only by Qt Creator's code model.
# FR: Reglage du build : rend qds.cmake et cmake/insight.cmake trouvables,
# FR: active AUTOMOC et place les modules QML generes sous <build>/qml.
# FR: QML_IMPORT_PATH est une entree de cache utilisee seulement par le modele
# FR: de code de Qt Creator.
list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}" "${CMAKE_CURRENT_SOURCE_DIR}/cmake")

set(CMAKE_AUTOMOC ON)
set(CMAKE_INCLUDE_CURRENT_DIR ON)
set(QT_QML_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/qml)
set(QML_IMPORT_PATH ${QT_QML_OUTPUT_DIRECTORY}
    CACHE STRING "Import paths for Qt Creator's code model"
    FORCE
)

# EN: Qt 6.8 baseline; LinguistTools drives qt_add_translations below.
# FR: Base Qt 6.8 ; LinguistTools alimente qt_add_translations plus bas.
find_package(Qt6 6.8 REQUIRED COMPONENTS Core Gui Widgets Qml Quick QuickTimeline ShaderTools Network LinguistTools)
qt_standard_project_setup()


# EN: Business logic lives in its own Qt-Core-only static library so that the
# EN: unit tests can link it without dragging in QML or Widgets. This library is
# EN: PbCore, defined in App/core/CMakeLists.txt and linked by every suite in
# EN: tests/ through the core/<area>/<File>.h headers.
# FR: La logique metier vit dans sa propre bibliotheque statique limitee a Qt
# FR: Core, pour que les tests unitaires la lient sans tirer QML ni Widgets.
# FR: Cette bibliotheque est PbCore, definie dans App/core/CMakeLists.txt et
# FR: liee par chaque suite de tests/ via les en-tetes core/<zone>/<Fichier>.h.
add_subdirectory(App/core)

# EN: Application target: the QML-facing models and helpers from App/. main.cpp
# EN: is added by App/CMakeLists.txt so a QDS regeneration cannot drop it; the
# EN: resource embeds qtquickcontrols2.conf at :/qtquickcontrols2.conf.
# FR: Cible applicative : les modeles et helpers de App/ exposes au QML.
# FR: main.cpp est ajoute par App/CMakeLists.txt pour qu une regeneration QDS ne
# FR: le perde pas ; la ressource embarque qtquickcontrols2.conf sous
# FR: :/qtquickcontrols2.conf.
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

# EN: Embed the Windows executable icon and VERSIONINFO generated from PB_VERSION.
# FR: Integre l'icone de l'executable Windows et le VERSIONINFO genere depuis PB_VERSION.
if (WIN32)
    # EN: Build the four-part numeric version used by VERSIONINFO.
    # FR: Construit la version numerique a quatre parties utilisee par VERSIONINFO.
    string(REPLACE "." ";" _pb_version_parts "${PB_VERSION}")
    list(APPEND _pb_version_parts 0 0 0 0)
    list(GET _pb_version_parts 0 PB_VERSION_MAJOR)
    list(GET _pb_version_parts 1 PB_VERSION_MINOR)
    list(GET _pb_version_parts 2 PB_VERSION_PATCH)
    foreach (_part IN ITEMS PB_VERSION_MAJOR PB_VERSION_MINOR PB_VERSION_PATCH)
        if (NOT ${_part} MATCHES "^[0-9]+$")
            set(${_part} 0)
        endif()
    endforeach()

    set(APP_ICON_PATH "${CMAKE_CURRENT_SOURCE_DIR}/App/pluginbuildernextgen.ico")
    configure_file(
        "${CMAKE_CURRENT_SOURCE_DIR}/App/app.rc.in"
        "${CMAKE_CURRENT_BINARY_DIR}/app.rc"
        @ONLY
    )
    target_sources(${CMAKE_PROJECT_NAME} PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/app.rc")
endif()

# EN: qds.cmake is generated by Qt Design Studio and links
# EN: QtQuickDesignerComponents unconditionally. Rather than editing a file the
# EN: tool regenerates, provide an empty target when the components are not
# EN: built: the link stays valid and the change survives a QDS regeneration.
# FR: qds.cmake est genere par Qt Design Studio et lie QtQuickDesignerComponents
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

# EN: ── QApi ─────────────────────────────────────────────────────────────────
# EN: In-house HTTP request library, integrated as the libs/QApi submodule.
# EN: It is declared here rather than through add_subdirectory(libs/QApi): the
# EN: QApi CMakeLists also registers its own test suite, which calls real
# EN: network endpoints. Pulling it in as-is would make our ctest depend on a
# EN: connection. Its sources are therefore compiled statically, which also
# EN: avoids shipping a DLL.
# EN: A clone without --recurse-submodules leaves libs/QApi empty, and CMake
# EN: then failed on an obscure "Cannot find source file". Better to say what to do.
# FR: ── QApi ──────────────────────────────────────────────────────────────────
# FR: Bibliotheque maison de requetes HTTP, integree en submodule (libs/QApi).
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
# EN: In a static build both sides must see the same export macro: otherwise
# EN: QAPI_EXPORT would be dllimport in the consumer and linking would fail.
# FR: En statique, les deux cotes doivent voir la meme macro d export : sans cela
# QAPI_EXPORT vaudrait dllimport chez le consommateur et le lien echouerait.
target_compile_definitions(QApi PUBLIC QAPI_LIBRARY)

target_link_libraries(${CMAKE_PROJECT_NAME} PRIVATE PbCore QApi)

# EN: The project version is read at runtime by UpdateChecker.
# FR: La version du projet est lue a l execution par UpdateChecker.
target_compile_definitions(${CMAKE_PROJECT_NAME} PRIVATE
    PB_APP_VERSION="${PB_VERSION}")

# EN: ── Translations ──────────────────────────────────────────────────────────
# EN: The UI is written in English: the tool targets the FAB community. French
# EN: is provided as a translation, following the bilingual README pattern of
# EN: the other Mecanes projects.
# EN:
# EN: qt_add_translations compiles the .ts files to .qm and embeds them in the
# EN: resources; `cmake --build . --target update_translations` refreshes the
# EN: .ts files from the sources.
# FR: ── Traductions ───────────────────────────────────────────────────────────
# FR: L interface est ecrite en anglais : l outil s adresse a la communaute FAB.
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
    # EN: Registers ctest and the 11 suites; see tests/CMakeLists.txt.
    # FR: Enregistre ctest et les 11 suites ; voir tests/CMakeLists.txt.
    enable_testing()
    add_subdirectory(tests)
endif()

# EN: ── Deployment ───────────────────────────────────────────────────────────
# EN: GNUInstallDirs supplies the platform install directories; the executable
# EN: goes to bin/ (or the bundle root on macOS) and the library to lib/.
# EN: Tests are never installed.
# FR: ── Deploiement ──────────────────────────────────────────────────────────
# FR: GNUInstallDirs fournit les dossiers d installation de la plateforme ;
# FR: l executable va dans bin/ (ou a la racine du bundle sous macOS) et la
# FR: bibliotheque dans lib/. Les tests ne sont jamais installes.
include(GNUInstallDirs)
install(TARGETS ${CMAKE_PROJECT_NAME}
  BUNDLE DESTINATION .
  LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
  RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)
