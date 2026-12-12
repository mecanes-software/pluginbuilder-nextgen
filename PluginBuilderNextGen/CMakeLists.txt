
# EN: Top-level build script for the PluginBuilderNextGen desktop application
# EN: (Qt 6 / CMake). Each subdirectory has its own CMakeLists.txt; this file
# EN: wires them together and produces the single GUI executable.
# FR: Script de build racine de l'application desktop PluginBuilderNextGen
# FR: (Qt 6 / CMake). Chaque sous-dossier a son propre CMakeLists.txt ; ce fichier
# FR: les assemble et produit l'unique exécutable GUI.

# EN: Minimum CMake version matched to the Qt 6.8 / Qt Design Studio toolchain;
# EN: older versions lack some qt_* helpers used below.
# FR: Version CMake minimale alignée sur la toolchain Qt 6.8 / Qt Design Studio ;
# FR: les versions plus anciennes n'ont pas certains helpers qt_* utilisés ici.
cmake_minimum_required(VERSION 3.21.1)

# EN: Build-time switch for optional Qt Insight (usage analytics). ON by default;
# EN: the real inclusion only happens if cmake/insight.cmake + qtinsight.conf exist.
# FR: Interrupteur de build pour Qt Insight optionnel (analytics d'usage). ON par
# FR: défaut ; l'inclusion réelle n'a lieu que si cmake/insight.cmake et
# FR: qtinsight.conf existent.
option(LINK_INSIGHT "Link Qt Insight Tracker library" ON)

# EN: The project name is reused as the executable/target name through
# EN: ${CMAKE_PROJECT_NAME}. Version 0.2.1 mirrors the version shown by the app.
# FR: Le nom du projet sert aussi de nom de cible/exécutable via
# FR: ${CMAKE_PROJECT_NAME}. La version 0.2.1 reflète celle affichée par l'app.
project(PluginBuilderNextGenApp VERSION 0.2.1 LANGUAGES CXX)

# EN: Make include(insight) resolvable: cmake/insight.cmake lives next to this
# EN: file, so both the source root and cmake/ are added to the module path.
# FR: Rend include(insight) résoluble : cmake/insight.cmake est à côté de ce
# FR: fichier, donc la racine source et cmake/ sont ajoutés au chemin des modules.
list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}" "${CMAKE_CURRENT_SOURCE_DIR}/cmake")

# EN: AUTOMOC runs moc automatically on every Q_OBJECT class (App/*.h and the
# EN: test fixture), so no manual moc invocation is needed anywhere.
# FR: AUTOMOC lance moc automatiquement sur chaque classe Q_OBJECT (App/*.h et la
# FR: fixture de test) : aucune invocation manuelle de moc n'est nécessaire.
set(CMAKE_AUTOMOC ON)
# EN: Let sources include headers from their own directory (e.g. main.cpp
# EN: includes "autogen/environment.h") without repeating include paths.
# FR: Permet aux sources d'inclure les en-têtes de leur dossier (ex. main.cpp
# FR: inclut "autogen/environment.h") sans répéter les chemins d'inclusion.
set(CMAKE_INCLUDE_CURRENT_DIR ON)
# EN: All generated QML modules (qmldir, plugin libs, compiled QML) are written
# EN: under <build>/qml instead of polluting the source tree.
# FR: Tous les modules QML générés (qmldir, libs de plugins, QML compilé) sont
# FR: écrits sous <build>/qml au lieu de polluer l'arbre source.
set(QT_QML_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/qml)
# EN: QML_IMPORT_PATH is consumed by Qt Creator (and Qt Design Studio) for code
# EN: completion/navigation of the modules built in this project. CACHE+FORCE
# EN: keeps the IDE value in sync with the build directory on every configure.
# FR: QML_IMPORT_PATH est lu par Qt Creator (et Qt Design Studio) pour la
# FR: complétion/navigation des modules construits ici. CACHE+FORCE garde la
# FR: valeur de l'IDE synchronisée avec le dossier de build à chaque configure.
set(QML_IMPORT_PATH ${QT_QML_OUTPUT_DIRECTORY}
    CACHE STRING "Import paths for Qt Creator's code model"
    FORCE
)

# EN: Single Qt 6.8 requirement for the whole project. Components:
# EN:  Core/Gui/Widgets  - QApplication, models, QFileDialog (settings screen)
# EN:  Qml/Quick         - QQmlApplicationEngine and the QML runtime
# EN:  QuickTimeline     - timeline/state animations used by Studio-generated QML
# EN:  ShaderTools       - needed to compile the Qt Quick Studio Effects shaders
# FR: Exigence unique Qt 6.8 pour tout le projet. Composants :
# FR:  Core/Gui/Widgets  - QApplication, modèles, QFileDialog (écran de réglages)
# FR:  Qml/Quick         - QQmlApplicationEngine et le runtime QML
# FR:  QuickTimeline     - animations timeline/state du QML généré par Studio
# FR:  ShaderTools       - nécessaire pour compiler les shaders Studio Effects
find_package(Qt6 6.8 REQUIRED COMPONENTS Core Gui Widgets Qml Quick QuickTimeline ShaderTools)
# EN: Standard Qt project settings: enables AUTOMOC/AUTOUIC, sets the output
# EN: directories and the Qt install prefix defaults used later by install().
# FR: Réglages Qt standards du projet : active AUTOMOC/AUTOUIC, définit les
# FR: dossiers de sortie et le préfixe d'installation Qt utilisé plus bas.
qt_standard_project_setup()

