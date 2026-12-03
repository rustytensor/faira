// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (C) 2026 Marc Mironescu

import QtQuick
import QtQuick.Shapes

// The list's tree lines, in the style chosen (View > Tree Lines, L and Shift+L): from each
// open folder a guide runs down under its arrow and turns with a quarter circle into each of
// its items. They are worked out from the rows' depths, read in one call, not from the rows'
// items, since a guide crosses rows the list has not made. Placed in the list's content, where
// row i's top is at i * Theme.rowHeight.
Item {
    id: lines

    // The list; its model gives the rows.
    required property var view
    // Whether folders open in place: with the tree off there is nothing to join.
    property bool tree: true
    // off, quiet, graph or trace.
    property string style: "off"

    // What the drawing binds to: the lines' width, opacity and colours, and for trace the route
    // drawn over them. Quiet and trace need more of the colour on a light theme; graph colours
    // each level apart at one opacity.
    readonly property var spec: {
        switch (style) {
        case "graph":
            return { width: 1.5, opacity: 0.78, colors: [Theme.accent, Theme.magenta, Theme.cyan, Theme.orange], route: null }
        case "trace":
            return { width: 1, opacity: Theme.light ? 0.24 : 0.14, colors: [Theme.text],
                     route: { width: 1.5, opacity: 0.9, color: Theme.accent } }
        default:
            return { width: 1, opacity: Theme.light ? 0.30 : 0.18, colors: [Theme.text], route: null }
        }
    }

    // The row's sizes the lines are laid out from (FileRow places its parts by them).
    readonly property var sizes: [Theme.spacing, Theme.indent, Theme.rowHeight]
    // The radius of the turn from a guide into an item.
    readonly property int bend: 8

    x: 0
    y: 0
    z: 5
    width: view.width

    QtObject {
        id: built
        // For each row: its depth, whether it is a folder, the row it is in.
        property var depths: []
        property var folders: []
        property var parents: []
        // One per open folder with rows under it, in row order:
        // { row, depth, x, y0, y1, curves: [{ row, y, endX }] }.
        property var guides: []
        // The lines and the dots, one path for each colour of the style.
        property var paths: []
        property var dotPaths: []
        // Trace's route, from the top-level folder down to the cursor's row.
        property var route: []
        property string routePath: ""
        property string routeDotPath: ""
    }

    // Reads the rows in one call, unless the lines are off or folders do not open in place; a
    // row is in the last row seen one level up.
    function walk() {
        const model = view.model
        const outline = style !== "off" && tree && model ? model.outline() : null
        const depths = outline && outline.depths ? Array.from(outline.depths) : []
        const parents = [], last = []
        for (let row = 0; row < depths.length; ++row) {
            const depth = depths[row]
            const parent = depth > 0 ? last[depth - 1] : undefined
            parents.push(parent === undefined ? -1 : parent)
            last[depth] = row
        }
        built.depths = depths
        built.folders = outline && outline.folders ? Array.from(outline.folders) : []
        built.parents = parents
        layout()
    }

    // The guides, in row order, from the rows read last. A row at depth d has its arrow in an
    // item Theme.indent wide at left(d), the glyph centred, and its picture one indent further
    // in than its children's arrows.
    function layout() {
        const graph = style === "graph"
        const spacing = Theme.spacing, indent = Theme.indent, rowHeight = Theme.rowHeight
        const found = [], guideAt = []
        const paths = ["", "", "", ""], dotPaths = ["", "", "", ""]
        const depths = built.depths, folders = built.folders, parents = built.parents
        for (let row = 0; row < parents.length; ++row) {
            const parent = parents[row]
            if (parent < 0)
                continue
            const depth = depths[parent]
            const left = 1.5 * spacing + depth * indent
            const color = graph ? depth % 4 : 0
            let guide = guideAt[parent]
            if (!guide) {
                // 6 under the arrow's centre, on half a pixel so a 1 px line covers one column.
                const y0 = parent * rowHeight + rowHeight / 2 + 6
                guide = { row: parent, depth: depth, x: left + Math.floor(indent / 2) + 0.5, y0: y0, y1: 0, curves: [] }
                guideAt[parent] = guide
                found.push(guide)
                // Graph marks where each guide starts, just under its top.
                if (graph)
                    dotPaths[color] += circle(guide.x, y0 + 2.5, 2)
            }
            const y = row * rowHeight + rowHeight / 2
            // A file's line stops 5 short of its picture. A folder's stops short of its arrow
            // glyph, centred in the arrow item one indent in; in graph 2 earlier, under its dot.
            const endX = folders[row] ? left + 1.5 * indent - (graph ? 9 : 7) : left + 2 * indent - 5
            guide.curves.push({ row: row, y: y, endX: endX })
            guide.y1 = y - bend
            paths[color] += curve(guide.x, y, endX)
            if (graph && folders[row])
                dotPaths[color] += circle(endX, y, 2.5)
        }
        for (const guide of found)
            paths[graph ? guide.depth % 4 : 0] += "M" + guide.x + " " + guide.y0 + "V" + guide.y1
        built.guides = found
        built.paths = paths
        built.dotPaths = dotPaths
        retrace()
    }

    // From a guide at x, a quarter circle from a bend above a child's centre line to a bend
    // along it, then level to its end.
    function curve(x, y, endX) {
        return "M" + x + " " + (y - bend) + "A" + bend + " " + bend + " 0 0 0 " + (x + bend) + " " + y + "H" + endX
    }

    // A dot of radius r at x, y as a closed path: two half circles.
    function circle(x, y, r) {
        return "M" + (x - r) + " " + y + "a" + r + " " + r + " 0 1 0 " + 2 * r + " 0"
            + "a" + r + " " + r + " 0 1 0 " + -2 * r + " 0Z"
    }

    // Trace's route: the cursor's row and the folders it is in, each one's guide drawn again
    // down to the next one's curve, and a dot at its end.
    function retrace() {
        const chain = []
        for (let r = view.currentIndex; spec.route && r >= 0 && r < built.parents.length; r = built.parents[r])
            chain.unshift(r)
        let path = "", end = null
        for (let i = 1; i < chain.length; ++i) {
            const guide = built.guides.find(g => g.row === chain[i - 1])
            end = guide ? guide.curves.find(c => c.row === chain[i]) : null
            if (!end)
                break
            path += "M" + guide.x + " " + guide.y0 + "V" + (end.y - bend) + curve(guide.x, end.y, end.endX)
        }
        built.route = end ? chain : []
        built.routePath = end ? path : ""
        built.routeDotPath = end ? circle(end.endX, end.y, 2.5) : ""
    }

    // Rows can change more than once in a turn (an opening removes rows a re-read listed before
    // inserting its own), so they are read once after.
    function reread() { Qt.callLater(walk) }
    // A new theme or new sizes lay the rows read last out again, without reading them.
    function relayout() { Qt.callLater(layout) }

    // A new style reads the rows again, since off reads none.
    onStyleChanged: reread()
    onTreeChanged: reread()
    onSpecChanged: relayout()
    onSizesChanged: relayout()
    Component.onCompleted: reread()

    Connections {
        target: lines.view.model
        function onRowsInserted() { lines.reread() }
        function onRowsRemoved() { lines.reread() }
        function onRowsMoved() { lines.reread() }
        function onModelReset() { lines.reread() }
        // A new sort order.
        function onLayoutChanged() { lines.reread() }
    }
    Connections {
        target: lines.view
        function onCurrentIndexChanged() { lines.retrace() }
        function onModelChanged() { lines.reread() }
    }

    // Strokes and dots, one path per colour, drawn opaque and given their opacity as a whole
    // layer: a curve leaves its guide along it, and translucent strokes would be darker where
    // they overlap.
    component Layer: Item {
        id: tile
        property real lineWidth: 1
        property var colors: []
        property var paths: []
        property var dotPaths: []
        // A style with one colour leaves paths 1 to 3 empty; they take it too.
        function color(i) {
            return colors[i % colors.length]
        }
        anchors.fill: parent
        // The software renderer loses a layer's contents above scale 1, so there the strokes
        // go without one, their joins slightly stronger.
        layer.enabled: visible && (GraphicsInfo.api !== GraphicsInfo.Software || Screen.devicePixelRatio === 1)
        Shape {
            // Back in the lines' own coordinates, where the paths are.
            y: -tile.parent.y
            preferredRendererType: Shape.CurveRenderer
            Stroke { path: tile.paths[0] || ""; strokeColor: tile.color(0); strokeWidth: tile.lineWidth }
            Stroke { path: tile.paths[1] || ""; strokeColor: tile.color(1); strokeWidth: tile.lineWidth }
            Stroke { path: tile.paths[2] || ""; strokeColor: tile.color(2); strokeWidth: tile.lineWidth }
            Stroke { path: tile.paths[3] || ""; strokeColor: tile.color(3); strokeWidth: tile.lineWidth }
            Fill { path: tile.dotPaths[0] || ""; fillColor: tile.color(0) }
            Fill { path: tile.dotPaths[1] || ""; fillColor: tile.color(1) }
            Fill { path: tile.dotPaths[2] || ""; fillColor: tile.color(2) }
            Fill { path: tile.dotPaths[3] || ""; fillColor: tile.color(3) }
        }
    }
    component Stroke: ShapePath {
        property alias path: svg.path
        fillColor: Theme.none
        capStyle: ShapePath.FlatCap
        joinStyle: ShapePath.RoundJoin
        PathSvg { id: svg }
    }
    component Fill: ShapePath {
        property alias path: svg.path
        strokeColor: Theme.none
        strokeWidth: -1
        PathSvg { id: svg }
    }

    // Only the part of the list in view is layered, so the textures stay small however long the
    // list; scrolling moves the paths, it does not build them again.
    Item {
        y: lines.view.contentY - lines.y
        width: lines.width
        height: lines.view.height
        Layer {
            visible: built.guides.length > 0
            opacity: lines.spec.opacity
            lineWidth: lines.spec.width
            colors: lines.spec.colors
            paths: built.paths
            dotPaths: built.dotPaths
        }
        Layer {
            visible: built.route.length > 0
            opacity: lines.spec.route ? lines.spec.route.opacity : 0
            lineWidth: lines.spec.route ? lines.spec.route.width : 1
            colors: [lines.spec.route ? lines.spec.route.color : Theme.none]
            paths: [built.routePath]
            dotPaths: [built.routeDotPath]
        }
    }
}
