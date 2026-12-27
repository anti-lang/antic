# The batch with the sprites and the manual in plain language

This batch follows `2026-12-26-v2-keep-memory-coding.md`. An expert accepted each step
of the code before its merge.

## What was built

- The programmer's manual is rewritten in plain language, all 31 pages. The introduction
  opens with the reasons to learn Anti and compares it with Java, C and C++.
- Sprites from an image file, `LIB-34` and `LIB-35`: a whole image, a part or a cell of a
  sheet, also mirrored. One index of the palette is transparent, index 0 unless the
  program names another. Only the pixels with that index vanish, not others of the same
  colour. It works for PNG, BMP and GIF.
- Images that a program draws itself, `LIB-36`: `Texture.make` and `paint`. Their edges are
  smooth where the window has `msaa`.
- `graphics.Call` holds the thickness of a line and the second colour of a gradient.
- `Texture.load` checks a DDS file before raylib reads it, and reads a BMP with the
  12-byte header right. The message of a failed load names the file.
- A pattern in the hole of a format needs no import (T1751), and a message names a type
  that only a hole spells (T1752).

## Choices to review

- raylib draws a sprite with the coordinates of the program, by answer 3 of "Answers of
  2026-12-27". Upright between whole pixels, about 10 of 1000 draws show a line of the
  next cell. An empty pixel around each picture of a sheet rules it out.
- A window with `msaa` draws its frames with a shader that keeps the next cell out of a
  turned one. The default font changes a little between whole pixels.
- The other choices stand as provisional lines under `LIB-26` and `LIB-34` to `LIB-36` in
  `docs/v2-decisions.md`.

## Open

- The two shaders of `anti.graphics` ran on macOS alone. `docs/notes/graphics.md` says
  what to check on another system before a release.
- raylib swaps red and blue in the background of a GIF whose first picture is smaller
  than the image.
- A picture with a very large size in its header takes 16 bytes of memory for each pixel
  while `load_indexed` reads it.
- Nobody has looked at the example programs of the new sections on a screen yet.
