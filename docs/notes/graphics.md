# anti.graphics

The design of the module, by the rules `LIB-16` to `LIB-26` and `LIB-34`
to `LIB-36` of `docs/v2-spec.md`. `anti.math`, which the module uses, is designed in
`docs/notes/math.md`.

## Intent

A program draws with `import anti.graphics;` and nothing else. It names no
pixel size, colour depth or pixel format and needs no manifest entry. The same
program looks the same on a laptop, a 4K monitor, a portrait screen and a
display without HiDPI, on all six targets. The one size a program may name is
that of its window when it opens, in screen points, by Eddie's decision of
2026-11-09. Drawing stays in units of the square.

Eddie's rule for the design: stay close to what raylib offers. Every part
below names the raylib function or concept it stands on. A program that knows
raylib reads it at once, and one that needs more imports `anti.raylib`.

No raylib type stands in a `pub` signature, which the test
`graphics_signatures` checks. A window, a texture and a font are structs that
hold a handle, as `docs/notes/handles.md` states it.

## The first program

```anti
import anti.graphics.{xy};

fn main() -> int
{
	let w = graphics.open("Hello") catch fatal;
	for f in w.frames() {
		f.clear(graphics.RAYWHITE);
		f.circle(xy(0.5, 0.5), 0.25, graphics.PINK);
	}
	return 0;
}
```

- `graphics.open` is `SetConfigFlags` and `InitWindow`. It may fail with
  `graphics.NoDisplay` on a machine without one.
- `for f in w.frames()` is raylib's loop. Each turn is one `BeginDrawing` and
  `EndDrawing`, and the loop ends when `WindowShouldClose` says so. State that
  lives across frames is an ordinary local of `main`.
- The end of the loop is `CloseWindow`. After a `break`, `w.close()` or the end
  of the program closes the window.

## The window

`graphics.Window` is a struct of seven config flags of raylib and a size, each
with a default, so a literal names only what it changes:
`Window { vsync: false }`. `w.start(title)` opens it, and `graphics.open(title)`
is `Window { }` and `start`. The defaults:

- two thirds of the monitor, from `GetMonitorWidth` and `GetMonitorHeight`,
  unless `width` and `height` name the size in screen points, the unit of the
  window sizes of macOS and of `InitWindow`. A field left out keeps two
  thirds of the monitor on its axis, and a size larger than the monitor
  takes the size of the monitor;
- `FLAG_WINDOW_RESIZABLE`, `FLAG_WINDOW_HIGHDPI`, `FLAG_VSYNC_HINT` and
  `FLAG_MSAA_4X_HINT` on;
- `fullscreen`, `maximized` and `borderless` off. The module gives raylib the last
  two after `InitWindow`, when the window has its size, so the window comes back to
  that size when it leaves either state;
- Escape closes, as raylib's default exit key.

A copy of an open window names the same one. A program has one window at a
time, since raylib holds one, and `start` fails while a window is open. Every
other call on a window that is not open ends the program with
"stale handle in `Window.time`", but for the sizes below.

The window carries four more functions of raylib under their own names without
the prefix: `w.time()` is `GetTime`, `w.frame_time()` is `GetFrameTime`,
`w.set_target_fps(n)` is `SetTargetFPS` and `w.toggle_borderless()` is
`ToggleBorderlessWindowed`.

raylib keeps the flags that a program gave its `SetConfigFlags` before the
window opens. A program reaches the flags that `Window` leaves out that way,
through `anti.raylib`. One that asks for `FLAG_WINDOW_HIDDEN` gets a window that
stays hidden, which the tests of the suite use.

raylib also keeps the flags of a window that closed, and of one that the system
refused. The module takes them away, and leaves those the program gave raylib before
the window opened. So each window has the flags of its fields and those of the
program. A close first makes the window transparent, so the switch back does not
show. `ClearWindowState` then takes `vsync`, `resizable`, `fullscreen`, `borderless`
and `minimized` away. The others go after `CloseWindow`: `highdpi`, `msaa`,
`maximized` and the flag of a window without the focus.

