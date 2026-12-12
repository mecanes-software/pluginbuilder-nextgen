# EN: Vendored dependencies. Qt Design Studio exports the Qt Quick Studio modules
# EN: (Components, Effects, FlowView, ...) with the project so it builds even when
# EN: they are not installed system-wide; they are compiled here as static QML
# EN: plugins and aggregated by the QtQuickDesignerComponents target.
# FR: Dépendances embarquées. Qt Design Studio exporte les modules Qt Quick Studio
# FR: (Components, Effects, FlowView, ...) avec le projet pour qu'il compile même
# FR: s'ils ne sont pas installés sur le système ; ils sont compilés ici en
# FR: plugins QML statiques et agrégés par la cible QtQuickDesignerComponents.

# EN: The Qt Quick Studio components are required by the project's QML imports.
# FR: Les composants Qt Quick Studio sont requis par les imports QML du projet.
add_subdirectory(Components)
