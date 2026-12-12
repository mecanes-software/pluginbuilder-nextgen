import QtQuick
import QtQuick.Studio.EventSimulator
import QtQuick.Studio.EventSystem

/*
 * EN: EventListSimulator.qml — Design Studio helper that initializes the event
 *     system with EventListModel.qml and starts the simulator shortly after
 *     component completion when `active` is true. Not part of the runtime UI.
 * FR: EventListSimulator.qml — helper Design Studio qui initialise le système
 *     d'événements avec EventListModel.qml et démarre le simulateur peu après la
 *     fin de création du composant si `active` est vrai. Ne fait pas partie de
 *     l'UI à l'exécution.
 */
QtObject {
    id: simulator
    // EN: Master switch; set to false to keep the simulator from starting.
    // FR: Interrupteur principal ; mettre à false pour empêcher le démarrage du
    //     simulateur.
    property bool active: true

    /*
     * EN: One-shot timer (100 ms) used to defer EventSimulator.show() until the
     *     QML tree is fully ready.
     * FR: Timer one-shot (100 ms) utilisé pour différer EventSimulator.show()
     *     jusqu'à ce que l'arbre QML soit complètement prêt.
     */
    property Timer __timer: Timer {
        id: timer
        interval: 100
        onTriggered: {
            EventSimulator.show()
        }
    }

    /*
     * EN: Registers the event list, then starts the deferred simulator display
     *     only if `active` is true.
     * FR: Enregistre la liste d'événements, puis démarre l'affichage différé du
     *     simulateur uniquement si `active` est vrai.
     */
    Component.onCompleted: {
        EventSystem.init(Qt.resolvedUrl("EventListModel.qml"))
        if (simulator.active)
            timer.start()
    }
}
