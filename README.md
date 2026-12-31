# GREYTEST

A 4-level greyscale **CRT-style test card** for the **TI-92 Plus** (Motorola 68000 @ 10 MHz), written in C for TIGCC.

Think of the old broadcast pattern generators: crosshatch, circles, IRE step wedges, PLUGE, multiburst and flat fields. They are rebuilt here for a 240×128 LCD with real 4-shade greyscale.

The original screen is saved on launch and restored on exit.

---

## Specifications

| Item | Value |
|---|---|
| Target | TI-92 Plus (`USE_TI92PLUS`) |
| CPU | Motorola 68000 @ 10 MHz |
| Display | 240 × 128 monochrome LCD |
| Greyscale | 4 true shades (TIGCC gray library, two planes) |
| Apparent levels | 49, using 4×4 Bayer ordered dithering between adjacent shades |
| Labelled IRE steps | 13 (0, 8, 17, 25, 33, 42, 50, 58, 67, 75, 83, 92, 100) |
| Minimum AMS | 1.00 (`MIN_AMS 100`) |
| Toolchain | TIGCC / GCC4TI |
| Output | `greytest.9xz` |

### Native shades

| Shade | Luminance | IRE |
|---|---|---|
| Black | 0 | 0 |
| Dark grey | 16 | 33 |
| Light grey | 32 | 67 |
| White | 48 | 100 |

---

## Controls

| Key | Action |
|---|---|
| `ENTER` / `→` / `+` | Next page |
| `←` / `-` | Previous page |
| `1` – `6` | Jump directly to a page |
| `↑` / `↓` | Raise / lower the level (page 6 only) |
| `ESC` | Exit and restore the original screen |

---

## Screens

### 1. Master test card
The classic all-in-one card:
- 16 px crosshatch grid on a 33 IRE background
- Double-line outer circle and a smaller inner circle
- Title plate
- Centre 13-step IRE wedge
- Native 4-shade bar blocks on the left and right
- Double border to check the edges
![Master Card](media/01.jpg)

### 2. IRE step wedge
- 13-step luminance wedge with an IRE label under each step
- The four native shades as large labelled blocks
- **PLUGE** strips on black and on white, with near-black and near-white steps for setting brightness and contrast
![IRE Step Card](media/02.jpg)

### 3. Geometry
- 16 px grid with a bright centre cross
- Large and small centre circles, to check that they are round
- Corner target circles on grid intersections
- Full-screen diagonals
- Double border to check overscan and edges
![Geometry Card](media/03.jpg)

### 4. Gradients
- Two horizontal 49-level dithered ramps, one rising and one falling
- Vertical ramp
- Radial "spot" falloff
![Gradiant Card](media/04.jpg)

### 5. Resolution
- Vertical-line and horizontal-line multiburst at 16, 12, 8, 6, 4 and 2 px periods
- Checkerboards at 8, 4, 2 and 1 px
![Resolution Card](media/05.jpg)

### 6. Flat field
- The whole screen is filled with a single level.
- `↑` / `↓` steps through the 13 IRE levels (0–100).
- The current level is shown in a small label.
- Use it to check uniformity, contrast, ghosting and LCD response.

---

## Build

```bash
tigcc -Os -o greytest greytest_v100.c
```

Transfer `greytest.9xz` to the calculator, then run it from the HOME screen:

```
greytest()
```

---

## Notes

- **Mid-greys look swapped?** Set `SWAP_MIDTONES` to `1` near the top of the source and rebuild. Dark and light grey can differ between units and contrast settings.
- **Contrast:** greyscale rendering is sensitive to the LCD contrast setting. Adjust it with the PLUGE strips on page 2.
- **Dithered levels** are most visible on the gradient and IRE pages. The dither is a fixed 4×4 pattern, so you may see slight shimmer on some LCDs.

---

## License

Add your preferred license here.
