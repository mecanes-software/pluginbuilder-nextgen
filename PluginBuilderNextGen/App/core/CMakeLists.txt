# ── PbCore ────────────────────────────────────────────────────────────────
# Business logic for Plugin Builder Next Gen.
#
# Deliberately depends on Qt Core only: no Quick, no Widgets, no QML. That is
# what lets tests/ link it directly and exercise the scheduler, the command
# builder and the job aggregation without ever starting a GUI.

qt_add_library(PbCore STATIC
    model/BuildTypes.h        model/BuildTypes.cpp
    model/BuildTask.h         model/BuildTask.cpp
    model/JobExecution.h      model/JobExecution.cpp

    exec/ITaskRunner.h
    exec/UatCommandBuilder.h    exec/UatCommandBuilder.cpp
    exec/OutputParser.h         exec/OutputParser.cpp
    exec/TaskScheduler.h        exec/TaskScheduler.cpp
    exec/ProcessTaskRunner.h    exec/ProcessTaskRunner.cpp

    config/PlatformSupport.h        config/PlatformSupport.cpp
    config/UnrealInstall.h
    config/UnrealInstallRegistry.h  config/UnrealInstallRegistry.cpp

    io/JobLogWriter.h           io/JobLogWriter.cpp

    post/IArchiver.h
    post/SystemZipArchiver.h    post/Archivers.cpp
    post/PostBuildPipeline.h    post/PostBuildPipeline.cpp
)

# Headers are included as "core/<area>/<File>.h", so App/ is the include root.
target_include_directories(PbCore
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/..>
)

target_link_libraries(PbCore
    PUBLIC
        Qt${QT_VERSION_MAJOR}::Core
)

# ── Archiving ─────────────────────────────────────────────────────────────
# No third-party dependency is needed: SystemZipArchiver drives the ZIP
# support already present on the operating system (bsdtar, shipped as
# System32/tar.exe on Windows 10 1803+). That removes the legacy zipper.exe
# (a PyInstaller Python script) without pulling in QuaZip, whose CMake package
# hard-requires BZip2 even for consumers that never touch a BZ2_ symbol.
#
# tst_archiver proves it with a real compress-then-read-back round trip.
