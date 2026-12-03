// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (C) 2026 Marc Mironescu

pragma Singleton

import QtQuick

// Every colour, size and spacing the window uses, by name. No other QML file holds a literal
// colour.
//
// The colours, the corner radius, the text size and the icons follow Appearance: the person's
// own colors.toml, else the current Omarchy theme, else Faira's built-in palette (Omarchy's
// Tokyo Night when dark, Catppuccin Latte when light), switched live. The theme's colours are
// mapped onto the window's roles in one place, the "Roles" section, and every other colour is
// made from them, the 3D graph's included.
QtObject {
    id: theme

    // "dark" or "light", as the theme says.
    readonly property string mode: Appearance.mode === "light" ? "light" : "dark"
    readonly property bool light: mode === "light"

    // A colour of the theme by its colors.toml name; Appearance gives every one of them.
    function themeColour(name) {
        return Appearance.colors[name]
    }
    // A colour `amount` (0 to 1) of the way from a to b.
    function mix(a, b, amount) {
        return Qt.rgba(a.r + (b.r - a.r) * amount, a.g + (b.g - a.g) * amount,
                       a.b + (b.b - a.b) * amount, a.a + (b.a - a.a) * amount)
    }
    function withAlpha(c, alpha) {
        return Qt.rgba(c.r, c.g, c.b, alpha)
    }

    // ---- The theme's colours, by their own names.
    readonly property color accent: themeColour("accent")
    readonly property color selection: themeColour("selection")
    readonly property color muted: themeColour("muted")
    readonly property color background: themeColour("background")
    readonly property color darkBackground: themeColour("dark_background")
    readonly property color darkerBackground: themeColour("darker_background")
    readonly property color lighterBackground: themeColour("lighter_background")
    readonly property color foreground: themeColour("foreground")
    readonly property color darkForeground: themeColour("dark_foreground")
    readonly property color lightForeground: themeColour("light_foreground")
    readonly property color brightForeground: themeColour("bright_foreground")
    readonly property color red: themeColour("red")
    readonly property color yellow: themeColour("yellow")
    readonly property color orange: themeColour("orange")
    readonly property color green: themeColour("green")
    readonly property color cyan: themeColour("cyan")
    readonly property color blue: themeColour("blue")
    readonly property color magenta: themeColour("magenta")

    // ---- Roles: what each part of the window is drawn in.
    // Nothing: a fill or border that is not there.
    readonly property color none: "transparent"

    // Surfaces, from the back of the window to the front.
    readonly property color window: background
    readonly property color content: background
    readonly property color sidebar: darkBackground
    readonly property color header: darkBackground
    readonly property color divider: mix(background, foreground, 0.11)

    // Text.
    readonly property color text: foreground
    readonly property color textMuted: darkForeground
    readonly property color textFaint: muted
    // Text on the accent colour (a chosen button).
    readonly property color onAccent: light ? lighterBackground : darkerBackground

    // The one colour that marks what is active or chosen, and a soft wash of it.
    readonly property color accentSoft: mix(background, accent, 0.2)

    // Rows: the one under the cursor, and the one under the mouse.
    readonly property color cursorRow: selection
    // The tree's open and close mark: seen on any row, quieter than the names; the accent under
    // the pointer.
    readonly property color treeMark: Appearance.treeMark
    readonly property color treeMarkHover: Appearance.treeMarkHover
    readonly property color hoverRow: mix(background, foreground, 0.05)
    // The cursor in a column the keys are not in (columns view), and the place shown.
    readonly property color restingRow: mix(background, foreground, 0.085)
    // The list view's table and the README box under it: their outline, and the band along the
    // top of each that says what it holds.
    readonly property color tableBorder: mix(background, foreground, 0.16)
    readonly property color tableHeader: mix(background, foreground, 0.04)
    // Links in the README and the parts of the path in the header.
    readonly property color link: accent
    // The ring drawn around whatever the keys are on (a button, a field).
    readonly property color focusRing: accent

    // Editing a name: the field.
    readonly property color field: darkerBackground

    // File operations: the progress strip, messages, and the question about a taken name.
    readonly property color strip: darkBackground
    readonly property color track: mix(background, foreground, 0.13)
    readonly property color button: lighterBackground
    readonly property color buttonHover: mix(lighterBackground, foreground, 0.09)
    readonly property color buttonPressed: mix(lighterBackground, foreground, 0.15)
    readonly property color notice: mix(background, yellow, 0.14)
    readonly property color noticeText: yellow
    readonly property color warning: yellow
    readonly property color danger: red
    readonly property color scrim: withAlpha(darkerBackground, light ? 0.45 : 0.63)
    readonly property color card: lighterBackground
    readonly property color cardBorder: mix(lighterBackground, foreground, 0.14)

    // File icons: folders in the accent's family, files by what they hold.
    readonly property color folder: mix(accent, foreground, 0.12)
    readonly property color folderTab: mix(accent, background, 0.25)
    readonly property var categoryColors: ({
        image: magenta,
        audio: orange,
        video: red,
        text: darkForeground,
        code: green,
        document: yellow,
        archive: mix(orange, muted, 0.5),
        file: muted
    })
    function categoryColor(category) {
        return categoryColors[category] ?? categoryColors.file
    }

    // The 3D graph, worked out from the theme by the graph library (GraphLook::paletteFor) and
    // read here from Appearance, so the window and `--print-theme` show the same colours: the
    // theme's background as its sky; its nodes, and the edges into them, coloured by top-level
    // folder along a ramp of the theme's cyan, magenta and yellow, each kept readable on the sky;
    // its stars bright on a dark sky and faint on a light one; labels in the theme's text colours.
    // A theme may set the graph's own keys (graph_background, graph_ramp_*, graph_edge,
    // graph_glow, graph_label, graph_style), which come first.
    readonly property var graphColours: Appearance.graph
    readonly property color graphBackground: graphColours.background
    readonly property color graphRampStart: graphColours.rampStart
    readonly property color graphRampMiddle: graphColours.rampMiddle
    readonly property color graphRampEnd: graphColours.rampEnd
    // Edges of the folder walked, and how strongly all edges are drawn.
    readonly property color graphEdge: graphColours.edge
    readonly property real graphEdgeAlpha: graphColours.edgeAlpha
    // Whether the edges to the top-level folders are drawn in graphEdge too (graph_edge given).
    readonly property bool graphTrunkInEdge: graphColours.trunkInEdge
    // The grid style's floor lines: the edge colour, lifted where it would not show.
    readonly property color graphFloor: graphColours.floor
    // Pulses along the edges, a flashing node's glow, and how strongly the glow under a pulse
    // is drawn.
    readonly property color graphPulse: graphColours.pulse
    readonly property real graphGlowAlpha: graphColours.glowAlpha
    // Stars and shooting stars.
    readonly property color graphStar: graphColours.star
    readonly property color graphLabel: graphColours.labelBright
    readonly property color graphLabelDim: graphColours.labelDim
    // The ring round the chosen node: the accent, as everything chosen in the window.
    readonly property color graphSelection: graphColours.selection
    // "galaxy" or "grid", as the theme's graph_style says.
    readonly property string graphStyle: graphColours.style
    // "dots", "trails" or "off", as graph_pulses says.
    readonly property string graphPulses: graphColours.pulses
    // "straight", "curved" or "circuit", as graph_edges says.
    readonly property string graphEdges: graphColours.edges
    // The tooltip and the button that floats over the graph.
    readonly property color graphPanel: lighterBackground

    // ---- Sizes, in logical pixels (Qt scales them for the screen).
    // The spacing scale: every gap and margin is one of these or a step of `spacing`.
    readonly property int spaceTiny: 2
    readonly property int spaceSmall: 4
    readonly property int spaceMedium: 8
    property int spacing: 12
    readonly property int spaceLarge: 18
    readonly property int spaceHuge: 24

    // Corner radii: the desktop's window rounding (Hyprland's, else 8) for every rounded panel,
    // dialog, button and field, and no more than 4 of it for small marks and rows.
    readonly property int radius: Appearance.radius
    readonly property int radiusSmall: Math.min(4, radius)

    // The type scale, drawn for Omarchy's base text size 12 and scaled with it.
    readonly property real fontScale: Appearance.fontScale
    readonly property int fontTiny: Math.round(11 * fontScale)
    readonly property int fontSmall: Math.round(12 * fontScale)
    readonly property int fontNormal: Appearance.fontNormal
    readonly property int fontLarge: Math.round(17 * fontScale)
    readonly property int fontTitle: Math.round(20 * fontScale)
    // Text files in the preview.
    property string monoFamily: "monospace"

    // Transitions stay short, so nothing ever waits on them.
    readonly property int quick: 90

    property int headerHeight: 52
    property int rowHeight: 30
    property int iconSize: 18
    property int indent: 18
    property int sizeColumn: 96
    property int dateColumn: 150
    // The README's text is at most this wide, as on a page.
    property int readableWidth: 860
    // Grid tiles and the columns view's columns.
    property int tileWidth: 112
    property int tileHeight: 104
    property int tileIcon: 44
    // The sidebar's, the details pane's and the columns' widths come from the browser
    // (PaneWidths); this is how wide the grip on their dividers is.
    property int dividerGrip: 7
    // The accent stripe beside the row under the cursor, and the focus ring.
    readonly property int stripe: 2
    readonly property int focusWidth: 2
    property int stripHeight: 58
    property int buttonHeight: 32
    property int dialogWidth: 460
    // The menu bar and its menus.
    property int menuBarHeight: 28
    property int menuWidth: 250
    property int menuRowHeight: 26
    property int menuPadding: 4
}