No function of raylib takes `highdpi` or `msaa` away. `src/rt/raylib_core.c`
includes `rcore.c` of the release and adds `anti_rt_raylib_clear_flags`, and
libraylib is built from that file in the place of `rcore.c`. The source of raylib
stays as released. `anti.raylib` does not hold the function, since no header of
raylib names it. T921 of `docs/audit/tests-findings.md`. A program of `anti.graphics`
cannot link a raylib archive of its own, since `rcore.o` of ours holds the added
function. That is intended, by answer 2 of "Answers of 2026-12-28" in
`docs/v2-decisions.md`.

raylib takes `FLAG_WINDOW_MAXIMIZED` away itself before it makes the window. One that
the program gave is lost where GLFW starts but the window or its context fails.

raylib keeps the address of a title past `CloseWindow` and reads it at the next
`InitWindow`. The module hands it a copy and frees that one when the next title
takes its place.

Four functions give sizes in points, as `int`, for a program that chooses
the size of its window or lays out by the screen:

- `w.monitor_width()` and `w.monitor_height()` are `GetMonitorWidth` and
  `GetMonitorHeight` of the current monitor. raylib reads the monitors after
  `InitWindow` alone, so the first of them before `w.start(title)` opens the
  window hidden, with the flags the fields of `w` hold then. `start` gives it
  its title, its size and its place, and shows it. A flag field changed
  after that query makes `start` fail with a text that names the field, by
  Q2 of "Answers of 2026-11-09, second set" in `docs/decisions.md`.
  `width` and `height` are no flags, and a program sets them after the
  query, as `half()` below does. The hidden window is the one of the program,
  so the next `start` opens it, whichever `Window` asked.
- `w.screen_width()` and `w.screen_height()` are `GetScreenWidth` and
  `GetScreenHeight`, the size of the window now. They give 0 before the
  window opens.

A window half the size of the monitor:

```anti
fn half()
{
	let w = graphics.Window { };
	w.width = w.monitor_width() / 2;
	w.height = w.monitor_height() / 2;
	w.start("Half") catch fatal;
	for f in w.frames() {
		f.clear(graphics.RAYWHITE);
	}
}
```

A window with `highdpi: false` works in points. On a Retina Mac GLFW reports
the framebuffer of a new window in pixels until the window has drawn. raylib
6.0 took that doubled size at the first change of the size, and the window
drew at twice its size, T217 of `docs/audit/tests-findings.md`. Such a window
now draws frames while it is hidden until raylib holds its points.

## Coordinates: the unit square

Every position and size is in units of the square. The square runs from 0.0
to 1.0 on both axes. It is the largest square that fits the window. It stands
in the centre and is always fully visible. raylib does this already through
`Camera2D`. Its offset centres the square. Its zoom is the number of pixels
in one unit, the shorter side of the render size.

- y points down and the origin is the top left of the square, as in raylib.
  A rotation is in degrees and turns clockwise, as in `DrawRectanglePro`.
- A circle is round on every window, because one unit is the same length on
  both axes.
- A window wider than high shows more than the square at the left and the
  right, a portrait window shows more above and below. A 16:9 window shows x
  from -0.389 to 1.389. `f.bounds` gives the visible rectangle, for a
  background or an element anchored to an edge.
- `f.pixel` is the length of one physical pixel in units, for a line of
  exactly one pixel. Text sizes are in units too, so text scales with the
  window.

The pixel size of the window, the HiDPI factor of the monitor and a resize
change none of the numbers a program writes.

## Colour

`Color` is raylib's: four `u8`, red, green, blue and alpha, in sRGB. The
program never sees a pixel format or a colour depth. raylib converts to what
the display takes.

- raylib's named colours are constants of the module: `PINK`, `LIME`,
  `RAYWHITE` and the rest.
- `graphics.hex(0xFF1493FF)` is `GetColor` and `graphics.hsv(h, s, v)` is
  `ColorFromHSV`.
- `c.fade(0.3)` is `Fade`, `a.lerp(b, t)` is `ColorLerp` and `c.brightness(k)`
  is `ColorBrightness`. Each takes its colour by address, and a constant has
  none. A program binds a named colour to a local first, as `branch` below does.

## Shapes

