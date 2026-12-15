/*
 * Copyright (C) 2026 Timo Könnecke <github.com/moWerk>
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU Lesser General Public License as
 * published by the Free Software Foundation, either version 2.1 of the
 * License, or (at your option) any later version.
 */

import QtQuick 2.6

// One corner button of the metronome page: a round background that
// flashes in the pulse colour on each beat while `active`, the content
// (an icon or a dot) and a tap area.
Item {
    id: toggle

    property bool  active:        false
    property real  activeOpacity: 0.7
    property real  idleOpacity:   0.2
    property bool  settled:       false
    property color pulseColor:    "#00ff00"
    property var   beatSource

    default property alias content: holder.data

    signal clicked()

    function reset() {
        beatAnim.stop()
        bg.beatColor = "#000000"
    }

    Rectangle {
        id: bg
        anchors.fill: parent
        radius:  width / 2
        opacity: toggle.active ? toggle.activeOpacity : toggle.idleOpacity

        property color beatColor: "#000000"
        color: beatColor

        SequentialAnimation {
            id: beatAnim
            ColorAnimation { target: bg; property: "beatColor"; to: toggle.pulseColor; duration: 150; easing.type: Easing.OutQuad }
            ColorAnimation { target: bg; property: "beatColor"; to: "#000000";         duration: 350; easing.type: Easing.InQuad  }
        }

        Connections {
            target: toggle.beatSource
            onBeat: {
                if (toggle.settled && toggle.active) beatAnim.restart()
            }
        }
    }

    Item {
        id: holder
        anchors.fill: parent
    }

    MouseArea {
        anchors.fill: parent
        onClicked: toggle.clicked()
    }
}
