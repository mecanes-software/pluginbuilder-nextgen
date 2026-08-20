# ── Unit tests ────────────────────────────────────────────────────────────
#
# One executable per unit, so a failure names the area it came from and a
# crash in one suite cannot hide the others.
#
# Every suite links PbCore only: no Quick, no Widgets, no QML engine. The
# scheduler tests drive FakeTaskRunner rather than a real UAT process, which
# is what makes concurrency and cancellation verifiable in milliseconds.

find_package(Qt6 REQUIRED COMPONENTS Test Gui)

set(PB_TESTS
    tst_uatcommandbuilder
    tst_outputparser
    tst_jobexecution
    tst_taskscheduler
    tst_archiver
    tst_unrealregistry
    tst_logmodel
    tst_updatechecker
    tst_joblogwriter
    tst_diagnosticmodel
    tst_platformsupport
)

# Certaines suites exercent des classes qui vivent dans l executable plutot
# que dans PbCore (les modeles exposes au QML). On les compile directement
# dans la suite concernee : les tirer dans PbCore imposerait a la lib de
# dependre de QML, ce qu on veut precisement eviter.
set(tst_logmodel_EXTRA_SOURCES
    ${CMAKE_CURRENT_SOURCE_DIR}/../App/logmodel.h
    ${CMAKE_CURRENT_SOURCE_DIR}/../App/logmodel.cpp
)
# QClipboard, utilise pour copier le journal, vit dans QtGui.
set(tst_logmodel_EXTRA_LIBS Qt${QT_VERSION_MAJOR}::Gui)

set(tst_diagnosticmodel_EXTRA_SOURCES
    ${CMAKE_CURRENT_SOURCE_DIR}/../App/diagnosticmodel.h
    ${CMAKE_CURRENT_SOURCE_DIR}/../App/diagnosticmodel.cpp
)
# QDesktopServices, utilise pour reveler le fichier fautif, vit dans QtGui.
set(tst_diagnosticmodel_EXTRA_LIBS Qt${QT_VERSION_MAJOR}::Gui)

set(tst_updatechecker_EXTRA_SOURCES
    ${CMAKE_CURRENT_SOURCE_DIR}/../App/updatechecker.h
    ${CMAKE_CURRENT_SOURCE_DIR}/../App/updatechecker.cpp
)
# Seule cette suite a besoin de QApi ; les autres restent sans reseau.
# Qt Gui vient avec : UpdateChecker ouvre la page de release via
# QDesktopServices, qui appartient a QtGui et non a QtCore.
set(tst_updatechecker_EXTRA_LIBS QApi Qt${QT_VERSION_MAJOR}::Gui)

# FakeTaskRunner.h declares a Q_OBJECT, so it must be listed as a source for
# AUTOMOC to generate its meta-object; a header that is merely #included by a
# suite is not scanned.
set(PB_TEST_HEADERS
    FakeTaskRunner.h
    TestFormatting.h
)

foreach(test_name IN LISTS PB_TESTS)
    qt_add_executable(${test_name}
        ${test_name}.cpp
        ${PB_TEST_HEADERS}
        ${${test_name}_EXTRA_SOURCES}
    )

    target_link_libraries(${test_name} PRIVATE
        PbCore
        Qt${QT_VERSION_MAJOR}::Test
        ${${test_name}_EXTRA_LIBS}
    )

    # FakeTaskRunner.h lives next to the suites.
    target_include_directories(${test_name} PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
        ${CMAKE_CURRENT_SOURCE_DIR}/..   # pour "App/<x>.h"
    )

    add_test(NAME ${test_name} COMMAND ${test_name})

    # Tests are developer tools, never part of an install image.
    set_target_properties(${test_name} PROPERTIES
        WIN32_EXECUTABLE FALSE
        MACOSX_BUNDLE    FALSE
    )
endforeach()