Each is a `Draw` function of raylib under its name without the prefix, with
its positions and sizes in units: `clear`, `rect`, `rect_lines`,
`rect_gradient_v`, `circle`, `circle_gradient`, `circle_lines`, `ellipse`,
`line` with a thickness as `DrawLineEx`, `triangle`, `poly`, `text` and
`texture`. raylib's counter-clockwise rule for triangles on the screen
holds inside the module, so a triangle of the program fills whatever order its
corners take. A circle has the sides that raylib gives its radius in pixels.

raylib keeps the vertices of the shapes in a buffer until the frame ends or the
buffer is full, and `ClearBackground` clears at once. `clear` therefore calls
`rlDrawRenderBatchActive` first, so that the colour covers what the program drew
before it. `DrawCircleSector` gives a radius of 0.0 or less the radius 0.1, and
the other round shapes draw a negative radius as a positive one. The module draws
none of them for such a radius. Both show on a window alone, so the tests
`std_graphics_clear_covers_the_shapes` and `std_graphics_no_radius_draws_no_<shape>`
read the calls from the LLVM IR.

## Transforms

`f.move(x, y)`, `f.turn(degrees)` and `f.scale(k)` return a new canvas whose
unit square is the old one moved, turned or scaled. They stand on the matrix
of rlgl, `rlTranslatef`, `rlRotatef` and `rlScalef`, which raylib applies to
every vertex as it batches. A canvas is a small value, so recursion gives
each call its own frame of reference, and nothing is pushed by hand or
allocated. `square(color)` fills the unit square of a canvas. The Pythagoras
tree is then:

```anti
fn branch(c: graphics.Canvas, level: int, a: f32)
{
	let pink = PINK;
	c.square(pink.lerp(LIME, level as f32 / LEVELS as f32));
	if level == LEVELS { return; }
	let r = a * math.DEG2RAD;
	let left = c.turn(-a).scale(math.cos(r)).move(0.0, -1.0);
	branch(left, level + 1, a);
	branch(left.move(1.0, 1.0).turn(90.0).scale(math.tan(r)).move(0.0, -1.0),
		level + 1, a);
}
```

A canvas's square stands on its bottom edge. The left child stands on the
first part of the top edge of its parent, turned up by `a` degrees. The right
child stands on the rest, turned a quarter further.
The test `std_graphics_tree` checks the geometry of this sketch over the
recorder below at 30, 45 and 60 degrees.

## Text, fonts and images

- `f.text(at, size, f"Score {score}", color)` is `DrawTextEx` with raylib's
  default font. `f.text_ex(font, at, size, f"...", color)` writes in a font of
  the program.
- The text is a `Format` of `anti.lang`, or a `str`. The canvas writes it into a
  buffer that the window holds and uses again, as raylib's `TextFormat` does.
  The buffer is the private class `FrameText`, and the private `TextSink` is the
  `lang.Sink` that fills it. It has room for 255 bytes and never grows. When it
  is full, the module draws the whole characters in it and moves its pen on.
- The module places each character by the steps of `DrawTextEx`. The next line
  stands `size` below, where raylib would add two units of the square.
- `f.text_width(size, f"...")` and `f.text_width_ex(font, size, f"...")` measure a
  text with the walk that draws it, with a pen that draws nothing. A line ends at
  its last character, without the space that follows a character. Under
  `anti test` no font is there, and each character is half as wide as the text is
  high.
- An expression of an `f"..."` may write a text of its own. The outer one goes on
  where it was. One that closes the window makes the outer text a call on a stale
  handle.
- `Texture.load(path)` is `LoadTexture`, which keeps the transparency of the file.
  `f.texture(t, at, width, tint)` is `DrawTexturePro`. `Font.load(path, size)` is
  `LoadFontEx` for a TTF the program ships. Either load fails while no window is open.
- `unload()` gives a texture or a font back, and the end of the program does so
  for the rest. The graphics memory of a window ends with it. A texture of a
  closed window is therefore stale to a canvas, and `unload` still takes it. The
  glyphs of a font lie in the memory of the program, and `unload` frees them.
- A worker that ends the program closes the handles on its own thread. The module
  then frees nothing, since the main thread may still draw.

## Sprites

