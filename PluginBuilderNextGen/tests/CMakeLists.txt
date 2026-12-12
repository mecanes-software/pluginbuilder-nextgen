# EN: ── Unit tests ────────────────────────────────────────────────────────────
# EN:
# EN: One executable per unit, so a failure names the area it came from and a
# EN: crash in one suite cannot hide the others. This directory holds 11 suites
# EN: and 188 test functions at the time of writing.
# EN:
# EN: Every suite links PbCore only: no Quick, no Widgets, no QML engine. PbCore
# EN: is the Qt-Core-only static library defined in App/core/CMakeLists.txt;
# EN: keeping the tests on that library is what lets ctest run headless. The
# EN: scheduler tests drive FakeTaskRunner rather than a real UAT process, which
# EN: is what makes concurrency and cancellation verifiable in milliseconds.
# EN:
# EN: This file is only entered from the root CMakeLists when BUILD_PB_TESTS is
# EN: ON (the default). Turning that option OFF removes every target below.
# FR: ── Tests unitaires ───────────────────────────────────────────────────────
# FR:
# FR: Un exécutable par unité : un échec nomme le domaine concerné et un plantage
# FR: dans une suite ne peut pas masquer les autres. Ce dossier contient 11
# FR: suites et 188 fonctions de test à l'heure actuelle.
# FR:
# FR: Chaque suite ne lie que PbCore : ni Quick, ni Widgets, ni moteur QML.
# FR: PbCore est la bibliothèque statique limitée à Qt Core définie dans
# FR: App/core/CMakeLists.txt ; c'est ce qui permet à ctest de tourner sans
# FR: interface. Les tests du scheduler utilisent FakeTaskRunner au lieu d'un
# FR: vrai processus UAT, ce qui rend la concurrence et l'annulation vérifiables
# FR: en millisecondes.
# FR:
# FR: Ce fichier n'est ajouté par le CMakeLists racine que si BUILD_PB_TESTS est
# FR: activé (par défaut). Le désactiver retire toutes les cibles ci-dessous.

# EN: Qt Test supplies QTest/QCOMPARE; Gui is required by the suites that
# EN: compile App/ models using QClipboard or QDesktopServices.
# FR: Qt Test fournit QTest/QCOMPARE ; Gui est requis par les suites qui
# FR: compilent des modèles de App/ utilisant QClipboard ou QDesktopServices.
find_package(Qt6 REQUIRED COMPONENTS Test Gui)

# EN: The suite list. Order is the historical order of the files; ctest runs
# EN: them independently, so it mostly documents the layers being covered.
# FR: La liste des suites. L'ordre est l'ordre historique des fichiers ; ctest
# FR: les exécute indépendamment, il documente donc surtout les couches couvertes.
set(PB_TESTS
    # EN: Locks the UAT command line: program, quoting, platforms, profile, naming.
    # FR: Fige la ligne de commande UAT : programme, quoting, plateformes, profil, nommage.
    tst_uatcommandbuilder
    # EN: Output parsing: progress counters, severity, diagnostics, retryable lock races.
    # FR: Analyse de sortie : compteurs de progression, sévérité, diagnostics, contentions rejouables.
    tst_outputparser
    # EN: Aggregation of task outcomes into one job status and progress value.
    # FR: Agrégation des résultats de tâches en un statut et une progression de job.
    tst_jobexecution
    # EN: Scheduler concurrency, priority, cancellation, pause and lost-race replay.
    # FR: Concurrence, priorité, annulation, pause et rejeu de course perdue du scheduler.
    tst_taskscheduler
    # EN: Real ZIP round trip, post-build pipeline and .uplugin validation.
    # FR: Aller-retour ZIP réel, pipeline post-build et validation de .uplugin.
    tst_archiver
    # EN: Unreal Engine registry: version identity, ordering, JSON and detection merge.
    # FR: Registre Unreal Engine : identité de version, ordre, JSON et fusion de détection.
    tst_unrealregistry
    # EN: Log model contract: capping, filtering, copying and clearing.
    # FR: Contrat du modèle de journal : plafonnement, filtrage, copie et remise à zéro.
    tst_logmodel
    # EN: Semantic version comparison used by the update check.
    # FR: Comparaison de versions sémantiques utilisée par la vérification de mise à jour.
    tst_updatechecker
    # EN: Per-job log files on disk: separation, naming safety and pruning.
    # FR: Journaux par job sur disque : séparation, sûreté du nommage et élagage.
    tst_joblogwriter
    # EN: Compiler diagnostics model: ingestion, roles, filtering and capping.
    # FR: Modèle de diagnostics compilateur : ingestion, rôles, filtrage et plafonnement.
    tst_diagnosticmodel
    # EN: Platform pre-flight: host, Apple platforms, Android NDKROOT and unknown targets.
    # FR: Contrôle préalable des plateformes : hôte, Apple, NDKROOT Android et cibles inconnues.
    tst_platformsupport
)

# EN: Some suites exercise classes that live in the executable rather than in
# EN: PbCore (the models exposed to QML). They are compiled directly into the
# EN: suite involved: pulling them into PbCore would force the library to depend
# EN: on QML, which is precisely what we want to avoid.
# FR: Certaines suites exercent des classes qui vivent dans l executable plutot
# FR: que dans PbCore (les modeles exposes au QML). On les compile directement
# FR: dans la suite concernee : les tirer dans PbCore imposerait a la lib de
# FR: dependre de QML, ce qu on veut precisement eviter.
set(tst_logmodel_EXTRA_SOURCES
    ${CMAKE_CURRENT_SOURCE_DIR}/../App/logmodel.h
    ${CMAKE_CURRENT_SOURCE_DIR}/../App/logmodel.cpp
)
# EN: QClipboard, used to copy the log, lives in QtGui.
# FR: QClipboard, utilise pour copier le journal, vit dans QtGui.
set(tst_logmodel_EXTRA_LIBS Qt${QT_VERSION_MAJOR}::Gui)

