# The Faira icon

`share/faira.svg` is the Faira icon: a filing drawer seen from the front, with three hanging files
whose tabs step across the top, a label card and a pull. The PNG sizes under `share/icons/hicolor/`
(16, 22, 24, 32, 48, 64, 128, 256 and 512 pixels) are rendered from it:

    for s in 16 22 24 32 48 64 128 256 512; do
        rsvg-convert -w $s -h $s share/faira.svg -o share/icons/hicolor/${s}x${s}/apps/faira.png
    done

The icon is covered by the same licence as the rest of the repository, MIT OR Apache-2.0.