`Texture.sprite`, `Texture.part` and `Texture.frame` give a `Sprite`, a small value
that names a texture, a part of it in pixels and whether it is mirrored.
`f.sprite(s, at, width, tint)` is `DrawTexturePro` with that part. raylib mirrors a
part whose width or height is negative, and the module gives it one for `flip_x` and
`flip_y`. `f.texture` and `f.sprite` share the function `Canvas.draw`.

A cell holds whole pixels. The pixels that a grid leaves over stand at the right and at
the bottom of the image and in no cell. A cell has one pixel at least, which makes each
cell of the image of a recorder a square. A cell outside the grid fails an `assert`, and
a release build gives a sprite without a size, which draws nothing. A part that reaches
past the image shows the image again there, since raylib repeats a texture.

Under `msaa` a pixel is drawn where one of its four samples lies in the shape. raylib's
shader reads the image at the middle of the pixel. At a turned edge that can lie outside
the shape, and a turned cell then shows the cell beside it. Where the program
asked for `msaa`, the module therefore draws each frame with the shader `INSIDE`. It reads
the image at a place inside the shape.

- **Measured.** A cell 64 pixels wide was turned by 90 angles. It showed 46 pixels of its
  neighbour on average and 58 at most, and shows none now. 1000 sprites of one sheet stay one draw call.
  Upright between whole pixels, about 10 of 1000 draws still show a line of it, where
  raylib's own shader shows one in 820. The module gives raylib the coordinates of the
  program unchanged, and an empty pixel around each picture of a sheet rules the line out.
  Shapes, and texts and sprites on whole pixels, keep every pixel.
- **Text.** The default font of raylib changes where its pixels fall between those of the
  screen. Against the mean of 8 by 8 pixels the error fell in four of five texts and rose
  by 2 percent in the fifth. A font of a TTF file did not change.
- **Other systems.** raylib is built with OpenGL 3.3 on all six targets, and its own shader
  says `#version 330` as well. `INSIDE` and `CLAMP_TO_PART` are that shader with one
  change each. By answers 4 and 5 of "Answers of 2026-12-27" the library gets no other
  shader, and the two stay as close to raylib's as they can. They ran on macOS alone.
  The pixel tests `std_graphics_*` pass on Linux and on Windows, on a display, before a
  release for that system. A driver may take a shader and draw something else, which the
  way back to raylib's shader does not notice.
- **Its life.** The window loads the shader when it opens and unloads it at its end. A
  frame reserves nothing for it. Where the display does not take it, raylib's own shader
  draws.
- **Shader of the program.** `rl.BeginShaderMode` in a frame reaches `f.sprite` and every
  shape. After `rl.EndShaderMode` the rest of that frame uses raylib's shader, in which a
  turned cell shows its neighbour again. The next frame starts with `INSIDE`, also where
  the program set a shader before it.

`std_graphics_sprite_edges` checks this.

A message of a load names the file, "`ship.png` does not load", because a game loads many
and `catch fatal` prints the message alone.

Each function that loads an image reads the file into memory, and raylib decodes it from
there. `load` and `load_keyed` go by the end of the name, as raylib does.

raylib counts the bytes of a DDS from its header, in 32 bits. It reads as many without a
look at the length of the file. For the smaller sizes behind the image it takes a third
more. That is too little for a row and for compressed pixels. The display then reads past
the end of that memory. `dds_sizes` therefore counts the bytes of
every size first, and a file that ends before them does not load. It asks raylib for one
image that holds all sizes. `load` gives them to the display.

`load_keyed` makes one colour transparent. It leaves out the smaller sizes of a DDS, and it
takes no compressed pixels.

`load_indexed` makes one index of the palette transparent:

- raylib gives colours and no indexes. A palette may hold one colour twice, black for
  the background and black for the outline, so the colour does not tell the index.
- The module reads the file into memory and gives entry `index` there a colour that no
  other entry has. raylib decodes that copy, and the pixels with the new colour become
  transparent. raylib checks no checksum of a PNG, so the changed copy loads.
- The new colour has as much red as blue, since a BMP holds the blue first. It is
  never black, which raylib gives the pixels that a GIF does not draw.
- A PNG has a palette when its colour type is 3. For another type a palette is a
  suggestion, and the image counts as one without a palette.