# EN: tst_diagnosticmodel compiles the error-panel model from App/ for the same
# EN: reason: the model is part of the executable, not of PbCore.
# FR: tst_diagnosticmodel compile le modèle du panneau d'erreurs depuis App/ pour
# FR: la même raison : le modèle fait partie de l'exécutable, pas de PbCore.
set(tst_diagnosticmodel_EXTRA_SOURCES
    ${CMAKE_CURRENT_SOURCE_DIR}/../App/diagnosticmodel.h
    ${CMAKE_CURRENT_SOURCE_DIR}/../App/diagnosticmodel.cpp
)
# EN: QDesktopServices, used to reveal the faulty file, lives in QtGui.
# FR: QDesktopServices, utilise pour reveler le fichier fautif, vit dans QtGui.
set(tst_diagnosticmodel_EXTRA_LIBS Qt${QT_VERSION_MAJOR}::Gui)

# EN: tst_updatechecker compiles UpdateChecker from App/ and is the only suite
# EN: that needs QApi; the others stay network-free, so ctest never depends on a
# EN: connection. QApi is the static wrapper around libs/QApi built by the root
# EN: CMakeLists (see the submodule check there).
# FR: tst_updatechecker compile UpdateChecker depuis App/ et est la seule suite
# FR: à avoir besoin de QApi ; les autres restent sans réseau, donc ctest ne
# FR: dépend jamais d'une connexion. QApi est l'enveloppe statique autour de
# FR: libs/QApi construite par le CMakeLists racine (voir le contrôle du
# FR: sous-module là-bas).
set(tst_updatechecker_EXTRA_SOURCES
    ${CMAKE_CURRENT_SOURCE_DIR}/../App/updatechecker.h
    ${CMAKE_CURRENT_SOURCE_DIR}/../App/updatechecker.cpp
)
# Seule cette suite a besoin de QApi ; les autres restent sans reseau.
# EN: Qt Gui comes with it: UpdateChecker opens the release page through
# EN: QDesktopServices, which belongs to QtGui and not to QtCore.
# FR: Qt Gui vient avec : UpdateChecker ouvre la page de release via
# FR: QDesktopServices, qui appartient a QtGui et non a QtCore.
set(tst_updatechecker_EXTRA_LIBS QApi Qt${QT_VERSION_MAJOR}::Gui)

# EN: FakeTaskRunner.h declares a Q_OBJECT, so it must be listed as a source for
# EN: AUTOMOC to generate its meta-object; a header that is merely #included by a
# EN: suite is not scanned. TestFormatting.h is listed for the same IDE/AUTOMOC
# EN: visibility and to keep the two helpers documented together.
# FR: FakeTaskRunner.h déclare un Q_OBJECT : il doit être listé comme source pour
# FR: qu'AUTOMOC génère son méta-objet ; un en-tête simplement #inclus par une
# FR: suite n'est pas scanné. TestFormatting.h est listé pour la même visibilité
# FR: IDE/AUTOMOC et pour documenter les deux helpers ensemble.
set(PB_TEST_HEADERS
    FakeTaskRunner.h
    TestFormatting.h
)

# EN: One target per suite: source, shared helpers, then the optional App/
# EN: sources declared above. ${${test_name}_EXTRA_SOURCES} is empty for most.
# FR: Une cible par suite : source, helpers partagés, puis les sources App/
# FR: optionnelles déclarées plus haut. ${${test_name}_EXTRA_SOURCES} est vide
# FR: pour la plupart.
foreach(test_name IN LISTS PB_TESTS)
    qt_add_executable(${test_name}
        ${test_name}.cpp
        ${PB_TEST_HEADERS}
        ${${test_name}_EXTRA_SOURCES}
    )

    # EN: PbCore brings the Qt Core business logic; Qt Test the framework; the
    # EN: extra libs only where a suite needs Gui or QApi.
    # FR: PbCore apporte la logique métier Qt Core ; Qt Test le framework ; les
    # FR: libs supplémentaires seulement là où une suite a besoin de Gui ou QApi.
    target_link_libraries(${test_name} PRIVATE
        PbCore
        Qt${QT_VERSION_MAJOR}::Test
        ${${test_name}_EXTRA_LIBS}
    )

    # EN: FakeTaskRunner.h lives next to the suites.
    # FR: FakeTaskRunner.h vit à côté des suites.
    target_include_directories(${test_name} PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
        ${CMAKE_CURRENT_SOURCE_DIR}/..   # EN: allows "App/<x>.h" / FR: pour "App/<x>.h"
    )

    # EN: Register the executable with ctest under its own name, so a failure is
    # EN: reported per area without parsing one giant log.
    # FR: Enregistre l'exécutable auprès de ctest sous son propre nom : un échec
    # FR: est signalé par domaine, sans analyser un journal géant.
    add_test(NAME ${test_name} COMMAND ${test_name})

    # EN: Tests are developer tools, never part of an install image: no GUI
    # EN: subsystem flag and no macOS bundle.
    # FR: Les tests sont des outils de développement, jamais dans une image
    # FR: d'installation : pas de sous-système GUI et pas de bundle macOS.
    set_target_properties(${test_name} PROPERTIES
        WIN32_EXECUTABLE FALSE
        MACOSX_BUNDLE    FALSE
    )
endforeach()
