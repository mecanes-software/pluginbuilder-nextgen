# EN: Aggregator target: INTERFACE means it compiles nothing by itself, it only
# EN: forwards link dependencies. The executable links this single name and
# EN: transitively receives every Qt Quick Studio module used by the QML imports.
# FR: Cible agrégatrice : INTERFACE signifie qu'elle ne compile rien elle-même,
# FR: elle ne fait que propager des dépendances de link. L'exécutable lie ce seul
# FR: nom et reçoit transitivement tous les modules Qt Quick Studio des imports QML.
add_library(QtQuickDesignerComponents INTERFACE)

# EN: Helper called by each imports/<module>/CMakeLists.txt: a QML module declared
# EN: with qt_add_qml_module(STATIC) exposes a "<module>plugin" target holding its
# EN: plugin registration code, which must be linked into the final executable.
# EN: The concatenation ${module_name}plugin is why callers pass the bare module name.
# FR: Helper appelé par chaque imports/<module>/CMakeLists.txt : un module QML
# FR: déclaré via qt_add_qml_module(STATIC) expose une cible "<module>plugin"
# FR: contenant son code d'enregistrement de plugin, à lier dans l'exécutable
# FR: final. La concaténation ${module_name}plugin explique que les appelants
# FR: passent le nom de module nu.
function(register_plugin module_name)
    target_link_libraries(QtQuickDesignerComponents INTERFACE ${module_name}plugin)
endfunction()

# EN: Optional global switch to silence qmllint on the vendored/generated Studio
# EN: modules: QT_QDS_COMPONENTS_NOWARN=ON adds NO_LINT to their qt_add_qml_module
# EN: calls via the qds_qml_extra_args variable read in imports/.
# FR: Interrupteur global optionnel pour taire qmllint sur les modules Studio
# FR: embarqués/générés : QT_QDS_COMPONENTS_NOWARN=ON ajoute NO_LINT à leurs
# FR: appels qt_add_qml_module via la variable qds_qml_extra_args lue dans imports/.
set(qds_qml_extra_args "")
if(QT_QDS_COMPONENTS_NOWARN)
   list(APPEND qds_qml_extra_args NO_LINT)
endif()

# EN: One subdirectory per vendored Studio module (application, components,
# EN: designeffects, effects_qt6, flowview, logichelper, multitext, tools, utils...).
# FR: Un sous-dossier par module Studio embarqué (application, components,
# FR: designeffects, effects_qt6, flowview, logichelper, multitext, tools, utils...).
add_subdirectory(imports)
