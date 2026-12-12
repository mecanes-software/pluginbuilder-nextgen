# EN: Test subdirectory, only entered from the root CMakeLists when
# EN: BUILD_TESTING is ON (CTest default). It builds a standalone test executable;
# EN: it is NOT linked against the application target, because that target owns
# EN: main.cpp and the QML modules. Instead the core .cpp files are recompiled
# EN: here, which keeps the tests independent from the GUI and from Studio files.
# FR: Sous-dossier de tests, ajouté par le CMakeLists racine uniquement quand
# FR: BUILD_TESTING est ON (défaut CTest). Il construit un exécutable de test
# FR: autonome ; il n'est PAS lié à la cible application, car celle-ci possède
# FR: main.cpp et les modules QML. Les .cpp du cœur sont recompilés ici, ce qui
# FR: garde les tests indépendants de la GUI et des fichiers Studio.

# EN: QtTest provides QTest, QCOMPARE/QVERIFY, QSignalSpy and QTEST_GUILESS_MAIN.
# FR: QtTest fournit QTest, QCOMPARE/QVERIFY, QSignalSpy et QTEST_GUILESS_MAIN.
find_package(Qt6 REQUIRED COMPONENTS Test)

# EN: pbng_tests = the test main (tst_core.cpp, which contains its own main via
# EN: QTEST_GUILESS_MAIN) + every core translation unit under test. The settings
# EN: and storage classes are exercised through their real implementations here.
# FR: pbng_tests = le main de test (tst_core.cpp, qui contient son propre main via
# FR: QTEST_GUILESS_MAIN) + chaque unité de compilation du cœur testée. Les
# FR: classes de réglages et de stockage sont exercées via leur vraie implémentation.
add_executable(pbng_tests
    tst_core.cpp
    ${CMAKE_SOURCE_DIR}/App/buildjob.cpp
    ${CMAKE_SOURCE_DIR}/App/buildjobmodel.cpp
    ${CMAKE_SOURCE_DIR}/App/buildqueue.cpp
    ${CMAKE_SOURCE_DIR}/App/buildrunner.cpp
    ${CMAKE_SOURCE_DIR}/App/jobstorage.cpp
    ${CMAKE_SOURCE_DIR}/App/logmodel.cpp
    ${CMAKE_SOURCE_DIR}/App/settingsmanager.cpp
    ${CMAKE_SOURCE_DIR}/App/ziphelper.cpp
)

# EN: The test file includes headers as "App/xxx.h"; adding the repository root
# EN: makes that prefix resolve exactly like in main.cpp and the app sources.
# FR: Le fichier de test inclut les en-têtes en "App/xxx.h" ; ajouter la racine du
# FR: dépôt fait résoudre ce préfixe comme dans main.cpp et les sources de l'app.
target_include_directories(pbng_tests PRIVATE ${CMAKE_SOURCE_DIR})

# EN: Qt${QT_VERSION_MAJOR} is the major version detected by find_package (6).
# EN: Gui/Widgets are linked because SettingsManager uses QFileDialog and other
# EN: GUI-side helpers; Core for QObject/QProcess/QSettings; Test for the framework.
# FR: Qt${QT_VERSION_MAJOR} est la version majeure détectée par find_package (6).
# FR: Gui/Widgets sont liés car SettingsManager utilise QFileDialog et d'autres
# FR: aides GUI ; Core pour QObject/QProcess/QSettings ; Test pour le framework.
target_link_libraries(pbng_tests PRIVATE
    Qt${QT_VERSION_MAJOR}::Core
    Qt${QT_VERSION_MAJOR}::Gui
    Qt${QT_VERSION_MAJOR}::Widgets
    Qt${QT_VERSION_MAJOR}::Test
)

# EN: Register the executable with CTest under the name "pbng_core", so both
# EN: `ctest` and the Qt Creator test runner execute it after a build.
# FR: Enregistre l'exécutable auprès de CTest sous le nom "pbng_core", pour que
# FR: `ctest` et le runner de tests de Qt Creator l'exécutent après un build.
add_test(NAME pbng_core COMMAND pbng_tests)