- raylib takes all that stands between the header and the pixels of a BMP for its
  palette. The module does the same, up to the number that the bits of a pixel can name.
- raylib reads the early header of 12 bytes of a BMP wrongly and misses the last four
  entries. The module gives raylib a copy with 12 bytes more there. `load` and
  `load_keyed` do the same.
- A GIF may have a palette of its first frame, which is then the one that counts. The
  new colour is in neither palette of the file, since raylib fills what the frame leaves
  out with a colour of the other one.
- A pixel whose index the palette lacks has no colour in any reader, and raylib shows
  what it finds. The file is damaged then.

`loaded_image`, `indexed_image` and `keyed_image` do this without a window, and they are
private. `tests/CMakeLists.txt` writes a copy of the module as `opened.graphics`, in which
the three are `pub`, and `std_graphics_palette` reads the pixels they give. It makes each file
itself, cuts it off at every byte and changes every byte.
`std_graphics_sprite_pixels` reads the pixels of a hidden window.

## Images that a program paints

`Texture.make(width, height)` is `LoadRenderTexture`, and `t.paint(f)` calls `f`
between `BeginTextureMode` and `EndTextureMode` with a canvas of the image.
`WindowState.turn_to` and `turn_back` do the switch, and `draw_painted` draws the image.

- **Transparency.** The image holds its colours multiplied by their alpha. raylib's
  usual blending multiplies the alpha of a shape by itself, which leaves a quarter of
  a shape of half alpha in an empty image. While the program paints, the alpha counts
  once, through `rlSetBlendFactorsSeparate`. The image is drawn with
  `BLEND_ALPHA_PREMULTIPLY` and with its tint multiplied by its alpha. `clear` on an
  image multiplies its colour as well.
- **Orientation.** The rows of a render texture stand from the bottom up. The module
  counts a part from the other side and turns it over when it draws, so `part`,
  `frame`, `flip_x` and `flip_y` work as for an image of a file.
- **The state around a `paint`.** `EndTextureMode` sets the viewport and the projection
  of the window again, and leaves out the camera of the frame. The module keeps the
  matrix of rlgl from before and sets it again. Inside another `paint` it turns to that
  image first. raylib binds the window when it makes or unloads an image, so the module
  then binds the image that is being painted again.
- **Canvases.** A canvas holds the number of its `paint`, 0 for that of the window, and
  the window holds the number of the one that runs. One compare for each shape tells
  whether they agree. The canvas of a `paint` that ended is stale. The canvas around a
  `paint` that runs stops the program with a message of its own.
- **Edges.** A render texture has one sample for each pixel, so `msaa` does not reach
  its shapes. In a window with `msaa` the image therefore holds 2 by 2 pixels for each
  one that a program sees. `TEXTURE_FILTER_BILINEAR` gives their mean when the image is
  drawn at its own size. The field `msaa` of the window decides, and not a flag that
  the program gave raylib. Where the display does not take the doubled size, the image
  holds one pixel for each.
  `TextureState.samples` holds the number, and `sprite`, `part`, `frame`, `c.pixel` and
  `c.bounds` count without it.
- **What stands beside a part.** The filter mixes a pixel at the edge of a part with the
  one beside it. That one belongs to another cell or to the opposite edge. Under `msaa` a pixel at a
  turned edge also reads the image outside the part. The shader `CLAMP_TO_PART` keeps
  each place within the middles of the outermost pixels of the part. A part that reaches
  past the image shows it again, as for an image of a file. The first `make` of a window
  loads the shader, and the end of the window unloads it. Where the display does not take
  it, raylib's own shader draws the image, and the neighbours show.
- **Measured.** A circle 256 pixels wide was painted and drawn directly on a hidden
  window with `msaa`. The two differ in 320 pixels, by 34 at most in a channel and by 27
  on average. With one pixel for each they differed in 564, by 68 and 47. Lines at an
  angle went from 169 and 85 to 62 and 27. Straight edges and a text on whole
  pixels do not differ. That holds where the image stands on whole pixels of the screen.
  Between them its pixels are mixed as well, and every edge is softer. A text whose
  pixels fall between those of the screen has soft edges in the image and hard, uneven ones when it is drawn directly.