# EN: QTP0004 NEW makes qt_add_qml_module generate extra qmldir files for QML
# EN: subdirectories. The project has nested files (UI/, UI/Components/,
# EN: subcomponent/) that must remain addressable as types/imports.
# FR: QTP0004 NEW fait générer par qt_add_qml_module des qmldir supplémentaires
# FR: pour les sous-dossiers QML. Le projet a des fichiers imbriqués (UI/,
# FR: UI/Components/, subcomponent/) qui doivent rester adressables en types/imports.
# EN: The project's QML modules contain extra directories (UI/, UI/Components/):
# EN: the policy generates the matching qmldir files.
# FR: Les modules QML du projet contiennent des répertoires supplémentaires
# FR: (UI/, UI/Components/) : la policy génère les qmldir correspondants.
qt_policy(SET QTP0004 NEW)

# EN: The GUI executable. main.cpp is listed here (and not only in App/) so the
# EN: entry point always exists even if Qt Design Studio regenerates App/'s file.
# EN: App/autogen/environment.h is the Studio-generated QML plugin import header;
# EN: the other sources are the C++ core: job model/queue, runner, persistence,
# EN: logging, settings and ZIP packaging.
# FR: L'exécutable GUI. main.cpp est listé ici (et pas seulement dans App/) pour
# FR: que le point d'entrée existe toujours même si Qt Design Studio régénère le
# FR: fichier de App/. App/autogen/environment.h est l'en-tête généré par Studio
# FR: qui importe les plugins QML ; les autres sources forment le cœur C++ :
# FR: modèle/queue de jobs, runner, persistance, logs, réglages et packaging ZIP.
qt_add_executable(${CMAKE_PROJECT_NAME}
    App/main.cpp
    App/autogen/environment.h
    App/buildjob.h App/buildjob.cpp
    App/buildjobmodel.h App/buildjobmodel.cpp
    App/buildqueue.h App/buildqueue.cpp
    App/buildrunner.h App/buildrunner.cpp
    App/jobstorage.h App/jobstorage.cpp
    App/logmodel.h App/logmodel.cpp
    App/settingsmanager.h App/settingsmanager.cpp
    App/ziphelper.h App/ziphelper.cpp)
# EN: Embed qtquickcontrols2.conf into the executable at :/qtquickcontrols2.conf.
# EN: It is the Qt Quick Controls style/config file that environment.h tells Qt
# EN: to load via QT_QUICK_CONTROLS_CONF, so the app has the same look on any
# EN: machine regardless of the user's Qt installation.
# FR: Intègre qtquickcontrols2.conf dans l'exécutable sous :/qtquickcontrols2.conf.
# FR: C'est la configuration de style Qt Quick Controls qu'environment.h fait
# FR: charger via QT_QUICK_CONTROLS_CONF, pour un rendu identique sur toute
# FR: machine quel que soit le Qt installé.
qt_add_resources(${CMAKE_PROJECT_NAME} "configuration"
    PREFIX "/"
    FILES
        qtquickcontrols2.conf)

# EN: Replaces the former include(qds.cmake): that Qt Design Studio-generated
# EN: file referenced build artefacts inside the source tree.
# FR: Remplace l'ancien include(qds.cmake) : ce fichier est généré par Qt Design
# FR: Studio et référençait des artefacts de build dans l'arbre source.
# EN: Subdirectories generated/managed with Qt Design Studio:
# EN:  PluginBuilderNextGen        - static QML module for shared constants and
# EN:                                the Design Studio event list simulator
# EN:  PluginBuilderNextGenContent - the actual UI module (App.qml, screens, forms)
# EN:  App                         - extra sources/links of the executable
# EN:  Dependencies                - vendored Qt Quick Studio Components modules
# EN: Studio regenerates the module CMakeLists; this root file stays the source
# EN: of truth for the executable and is not overwritten.
# FR: Sous-dossiers générés/gérés via Qt Design Studio :
# FR:  PluginBuilderNextGen        - module QML statique pour les constantes
# FR:                                partagées et le simulateur d'événements Studio
# FR:  PluginBuilderNextGenContent - le module UI réel (App.qml, écrans, forms)
# FR:  App                         - sources/links supplémentaires de l'exécutable
# FR:  Dependencies                - modules Qt Quick Studio Components embarqués
# FR: Studio régénère les CMakeLists des modules ; ce fichier racine reste la
# FR: référence pour l'exécutable et n'est pas écrasé.
add_subdirectory(PluginBuilderNextGen)
add_subdirectory(PluginBuilderNextGenContent)
add_subdirectory(App)
add_subdirectory(Dependencies)

