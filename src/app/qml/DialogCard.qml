// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (C) 2026 Marc Mironescu

pragma ComponentBehavior: Bound

import QtQuick

// The card of a dialog: the card colour with a thin border, standing off the dimmed files behind
// it with a soft shadow (4 px down, 12 px across, drawn as layered rounded rectangles so it needs
// no shader).
Rectangle {
    id: card

    radius: Theme.radius
    color: Theme.card
    border.color: Theme.cardBorder
    border.width: 1

    // The shadow, under the card: each shade a little larger and fainter.
    Repeater {
        model: 4

        Rectangle {
            id: shade

            required property int index
            readonly property real spread: 3 * (shade.index + 1)

            z: -1
            x: -shade.spread / 2
            y: 4 - shade.spread / 2
            width: card.width + shade.spread
            height: card.height + shade.spread
            radius: card.radius + shade.spread / 2
            color: Theme.shadow
            opacity: 0.5 / (shade.index + 1)
        }
    }
}