- **Memory.** Colour and depth take 8 bytes for each pixel of the image, so 32 bytes for
  each one that a program sees with `msaa`.
- **Cost.** raylib sends the shapes that wait when the target or the blending changes.
  Each `paint` and each painted image that is drawn takes draw calls of its own.
- **Blending and shader of the program.** raylib does not tell what a program set with
  `BeginBlendMode` and `BeginShaderMode`. A `paint` ends the blending, and the drawing
  of a painted image ends both. The shader is `INSIDE` afterwards under `msaa`. `rl.EndBlendMode()` inside a `paint` leaves raylib's
  usual blending for the rest of it, in which the alpha of a shape counts twice.
- **Scissor of the program.** `rl.BeginScissorMode` holds for every target. One that is
  on during a `paint` cuts the image as well, at the pixels that it names.
- **Failures.** raylib gives a render texture that the display refused as well, so
  `make` asks `rlFramebufferComplete`. The size in pixels is checked first, where it is
  no `int` yet.

`std_graphics_paint_pixels` and `std_graphics_paint_points` compare shapes drawn
through an image with the same shapes drawn directly, pixel by pixel.
`std_graphics_paint_smooth` measures the edges under `msaa` and looks for the colour of
the neighbour of a cell. `std_graphics_no_shader` draws an image without the shader.
`std_graphics_paint_closed` closes the window inside a `paint`.

## Input

raylib's functions under their names without the prefix, positions in units
of the square: `w.key_pressed(Key.F)`, `w.key_down`, `w.key_released`,
`w.mouse()`, `w.mouse_pressed(Mouse.LEFT)`, `w.mouse_down`, `w.mouse_wheel()`
and `w.gamepad_button_down(0, Pad.A)`. `Key`, `Mouse` and `Pad` are enums of
the module with raylib's values.

## Testing

Under `anti test` a window opens over a recorder and not on the screen. The
runner names each test to the runtime before it calls it. The module asks the
runtime through `anti_rt_test_is_running`, which gives the number of the test
or 0. The recorder stands for a monitor
of 1920 by 1080 points, and a window opens at the size it asks for within that
monitor, or at 1280 by 720. It runs one frame of 1/60 of a second with every key
up.

`graphics.recorded()` gives the calls of the last frame as a `[]graphics.Call`,
and `graphics.count(shape)` counts one kind. Both hold after the window closed,
until the next frame. A call has its `shape`, the point `at`, its `size` and its
`color`, in units of the square of the frame with the canvas applied. `thick` holds
how thick a line and the edges of a rectangle are, and `second` the second colour of a
gradient. The record
has room for 65536 calls. A call past it is counted and not kept.

```anti
tests
{
	fn the_tree_draws_every_square()
	{
		let w = graphics.open("Tree") catch fatal;
		for f in w.frames() {
			branch(f, 0, BASE_ANGLE);
		}
		let squares = graphics.count(graphics.Shape.Square);
		assert(squares == SQUARES);
	}
}
```

`graphics.painted()` gives the calls of every `paint` since the window opened, in units
of the square of the image. They stand in a record of their own, which `Texture.make`
makes, so `recorded` and `count` stay those of the frame. `make` gives an image of the
pixels that it would have in the window of the recorder.

A program of the suite calls `anti_rt_test_running` itself, as the runner does,
and so prints what it draws. `std_graphics_window_points` and
`std_graphics_input` open a hidden window of raylib, read the pixels of a frame
and play events. `std_graphics_text` compares each text with the one that raylib
draws as a whole, and four widths with `MeasureTextEx`. Its font is Anonymous Pro of
the pinned raylib source.

## Rules the module keeps

- No allocation in a frame. `frames`, `Canvas`, the text and every shape
  allocate nothing after the window opens.
- `open` is called from the main thread, which macOS requires, and refuses
  any other thread. So do `Texture.load`, `Texture.make` and `Font.load`, and
  `paint` stops the program there.
- All six targets build every example of this page, and the tests over the
  recorder run on every host.
- 3D, cameras and shaders are not part of it. A program
  imports `anti.raylib` for them. Sound is `anti.audio`, `docs/notes/audio.md`,
  and each frame fills its music.