# EN: The two QML modules are STATIC libraries; linking their *plugin* targets
# EN: brings the generated QML plugin registration code into the executable.
# EN: QtQuickDesignerComponents is an INTERFACE target that aggregates every
# EN: Qt Quick Studio module required by the QML imports.
# FR: Les deux modules QML sont des bibliothèques STATIC ; lier leurs cibles
# FR: *plugin* amène le code d'enregistrement des plugins QML dans l'exécutable.
# FR: QtQuickDesignerComponents est une cible INTERFACE qui agrège tous les
# FR: modules Qt Quick Studio requis par les imports QML.
target_link_libraries(${CMAKE_PROJECT_NAME} PRIVATE
    PluginBuilderNextGenplugin
    PluginBuilderNextGenContentplugin
    QtQuickDesignerComponents)

# EN: environment.h imports the Studio QML plugins only under this #ifdef. The
# EN: define must match the link above, otherwise the Q_IMPORT_QML_PLUGIN symbols
# EN: would be missing at link time (or unused).
# FR: environment.h n'importe les plugins QML Studio que sous ce #ifdef. La
# FR: définition doit correspondre au link ci-dessus, sinon les symboles
# FR: Q_IMPORT_QML_PLUGIN manqueraient à l'édition de liens (ou seraient inutiles).
# EN: environment.h imports the Studio plugins under #ifdef BUILD_QDS_COMPONENTS.
# FR: environment.h importe les plugins Studio sous #ifdef BUILD_QDS_COMPONENTS.
target_compile_definitions(${CMAKE_PROJECT_NAME} PRIVATE BUILD_QDS_COMPONENTS)

# EN: Optional Qt Insight analytics. OPTIONAL means the configure step still
# EN: succeeds when cmake/insight.cmake is absent (fresh clone / Insight disabled).
# FR: Analytics Qt Insight optionnel. OPTIONAL garantit que la configuration
# FR: réussit même si cmake/insight.cmake est absent (clone neuf / Insight désactivé).
if (LINK_INSIGHT)
    include(insight OPTIONAL)
endif ()

# EN: On Windows, build as a GUI subsystem app (no console window) for release
# EN: builds; Debug keeps the console so qDebug()/qWarning() output stays visible.
# FR: Sous Windows, produire une application GUI (sans fenêtre console) en release ;
# FR: Debug garde la console pour que les sorties qDebug()/qWarning() restent visibles.
if (WIN32 AND NOT CMAKE_BUILD_TYPE STREQUAL "Debug")
    set_target_properties(${CMAKE_PROJECT_NAME} PROPERTIES WIN32_EXECUTABLE TRUE)
endif()

# EN: Standard install locations (GNUInstallDirs): on Windows RUNTIME goes to
# EN: bin/, on macOS the .app bundle is installed at the prefix root, elsewhere
# EN: the shared objects go to lib/.
# FR: Emplacements d'installation standards (GNUInstallDirs) : sous Windows
# FR: RUNTIME va dans bin/, sous macOS le bundle .app va à la racine du préfixe,
# FR: ailleurs les objets partagés vont dans lib/.
include(GNUInstallDirs)
install(TARGETS ${CMAKE_PROJECT_NAME}
  BUNDLE DESTINATION .
  LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
  RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

# EN: Deploys the Qt DLLs, QML plugins and MinGW runtime alongside the executable.
# FR: Déploie les DLL Qt, les plugins QML et le runtime MinGW avec l'exécutable.
# EN: Generates a CMake install script (deploy_script) that copies the Qt
# EN: libraries, platform plugins and the QML modules imported at runtime next
# EN: to the executable, so the installed folder is self-contained. The MinGW
# EN: runtime DLLs are collected as well on that toolchain. The "no unsupported
# EN: platform error" lets install succeed on systems where Qt has no deploy tool.
# FR: Génère un script d'installation CMake (deploy_script) qui copie les
# FR: bibliothèques Qt, les plugins de plateforme et les modules QML importés au
# FR: runtime à côté de l'exécutable, pour un dossier installé autonome. Les DLL
# FR: du runtime MinGW sont aussi collectées avec cette toolchain. L'option "pas
# FR: d'erreur si plateforme non supportée" laisse l'install réussir là où Qt n'a
# FR: pas d'outil de déploiement.
qt_generate_deploy_qml_app_script(
    TARGET ${CMAKE_PROJECT_NAME}
    OUTPUT_SCRIPT deploy_script
    NO_UNSUPPORTED_PLATFORM_ERROR
)
install(SCRIPT ${deploy_script})

# EN: CTest integration: BUILD_TESTING is ON by default (CTest module) and adds
# EN: the tests/ subdirectory that builds the pbng_tests executable and registers
# EN: it as test "pbng_core" (run with ctest or Qt Creator's test runner).
# FR: Intégration CTest : BUILD_TESTING est ON par défaut (module CTest) et ajoute
# FR: le sous-dossier tests/ qui construit l'exécutable pbng_tests et l'enregistre
# FR: comme test "pbng_core" (lancer avec ctest ou le runner de Qt Creator).
include(CTest)
if (BUILD_TESTING)
    add_subdirectory(tests)
endif()

