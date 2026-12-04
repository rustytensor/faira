// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (C) 2026 Marc Mironescu

pragma ComponentBehavior: Bound

import QtQuick

// The graph: a starry sky (or a floor grid, in the theme's grid style), the tree's faint edges, the nodes coloured by top-level folder along a
// ramp of the theme's colours, pulses along the edges. Dragging turns it (and it keeps turning a
// little after), the wheel zooms, names show when zoomed in, and when nothing has moved for a
// while it turns slowly by itself. The node under the mouse, or else the one the keys are on, has
// its label beside it. "Watch it grow" (or G) replays how the tree came to be. What is drawn is
// decided in C++ (GraphCanvas); this places it, gives it the time and binds its colours to the
// theme, so a theme switch recolours it at once.
Item {
    id: scene
    objectName: "graphScene"
    // Zoomed in, nodes, glows and labels land far past the pane: nothing is drawn outside it.
    clip: true

    required property Browser browser

    // Where a node is drawn in this item, for the label and for tests.
    function screenPointOf(node) {
        return canvas.screenPointOf(node)
    }

    GraphCanvas {
        id: canvas
        objectName: "graphCanvas"
        anchors.fill: parent
        builder: scene.browser.graph
        selected: scene.browser.graphNode
        tooltipNode: label.text.length > 0 ? scene.browser.graphLabelNode : -1
        tooltipSize: Qt.size(label.width, label.height)
        tooltipHovered: scene.browser.graphHover >= 0
        tooltipPicture: picture
        cardsShown: scene.browser.prefs.graphPreviews === "nodes"
        background: Theme.graphBackground
        rampStart: Theme.graphRampStart
        rampMiddle: Theme.graphRampMiddle
        rampEnd: Theme.graphRampEnd
        edge: Theme.graphEdge
        pulse: Theme.graphPulse
        star: Theme.graphStar
        labelColor: Theme.graphLabel
        labelDimColor: Theme.graphLabelDim
        selection: Theme.graphSelection
        edgeAlpha: Theme.graphEdgeAlpha
        glowAlpha: Theme.graphGlowAlpha
        graphStyle: Theme.graphStyle
        graphPulses: Theme.graphPulses
        graphEdges: Theme.graphEdges
        trunkInEdge: Theme.graphTrunkInEdge
        floor: Theme.graphFloor
        labelFamily: Theme.monoFamily
        labelPixelSize: Theme.fontSmall
        onHovered: node => scene.browser.hoverGraphNode(node)
        onClicked: node => scene.browser.clickGraphNode(node)
        onActivated: node => scene.browser.openGraphNode(node)
    }

    FrameAnimation {
        running: scene.visible
        onTriggered: canvas.advance(frameTime * 1000)
    }

    Connections {
        target: scene.browser
        function onGraphGrowAsked() { canvas.watchItGrow() }
    }

    // The label of the node under the mouse, or else of the node the keys are on. A file with a
    // thumbnail shows it above the text once it is ready (Preferences, "Previews in the 3D
    // graph"); the label grows to fit it, its left edge and its middle staying where they were.
    Rectangle {
        id: label
        objectName: "graphLabel"
        readonly property string text: scene.browser.graphLabel
        readonly property int node: scene.browser.graphLabelNode
        // Placed by the canvas, which keeps the labels clear of it.
        readonly property rect box: canvas.tooltipRect
        readonly property bool pictured: picture.phase === "shown"
        visible: text.length > 0
        x: box.x
        y: box.y
        width: Math.max(labelText.implicitWidth, pictured ? picture.width : 0) + 2 * Theme.spaceMedium
        height: labelText.implicitHeight + Theme.spaceMedium
                + (pictured ? picture.height + Theme.spaceMedium : 0)
        radius: Theme.radiusSmall
        color: Qt.alpha(Theme.graphPanel, 0.88)
        border.color: Qt.alpha(Theme.accent, 0.35)

        GraphTooltipPicture {
            id: picture
            objectName: "graphTooltipPicture"
            // Files only: a folder's tooltip stays as it is.
            path: label.visible && scene.browser.prefs.graphPreviews !== "off"
                  && label.node >= 0 && !scene.browser.graph.isFolder(label.node)
                  ? scene.browser.graph.pathOf(label.node) : ""
            radius: Theme.radius
            visible: label.pictured
            x: (label.width - width) / 2
            y: Theme.spaceMedium
            state: phase
            states: [
                State { name: "none" },
                State { name: "loading" },
                State { name: "shown" }
            ]
        }

        Text {
            id: labelText
            objectName: "graphLabelText"
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.bottom: parent.bottom
            anchors.bottomMargin: Theme.spaceMedium / 2
            text: label.text
            color: Theme.graphLabel
            font.family: Theme.monoFamily
            font.pixelSize: Theme.fontTiny
        }
        Accessible.role: Accessible.StaticText
        Accessible.name: text
    }

    // "Watch it grow", and the month it is at while it runs.
    Row {
        anchors { left: parent.left; bottom: parent.bottom; margins: Theme.spaceLarge }
        spacing: Theme.spaceLarge

        Rectangle {
            id: grow
            objectName: "graphGrow"
            width: growText.implicitWidth + 2 * Theme.spaceLarge
            height: growText.implicitHeight + 2 * Theme.spaceMedium
            radius: height / 2
            color: Qt.alpha(Theme.graphPanel, growMouse.containsMouse ? 0.95 : 0.75)
            border.color: Qt.alpha(Theme.accent, growMouse.containsMouse ? 0.8 : 0.45)

            Text {
                id: growText
                anchors.centerIn: parent
                text: qsTr("Watch it grow")
                color: Theme.graphLabel
                font.family: Theme.monoFamily
                font.pixelSize: Theme.fontSmall
            }
            MouseArea {
                id: growMouse
                anchors.fill: parent
                hoverEnabled: true
                cursorShape: Qt.PointingHandCursor
                onClicked: canvas.watchItGrow()
            }
            Accessible.role: Accessible.Button
            Accessible.name: growText.text
            Accessible.onPressAction: canvas.watchItGrow()
        }

        Text {
            objectName: "graphGrowthCaption"
            anchors.verticalCenter: grow.verticalCenter
            visible: canvas.growing
            text: canvas.growthCaption
            color: Theme.accent
            font.family: Theme.monoFamily
            font.pixelSize: Theme.fontNormal
            Accessible.role: Accessible.StaticText
            Accessible.name: text
        }
    }
}
