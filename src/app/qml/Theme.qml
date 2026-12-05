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
// made from them.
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
    // How light a colour is to the eye (WCAG's relative luminance), 0 to 1.
    function luminance(c) {
        const linear = v => v <= 0.03928 ? v / 12.92 : Math.pow((v + 0.055) / 1.055, 2.4)
        return 0.2126 * linear(c.r) + 0.7152 * linear(c.g) + 0.0722 * linear(c.b)
    }
    // A colour as the screen draws it: each channel rounded to one of 256 steps.
    function drawn(c) {
        return Qt.rgba(Math.round(c.r * 255) / 255, Math.round(c.g * 255) / 255,
                       Math.round(c.b * 255) / 255, c.a)
    }
    // WCAG's contrast ratio of two colours, 1 to 21.
    function contrast(a, b) {
        const la = luminance(a)
        const lb = luminance(b)
        return (Math.max(la, lb) + 0.05) / (Math.min(la, lb) + 0.05)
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

    // Surfaces: the sidebar, the header and the files are one surface, set apart by a thin line
    // beside the sidebar and under the header.
    readonly property color window: background
    readonly property color content: background
    readonly property color sidebar: background
    readonly property color header: background
    readonly property color divider: mix(background, foreground, 0.12)
    // The status line over the bottom of the files: the page, nearly opaque.
    readonly property color statusLine: withAlpha(background, 0.92)

    // Text. Secondary text is made from the background and the text so that it reads (4.5 : 1)
    // on every surface; the fainter one only for text of 14 px and more and capital headings.
    readonly property color text: foreground
    readonly property color textMuted: Appearance.textMuted
    readonly property color textFaint: Appearance.textFaint
    // Text on the accent colour (a chosen button). (QML reads a property named on... as a signal
    // handler, so these are named ...Label.)
    readonly property color accentLabel: light ? lighterBackground : darkerBackground

    // The one colour that marks what is active or chosen, and a soft wash of it.
    readonly property color accentSoft: mix(background, accent, 0.2)

    // Rows: the one under the cursor (menus, lists of choices), and the one under the mouse.
    readonly property color cursorRow: selection
    // The files: a selected row, tile or column row, and the cursor's, filled alike, with a
    // stripe on the left (a ring on the cursor's inside a selection of two or more).
    readonly property color selectedRow: Appearance.selectedRow
    readonly property color selectedStripe: Appearance.selectedStripe
    readonly property color selectedText: Appearance.selectedText
    // The tree's open and close mark: seen on any row, quieter than the names; the accent under
    // the pointer.
    readonly property color treeMark: Appearance.treeMark
    readonly property color treeMarkHover: Appearance.treeMarkHover
    readonly property color hoverRow: mix(background, foreground, 0.05)
    // The cursor in a column the keys are not in (columns view).
    readonly property color restingRow: mix(background, foreground, 0.085)
    // The sidebar's place shown: a wash of the accent, with no stripe.
    readonly property color placeRow: mix(background, accent, 0.16)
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
    // The progress strip's track: a fifth of the way to the text, more where that does not
    // stand out at 1.5 : 1 on the page.
    readonly property color track: {
        for (let t = 0.2; t <= 1; t += 0.02) {
            const c = drawn(mix(background, foreground, t))
            if (contrast(c, background) >= 1.5)
                return c
        }
        return foreground
    }
    // The outline of a quiet button on the page (Stop, Dismiss): the background moved toward
    // the text, in steps of 0.05, until it stands out at 3 : 1.
    readonly property color outline: {
        for (let t = 0.2; t <= 1; t += 0.05) {
            const c = mix(background, foreground, t)
            if (contrast(c, background) >= 3)
                return c
        }
        return foreground
    }
    // The error band: a wash of the danger colour.
    readonly property color dangerWash: mix(background, danger, 0.14)
    readonly property color button: lighterBackground
    readonly property color buttonHover: mix(lighterBackground, foreground, 0.09)
    readonly property color buttonPressed: mix(lighterBackground, foreground, 0.15)
    readonly property color notice: mix(background, yellow, 0.14)
    readonly property color noticeText: yellow
    readonly property color warning: yellow
    readonly property color danger: red
    // The label on a button filled with danger.
    readonly property color dangerLabel: Appearance.dangerLabel
    // Under a dialog: the files behind it darkened, so the card stands off them. A third (light
    // themes) or a half (dark ones) of black, more where the background is so dark that this would
    // hardly show: at least 1.22 : 1 against the page as it was, up to black.
    readonly property real scrimAlpha: {
        const before = luminance(background)
        for (let alpha = light ? 0.32 : 0.5; alpha < 1; alpha += 0.02) {
            const after = luminance(Qt.rgba(background.r * (1 - alpha), background.g * (1 - alpha),
                                            background.b * (1 - alpha), 1))
            if ((before + 0.05) / (after + 0.05) >= 1.22)
                return alpha
        }
        return 1
    }
    readonly property color scrim: Qt.rgba(0, 0, 0, scrimAlpha)
    // The soft shadow a dialog card casts.
    readonly property color shadow: Qt.rgba(0, 0, 0, light ? 0.12 : 0.25)
    readonly property color card: lighterBackground
    readonly property color cardBorder: mix(lighterBackground, foreground, 0.14)
    // Text on a card that has to read at 7 : 1 (a tooltip).
    readonly property color cardText: Appearance.cardText
    // A link on a card (a toast's Undo): the accent, moved toward the text in steps of 0.05 until
    // it reads at 4.5 : 1 on the card.
    readonly property color cardLink: {
        for (let t = 0; t <= 1; t += 0.05) {
            const c = mix(accent, foreground, t)
            if (contrast(c, card) >= 4.5)
                return c
        }
        return foreground
    }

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

    property int headerHeight: 44
    property int rowHeight: 30
    property int iconSize: 16
    property int indent: 18
    // The list's columns: its header's height, and the size and date columns' widths.
    property int columnHeaderHeight: 28
    property int sizeColumn: 96
    property int dateColumn: 110
    // The status line over the bottom of the files, and the room the list keeps under its
    // last row so the line never covers it.
    property int statusLineHeight: 24
    // The README's text is at most this wide, as on a page.
    property int readableWidth: 860
    // The narrowest grid tile (the grid's own sizes follow Thumbnail size), used as the least
    // width of names and columns.
    property int tileWidth: 112
    // The sidebar's, the details pane's and the columns' widths come from the browser
    // (PaneWidths); this is how wide the grip on their dividers is.
    property int dividerGrip: 7
    // The accent stripe beside the row under the cursor, and the focus ring.
    readonly property int stripe: 2
    readonly property int focusWidth: 2
    // The bottom slot of the files: the error band, the progress strip, a toast or the status
    // line, one at a time.
    property int slotHeight: 40
    property int buttonHeight: 32
    property int dialogWidth: 480
    // A note after an action (a toast), at the bottom of the files.
    property int toastHeight: 36
    readonly property int toastTime: 6000
    // What appears and leaves (a popover, a toast) fades this long.
    readonly property int appear: 120
    // The menu bar and its menus.
    property int menuBarHeight: 28
    property int menuWidth: 240
    property int menuRowHeight: 30
    property int menuPadding: 4
}
