import QtQuick

/*
 * EN: EventListModel.qml — list of events exposed to Qt Design Studio's event
 *     simulator. Each ListElement describes an event id, its human description,
 *     the keyboard shortcut that triggers it and the parameter passed to the
 *     handler.
 * FR: EventListModel.qml — liste d'événements exposée au simulateur d'événements
 *     de Qt Design Studio. Chaque ListElement décrit un id d'événement, sa
 *     description lisible, le raccourci clavier qui le déclenche et le paramètre
 *     transmis au handler.
 */
ListModel {
    id: eventListModel

    /*
     * EN: "enterPressed" event. Roles: eventId (identifier used by the event
     *     system), eventDescription (text shown in Design Studio), shortcut
     *     (key that triggers it) and parameters (value forwarded to handlers).
     * FR: Événement « enterPressed ». Rôles : eventId (identifiant utilisé par
     *     le système d'événements), eventDescription (texte affiché dans Design
     *     Studio), shortcut (touche déclencheuse) et parameters (valeur transmise
     *     aux handlers).
     */
    ListElement {
        eventId: "enterPressed"
        eventDescription: "Emitted when pressing the enter button"
        shortcut: "Return"
        parameters: "Enter"
    }
}
