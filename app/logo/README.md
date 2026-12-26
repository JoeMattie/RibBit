# The logo and the icon

The frog and the letters were drawn for this project, square by square, and are not taken from anywhere else.

The licence of the code does not cover them or the name RibBit. [NOTICE](../../NOTICE) says who may use them.

The drawings are final. Do not redraw, recolour or change them, and put nothing behind them but one plain colour: clean, no noise.

| File | Use it for |
|---|---|
| `ribbit-frog-slots.svg` | The icon where the frog is 64 pixels or larger. It is made of slots with gaps between them |
| `ribbit-frog.svg` | The icon where the frog is smaller. The same frog without gaps |
| `ribbit-logo-slots-on-dark.svg`, `ribbit-logo-slots-on-light.svg` | The logo, at every size |
| `ribbit-logo-on-dark.svg`, `ribbit-logo-on-light.svg` | The same logo without gaps. The app does not use it |
| `AppIcon.icns`, `RibBit.ico` | The icon of the Mac app and of the Windows app. Made from the two frogs |

`python3 app/logo/make_icons.py` makes both icon files again. It draws each size on whole pixels, so that nothing blurs. The results are committed, so a build needs nothing extra, and the test `app_icons` compares them with what the script draws.

- **On Windows** the icon is the frog alone. `icon.rc` puts it into the program.
- **On the Mac** the frog stands on a plain black tile. Its colour is one line in the script. macOS 26 and later put a grey, shaded tile behind any icon that has none, and shrink the frog to fit on it. At 16 and 32 pixels on a screen that is not sharp they always do so, which leaves a thin grey ring around ours.
- **In the app** `app/about/Logo.cpp` draws the logo. A square and its gap together cover whole pixels. The gaps stay as thin as in the drawing, 0.075 of a square, so on most screens they only make the edges of the squares darker.
