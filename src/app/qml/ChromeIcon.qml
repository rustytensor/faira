// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (C) 2026 Marc Mironescu

import QtQuick
import QtQuick.Shapes

// One icon of the window's chrome (the header, the sidebar, the menus): a drawing of thin lines,
// 16 px, 1.5 px wide with round ends, in one colour. Drawn rather than taken from a font, so every
// icon has the same weight and looks the same on every machine. `name` picks the drawing.
Item {
    id: icon
    objectName: "chromeIcon"

    property string name: "folder"
    property color color: Theme.textMuted

    // Each drawing on a 16 by 16 grid, as an SVG path.
    readonly property var drawings: ({
        back: "M10 3 L5 8 L10 13",
        forward: "M6 3 L11 8 L6 13",
        up: "M3.5 7.5 L8 3 L12.5 7.5 M8 3 L8 13.5",
        chevron: "M6.5 4 L10.5 8 L6.5 12",
        chevronDown: "M4 6.5 L8 10.5 L12 6.5",
        lines: "M3.5 2 L3.5 13 M3.5 6.5 L12.5 6.5 M3.5 12.25 L12.5 12.25",
        details: "M8 1.75 A6.25 6.25 0 1 1 7.99 1.75 M8 7.25 L8 11.25 M8 4.75 L8 4.8",
        search: "M7 2 A4.75 4.75 0 1 1 6.99 2 M10.5 10.5 L14 14",
        home: "M2 7.75 L8 2.5 L14 7.75 M3.75 6.5 L3.75 13.5 L12.25 13.5 L12.25 6.5 "
              + "M6.5 13.5 L6.5 9.75 L9.5 9.75 L9.5 13.5",
        trash: "M2.5 4.25 L13.5 4.25 M6 4.25 L6 2.25 L10 2.25 L10 4.25 "
               + "M4 4.25 L4.75 13.75 L11.25 13.75 L12 4.25",
        drive: "M1.75 5.25 L14.25 5.25 L14.25 11.25 L1.75 11.25 Z M11 8.25 L11.25 8.25",
        recent: "M8 1.75 A6.25 6.25 0 1 1 7.99 1.75 M8 4.5 L8 8 L10.5 9.5",
        network: "M1.75 2.75 L14.25 2.75 L14.25 10.25 L1.75 10.25 Z M8 10.25 L8 13.25 "
                 + "M4.75 13.25 L11.25 13.25",
        folder: "M1.75 3.25 L6.25 3.25 L7.75 5 L14.25 5 L14.25 13 L1.75 13 Z",
        eject: "M3 9.5 L8 3.75 L13 9.5 Z M3 12.75 L13 12.75",
        check: "M3.5 8.5 L6.5 11.5 L12.5 4.5",
        grid: "M2.5 2.5 L6.75 2.5 L6.75 6.75 L2.5 6.75 Z M9.25 2.5 L13.5 2.5 L13.5 6.75 L9.25 6.75 Z "
              + "M2.5 9.25 L6.75 9.25 L6.75 13.5 L2.5 13.5 Z M9.25 9.25 L13.5 9.25 L13.5 13.5 L9.25 13.5 Z",
        list: "M2.5 4 L2.6 4 M5.5 4 L13.5 4 M2.5 8 L2.6 8 M5.5 8 L13.5 8 M2.5 12 L2.6 12 M5.5 12 L13.5 12",
        columns: "M2 3 L14 3 L14 13 L2 13 Z M6 3 L6 13 M10 3 L10 13",
        sort: "M4.5 2.5 L4.5 13.5 M2 11 L4.5 13.5 L7 11 M9 4 L14 4 M9 8 L12.5 8 M9 12 L11 12",
        menu: "M2.5 4 L13.5 4 M2.5 8 L13.5 8 M2.5 12 L13.5 12",
        close: "M4.5 4.5 L11.5 11.5 M11.5 4.5 L4.5 11.5",
        plus: "M8 3 L8 13 M3 8 L13 8",
        hidden: "M1.75 8 Q8 2 14.25 8 Q8 14 1.75 8 Z M8 6 A2 2 0 1 1 7.99 6"
    })

    width: 16
    height: 16

    Shape {
        anchors.fill: parent
        preferredRendererType: Shape.CurveRenderer

        ShapePath {
            strokeColor: icon.color
            strokeWidth: 1.5
            fillColor: Theme.none
            capStyle: ShapePath.RoundCap
            joinStyle: ShapePath.RoundJoin
            PathSvg { path: icon.drawings[icon.name] ?? icon.drawings.folder }
        }
    }
}
