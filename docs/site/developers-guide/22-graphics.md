---
title: "Graphics"
description: "A window, shapes, colours, movement, input, text, images and transforms with anti.graphics, tests of a drawing without a window, and a complete game."
summary: "`anti.graphics` in steps: a window and the unit square, shapes and colours, movement with a fixed step, the keyboard and the mouse, text and fonts, images, a canvas that is moved and turned, tests without a window, what a frame does and costs, and one complete small game."
date: 2026-12-23T12:00:00+01:00
lastmod: 2026-12-23T23:00:00+01:00
draft: true
weight: 220
tags: [compilers, programming-languages]
keywords: [graphics, window, drawing, raylib, animation, input, text, images, game loop, game]
---

This chapter draws. It starts with an empty window and ends with a complete small game. The module is `anti.graphics`, and `import anti.graphics;` is all a program writes to use it. The package holds the library underneath, raylib, for all six targets, and the build links it. No option, no download and no set-up call is needed.

Each section adds one step and opens with "In short": what the step is for, a small program and its cost. Read those parts first if you are learning. The parts after them hold every rule, how the library works and its exact cost. [Chapter 23]({{% relref "23-audio" %}}) adds sound.

| You want to | Section |
|---|---|
| open a window and choose its size | [A window](#a-window) |
| draw a picture and choose its colours | [Shapes and colours](#shapes-and-colours) |
| let something move at one speed on every screen | [Movement with a fixed step](#movement-with-a-fixed-step) |
| react to the keyboard, the mouse or a gamepad | [Keys and mouse](#keys-and-mouse) |
| write a score or a menu | [Text and fonts](#text-and-fonts) |
| show a picture from a file | [Images](#images) |
| draw a thing at any place, size and angle | [Moving the canvas](#moving-the-canvas) |
| check a drawing without a window | [Tests of a drawing](#tests-of-a-drawing) |
| know what a frame does and costs | [A frame](#a-frame) |
| read a whole game | [A complete game](#a-complete-game) |

Four rules hold in the whole chapter. A position is a part of a square and never a pixel. Each frame draws the whole picture again. One thread, the main one, opens the window and draws. A frame allocates no memory.

The programs use structs of [chapter 8]({{% relref "08-structs-enums" %}}), arrays of [chapter 12]({{% relref "12-memory" %}}) and the `tests` blocks of [chapter 19]({{% relref "19-tests" %}}). Copy a program into a file with the name in its first line, such as `hello_window.anti`, and build it with `antic hello_window.anti`.

Many programs here end with a `tests` block, and `anti test flower.anti` runs the one of `flower.anti`. Under `anti test` no window opens. The drawing goes into a list that the test reads, so a test can print where a shape stands. [Tests of a drawing](#tests-of-a-drawing) describes that list.

## A window

### In short

A program opens a window, and a loop then runs once for each picture that the screen shows. Such a picture is a frame. The loop draws the frame from nothing, and it ends when the user closes the window. This program shows a pink circle on a light grey ground.

```anti built
//! name: hello_window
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

Build it with `antic hello_window.anti` and start `./hello_window`. The escape key or the close button ends it.

`f` is a `Canvas`, the thing you draw on, and each frame gives a new one. The window closes when the loop ends, so the program does not close it.

`xy(0.5, 0.5)` is the middle of the window, whatever its size is. `catch fatal` ends the program with a message where no window opens. A program that prints and reads lines needs no window, and `anti.io` of [chapter 1]({{% relref "01-getting-started" %}}) is enough for it.

Cost: raylib in the executable. The window makes its memory when it opens, and a frame allocates nothing.

### What you know

In C a window takes a library such as SDL, GLFW or raylib, its headers and its flags for the linker. Java has Swing and JavaFX, whose program hands control to an event loop and draws in callbacks. In all of them a position is a pixel, so a program looks different on every screen until it does the arithmetic itself.

### The feature

The parts of `hello_window` are these.

- `import anti.graphics.{xy};` makes `xy` visible without the name of its module. It makes `graphics` visible as well, as a plain import does.
- `graphics.open(title)` opens a window of two thirds of the monitor, in its centre.
- `for f in w.frames()` runs once per frame, as often as the screen shows one. `f` is the canvas of that frame, the value that has all the functions for drawing. What the body draws appears when the body ends.
- Each frame starts with `f.clear(color)` and draws everything again. What must live from one frame to the next is a variable before the loop.
- The end of the loop closes the window.

### The unit square

Every position and size is in units of a square. It is the largest square that fits the window, and it stands in the centre. Its top left corner is `(0.0, 0.0)` and its bottom right corner `(1.0, 1.0)`, so y points down. One unit is the same length on both axes, so a circle is round in every window.

A window that is wider than high shows more at the left and the right of the square. One that is higher than wide shows more above and below it. `f.bounds` is the rectangle of the whole window in the same units. `f.pixel` is the length of one pixel, for a line that is as thin as the screen allows.

The next module puts a badge into the top right corner of the window, and prints what three windows show.

```anti tested
//! name: corner
import anti.graphics.{Canvas, Rect, Window};
import anti.io;

pub fn badge(c: Canvas)
{
	let all = c.bounds;
	let side: f32 = 0.1;
	c.rect(Rect { x: all.x + all.width - side, y: all.y, width: side, height: side },
		graphics.GOLD);
}

fn show(width: int, height: int)
{
	let w = Window { width: width, height: height };
	w.start("Badge") catch fatal;
	for f in w.frames() {
		let b = f.bounds;
		badge(f);
		io.println(f"{width} by {height}: x {b.x:.2f} to {b.x + b.width:.2f}, y {b.y:.2f} to {b.y + b.height:.2f}");
	}
	let at = graphics.recorded()[0].at;
	io.println(f"the badge stands at {at.x:.2f}, {at.y:.2f}");
}

tests
{
	fn the_badge_stands_in_the_corner_of_every_window()
	{
		show(1280, 720);
		show(600, 900);
		show(500, 500);
	}
}
```

```text output
1280 by 720: x -0.39 to 1.39, y 0.00 to 1.00
the badge stands at 1.29, 0.00
600 by 900: x 0.00 to 1.00, y -0.25 to 1.25
the badge stands at 0.90, -0.25
500 by 500: x 0.00 to 1.00, y 0.00 to 1.00
the badge stands at 0.90, 0.00
ok corner.the_badge_stands_in_the_corner_of_every_window
anti test: 1 tests in 1 modules, 0 modules failed
```

The badge is at another place in units each time and always in the corner. Put what belongs to an edge at `f.bounds`, such as a score. Keep the game itself inside the square, which every window shows whole.

### The size and the flags

`graphics.open(title)` is short for `graphics.Window { }` and `start(title)`. A program that wants another window writes the literal and names what it changes.

```anti
import anti.graphics;

fn run() may fail
{
	let w = graphics.Window { width: 800, height: 600, resizable: false };
	try w.start("A fixed window");
	for f in w.frames() {
		f.clear(graphics.DARKBLUE);
	}
}
```

| Field | Default | Meaning |
|---|---|---|
| `width`, `height` | 0, which is two thirds of the monitor | the size in screen points, at most that of the monitor |
| `resizable` | `true` | the user may change the size |
| `vsync` | `true` | a frame waits for the screen |
| `highdpi` | `true` | the window has every pixel of a dense screen |
| `msaa` | `true` | edges are smoothed over four samples |
| `fullscreen` | `false` | the window takes the monitor for itself |
| `maximized` | `false` | the window opens maximized |
| `borderless` | `false` | the window has no border and the size of the monitor |

A point is the unit in which the system measures its windows. A dense screen, such as the Retina screen of a Mac, has two pixels per point on each axis.

`fullscreen`, `maximized` and `borderless` do not use `width` and `height`. A window that leaves `maximized` or `borderless` takes that size.

The size in points matters to the window alone. The drawing is in units of the square whatever the size is.

| Function of the window | Does |
|---|---|
| `start(title)` | opens the window, and may fail |
| `frames()` | gives the canvas of each frame to a `for` |
| `close()` | closes the window before the loop ends by itself |
| `time()` | gives the seconds since the window opened, as an `f64` |
| `frame_time()` | gives the seconds that the last frame took, as an `f32` |
| `set_target_fps(n)` | draws at most `n` frames a second |
| `toggle_borderless()` | switches to a borderless window of the size of the monitor, and back |
| `screen_width()`, `screen_height()` | give the size of the window in points, and 0 before it opens |
| `monitor_width()`, `monitor_height()` | give the size of the monitor in points |

A program may ask for the size of the monitor before it opens its window. That call opens the window hidden, with the flags that the fields hold then, and `start` shows it. Set `width` and `height` after the question, and every other field before it. `start` fails for a flag that changed in between, and its message names the field.

```anti
import anti.graphics.{Window};

fn half() -> Window may fail
{
	let w = Window { resizable: false };
	w.width = w.monitor_width() / 2;
	w.height = w.monitor_height() / 2;
	try w.start("Half the monitor");
	return w;
}
```

### When no window opens

`open` and `start` may fail for three reasons.

| Error | Reason |
|---|---|
| `graphics.NoDisplay` | the system gives no window, as on a server without a display |
| `graphics.NotMainThread` | the call stands on another thread than the main one |
| a plain `Error` | a window is open already, or a flag changed after a question about the monitor |

A program that has something else to do without a window asks for the type with `as?`.

```anti built
//! name: open_or_say
import anti.graphics;
import anti.io;

fn main() -> int
{
	let w = graphics.open("Safe") catch e {
		if let missing = e as? *graphics.NoDisplay {
			io.eprintln(f"this program needs a display: {missing.message}");
		}
		return 1;
	};
	for f in w.frames() {
		f.clear(graphics.RAYWHITE);
	}
	return 0;
}
```

### How it works

A `Window` is a struct with the flags, the size and a handle. A handle is a number that names an entry of a table in the runtime, as that of a file in [chapter 14]({{% relref "14-files-time-system" %}}) is. A copy of an open window names the same window. A call on one that was closed ends the program with `stale handle in` and the name of the function, in both modes.

raylib draws through OpenGL, the interface of the system to the graphics card. It holds one window at a time, so a program does as well. After the window closed, the program may open the next one. That one cannot turn off `highdpi` or `msaa` when the first had them, since raylib keeps both. The end of the program closes what is still open.

raylib writes what it does to the standard output, in lines that start with `INFO:` or `WARNING:`. A program stops the `INFO:` lines before it opens the window. `LOG_NONE` in place of `LOG_WARNING` stops the warnings as well.

```anti
import anti.c;
import anti.raylib as rl;

fn quiet()
{
	rl.SetTraceLogLevel(rl.TraceLogLevel.LOG_WARNING as c.int);
}
```

`anti.raylib` binds the whole of raylib, for a program that needs more than `anti.graphics` has. Examples are a shader, a camera in three dimensions and a picture that is drawn into another picture.

The build differs per system in two ways. On a Mac the linker reads the frameworks of Apple from the Command Line Tools. Their licence keeps them out of the package. A program with a window for Linux links glibc and needs the OpenGL and X11 libraries of the system. Chapters [20]({{% relref "20-targets" %}}) and [17]({{% relref "17-c-interop" %}}) hold the detail.

### What it costs

| Cost | Count |
|---|---|
| The executable | the parts of raylib that the program reaches. `hello_window` is 527,472 bytes in a release build for macos-arm64, and a program that prints one line is 51,408 |
| A `Window` | 40 bytes, and one struct on the heap behind its handle |
| Opening a window | the heap blocks of raylib and of the system, once |
| A call on the open window | one compare of the handle, with no lock |
| A frame | no heap allocation. [A frame](#a-frame) counts the rest |

The choice: `graphics.open` is right for a program that takes any window. Write the `Window` literal where the size or a flag matters.

### Pitfalls

- A position in pixels, as raylib takes, draws far outside the window. The window ends near 1.0.
- A frame without `clear` starts with what the memory of the graphics card held before, often an older frame.
- `break` leaves the loop and keeps the window. `w.close()` or the end of the program closes it.
- A window opens on the main thread alone. macOS asks for that, and Anti asks for it on every system.
- The escape key closes the window. A game that uses it for a menu calls `rl.SetExitKey(0)` of `anti.raylib` after the window opened.
- F12 saves a picture of the window as `screenshot000.png`, and the next one as `screenshot001.png`, in the directory in which the program started. raylib does so by itself, so give F12 no other meaning.

## Shapes and colours

### In short

A canvas has a function for each shape: rectangles, circles, lines, triangles and a few more. A later shape covers an earlier one, as paint does. The next module draws a house in four shapes. Its test draws the house without a window and prints what the canvas received.

```anti tested
//! name: house
import anti.graphics.{Canvas, Rect, xy};
import anti.io;

pub fn house(c: Canvas)
{
	c.rect(Rect { x: 0.25, y: 0.5, width: 0.5, height: 0.4 }, graphics.BEIGE);
	c.triangle(xy(0.2, 0.5), xy(0.5, 0.2), xy(0.8, 0.5), graphics.MAROON);
	c.rect(Rect { x: 0.45, y: 0.65, width: 0.1, height: 0.25 }, graphics.BROWN);
	c.circle(xy(0.65, 0.65), 0.05, graphics.SKYBLUE);
}

tests
{
	fn a_house_has_four_parts()
	{
		let w = graphics.open("House") catch fatal;
		for f in w.frames() {
			house(f);
		}
		for part in graphics.recorded() {
			io.println(f"{part.shape} at {part.at.x:.2f}, {part.at.y:.2f}");
		}
		let parts = graphics.recorded();
		assert(parts.len == 4);
	}
}
```

```text output
Rect at 0.25, 0.50
Triangle at 0.20, 0.50
Rect at 0.45, 0.65
Circle at 0.65, 0.65
ok house.a_house_has_four_parts
anti test: 1 tests in 1 modules, 0 modules failed
```

To see the house, call `house(f)` in the loop of `hello_window`, after `clear`. A function that takes a `Canvas` and draws one thing can be used in any frame. That is the usual way to divide a picture.

Cost: a rectangle is four corners for the graphics card, and a circle takes 20 at a radius of 10 pixels and 128 at one of 400. No shape allocates.

### What you know

A `Graphics2D` of Java holds a current colour and a current stroke, which each call uses until the next one changes them. SDL in C works the same way with its renderer. A canvas of Anti holds no such state: each call takes the colour and the thickness it needs.

### The feature

| Function of the canvas | Draws |
|---|---|
| `clear(color)` | the whole window in one colour |
| `rect(r, color)` | a filled rectangle |
| `rect_lines(r, thick, color)` | the edges of a rectangle, inside it |
| `rect_gradient_v(r, top, bottom)` | a rectangle from one colour at its top to another at its bottom |
| `circle(at, radius, color)` | a filled circle about `at` |
| `circle_lines(at, radius, color)` | the edge of a circle, in the thinnest line |
| `circle_gradient(at, radius, inner, outer)` | a circle from one colour in its centre to another at its edge |
| `ellipse(at, rx, ry, color)` | a filled ellipse about `at` |
| `line(a, b, thick, color)` | a line |
| `triangle(a, b, c, color)` | a filled triangle, with its corners in any order |
| `poly(at, sides, radius, degrees, color)` | a filled polygon of equal sides, turned by `degrees`. Fewer than 3 `sides` count as 3 |
| `square(color)` | the unit square of the canvas |
| `text(at, size, f, color)` | a text whose top left corner is `at` |
| `text_ex(font, at, size, f, color)` | a text in a font of the program |
| `texture(t, at, width, tint)` | an image whose top left corner is `at` |

A point or a size is a `Vec2` with the fields `x` and `y`, and `xy(x, y)` makes one. A rectangle is `Rect { x: 0.1, y: 0.1, width: 0.3, height: 0.2 }`, from its top left corner. Every number is an `f32`, and a literal such as `0.1` takes that type by itself. An `int` needs `as f32`.

A colour has four numbers from 0 to 255: red, green, blue and alpha. Alpha 255 covers what lies below, and 0 is invisible. A colour comes from one of these.

| Form | Gives |
|---|---|
| `graphics.RED` | a named colour |
| `graphics.hex(0xFF8800FF)` | the colour of eight hexadecimal digits, the last two of which are the alpha |
| `graphics.hsv(hue, saturation, value)` | the colour of a hue from 0.0 to 360.0. The other two run from 0.0 to 1.0 |
| `c.fade(0.5)` | `c` with half the alpha of a full colour |
| `a.lerp(b, t)` | the colour `t` of the way from `a` to `b` |
| `c.brightness(k)` | a lighter `c` for a `k` up to 1.0, and a darker one down to -1.0 |

The names are those of raylib.

| Group | Names |
|---|---|
| Greys | `WHITE`, `RAYWHITE`, `LIGHTGRAY`, `GRAY`, `DARKGRAY`, `BLACK` |
| Reds and yellows | `RED`, `MAROON`, `ORANGE`, `GOLD`, `YELLOW`, `PINK`, `MAGENTA` |
| Greens and blues | `LIME`, `GREEN`, `DARKGREEN`, `SKYBLUE`, `BLUE`, `DARKBLUE` |
| Purples and browns | `PURPLE`, `VIOLET`, `DARKPURPLE`, `BEIGE`, `BROWN`, `DARKBROWN` |
| No colour | `BLANK`, whose alpha is 0 |

The functions of a colour need no window, so a program can print what they give.

```anti
//! name: colours
import anti.graphics.{Color};
import anti.io;

fn show(name: str, c: Color)
{
	io.println(f"{name:<10}{c.r:>4}{c.g:>4}{c.b:>4}{c.a:>4}");
}

fn main() -> int
{
	let day = graphics.SKYBLUE;
	let night = graphics.hex(0x101830FF);
	show("day", day);
	show("night", night);
	show("dusk", day.lerp(night, 0.5));
	show("glass", day.fade(0.25));
	show("dark", day.brightness(-0.5));
	show("green", graphics.hsv(120.0, 1.0, 1.0));
	return 0;
}
```

```text output
day        102 191 255 255
night       16  24  48 255
dusk        59 107 151 255
glass      102 191 255  63
dark        51  95 127 255
green        0 255   0 255
```

`fade`, `lerp` and `brightness` are functions of a place in memory, and a constant has none. The compiler refuses `graphics.RED.fade(0.5)`. Give the colour a name first, as `day` above.

```anti refused
//! error: calling `Color.fade` needs a place
import anti.graphics;

let half = graphics.RED.fade(0.5);
```

### How it works

Each function of the canvas calls the function of raylib under it, whose name stands in its documentation: `rect` is `DrawRectangleRec`. raylib writes the corners of the shape into a buffer. A corner is a position, a colour and a place in an image. The graphics card fills the triangles between the corners when the frame ends.

A circle is a polygon with as many sides as its size needs: no point of its edge is more than half a pixel off. A circle with a radius of 10 pixels has 10 sides, one of 100 pixels has 32 and one of 400 pixels has 63.

### What it costs

raylib counts four corners as one quad. The buffer has room for 8,192 of them.

| Shape | Corners |
|---|---|
| `rect`, `square`, `triangle`, `rect_gradient_v`, `texture` | 4 |
| `rect_lines` | 16 |
| `line` | 6 |
| `circle` | 4 for every two sides, and 4 for the last one of an odd number |
| `poly` | 4 for each side |
| `circle_lines` | 2 for each side |
| `ellipse`, `circle_gradient` | 108 at every size |
| `text`, `text_ex` | 4 for each character that shows |
| `clear` | none. The card fills the window itself |

A `Color` is 4 bytes, a `Vec2` 8 and a `Rect` 16. No function of the table allocates. `text_ex` and `texture` look their font or image up in the table of the handles, under its lock. The others take none.

The choice: a rectangle is the cheapest shape and an image costs as much. A drawing of a hundred circles that never changes costs less as one image.

### Pitfalls

- The order of the calls is the order of the layers. Draw the background first and the score last.
- Call `clear` first in a frame, since the shapes drawn before it stay on the picture. `rect(f.bounds, color)` covers them.
- A `circle` of the radius 0.0 or less is drawn with the radius 0.1, so leave the call out when a circle has shrunk to nothing.
- `circle_lines` has no thickness. A ring of a given width is a large circle with a smaller one of the background in it.
- `f.rect(Rect { x: 0.0, y: 0.0, width: 1.0, height: 1.0 }, color)` leaves the sides of a wide window as they were. `clear(color)` or `rect(f.bounds, color)` fills all of it.
- A `line` of the thickness 0.0 draws nothing. The thinnest one is `f.pixel` thick.

## Movement with a fixed step

### In short

A thing moves when each frame draws it a little further. How far must not depend on the screen, since one screen shows 60 frames a second and another 144. So a game takes steps of one fixed length, such as a 60th of a second. Each frame takes as many steps as the time since the last one asks for.

This program lets a ball fall for one second at four frame rates, and needs no window for it. It computes the way once by the length of each frame, and once by fixed steps.

```anti
//! name: steps
import anti.io;

const STEP: f32 = 1.0 / 60.0;
const GRAVITY: f32 = 2.0;

struct Ball
{
	y: f32 = 0.0,
	speed: f32 = 0.0,
}

fn step(b: *Ball)
{
	b.speed += GRAVITY * STEP;
	b.y += b.speed * STEP;
}

fn by_frame(rate: int) -> f32
{
	let b = Ball { };
	let took = 1.0 / rate as f32;
	for 0..rate {
		b.speed += GRAVITY * took;
		b.y += b.speed * took;
	}
	return b.y;
}

fn by_step(rate: int) -> (f32, int)
{
	let b = Ball { };
	let took = 1.0 / rate as f32;
	let left: f32 = STEP / 2.0;
	let steps = 0;
	for 0..rate {
		left += took;
		while left >= STEP do {
			step(&b);
			left -= STEP;
			steps += 1;
		}
	}
	return (b.y, steps);
}

fn main() -> int
{
	let rates: [4]int = [20, 60, 144, 240];
	for rate in rates {
		let (y, steps) = by_step(rate);
		io.println(f"{rate:>3} frames: {by_frame(rate):.4f} by frame, {y:.4f} in {steps} steps");
	}
	return 0;
}
```

```text output
 20 frames: 1.0500 by frame, 1.0167 in 60 steps
 60 frames: 1.0167 by frame, 1.0167 in 60 steps
144 frames: 1.0069 by frame, 1.0167 in 60 steps
240 frames: 1.0042 by frame, 1.0167 in 60 steps
```

By frame, every rate ends at another height. By steps, all four end at the same one, so the game is one game on every screen. `left` holds the time for which no step was taken yet. It starts at half a step, so that rounding never adds or loses a step at the end.

Cost: an addition and a compare per frame. Each step adds a subtraction, a compare and its own work, 60 times a second.

### What you know

A program that moves a thing by a fixed amount per frame runs twice as fast on a screen of 120 frames a second. The common repair is to multiply each speed by the time of the last frame. The game then depends on the frames in another way. One long frame moves a ball through a wall, and no two runs are the same.

### The feature

`w.frame_time()` is the seconds that the last frame took. The loop adds it to the time that is left, and takes a step for each whole `STEP` in it. What remains waits for the next frame. The next program lets a ball bounce off the four sides of the square.

```anti built
//! name: ball
import anti.graphics.{Vec2, xy};
import anti.math;

const STEP: f32 = 1.0 / 60.0;
const LONGEST: f32 = 0.25;
const RADIUS: f32 = 0.05;

struct Ball
{
	at: Vec2,
	speed: Vec2,
}

fn step(b: *Ball)
{
	b.at.x += b.speed.x * STEP;
	b.at.y += b.speed.y * STEP;
	if b.at.x < RADIUS || b.at.x > 1.0 - RADIUS {
		b.at.x = math.clamp(b.at.x, RADIUS, 1.0 - RADIUS);
		b.speed.x = -b.speed.x;
	}
	if b.at.y < RADIUS || b.at.y > 1.0 - RADIUS {
		b.at.y = math.clamp(b.at.y, RADIUS, 1.0 - RADIUS);
		b.speed.y = -b.speed.y;
	}
}

fn main() -> int
{
	let w = graphics.open("Ball") catch fatal;
	let ball = Ball { at: xy(0.5, 0.2), speed: xy(0.4, 0.6) };
	let left: f32 = 0.0;
	for f in w.frames() {
		left += math.min(w.frame_time(), LONGEST);
		while left >= STEP do {
			step(&ball);
			left -= STEP;
		}
		f.clear(graphics.RAYWHITE);
		f.circle(ball.at, RADIUS, graphics.RED);
	}
	return 0;
}
```

- `step` changes the ball and draws nothing. The loop draws the ball and changes nothing. A test can therefore call `step` without a window.
- A speed is in units of the square per second. `0.4` crosses the square in two and a half seconds. Each step multiplies it by `STEP`.
- A frame of a fast screen may hold no step, and a frame of a slow one more than one. The ball moves at one speed on both.
- `LONGEST` limits the time of one frame. Without it a program that the system held for a minute would take 3,600 steps at once.

A movement that no rule depends on can follow the clock of the window. `math.sin(w.time() as f32)` sways between -1.0 and 1.0, for a flag or a star that twinkles.

### How it works

raylib reads the clock at the end of each frame and keeps the difference to the end before. `frame_time` gives that number, so it speaks of the frame that is over. The first frame of a program gets 0.0. The second gets the time since the window opened, in which the program loaded its files. `LONGEST` cuts that one as well.

With `vsync`, the end of a frame waits until the screen takes the picture. The loop then runs at the rate of the screen by itself. `set_target_fps(n)` waits as well, until 1/n of a second is over.

raylib waits for an event while the window is minimized. The loop stands still meanwhile, and the music with it. Each event, such as the return of the window, lets one frame run. raylib starts its clock afresh after each wait, so the time of the pause is not made up later.

### What it costs

| Cost | Count |
|---|---|
| `frame_time()`, `time()` | one compare and one call of raylib. No lock, no allocation |
| A frame without a step | one addition and two compares, one of them for `LONGEST` |
| Memory | one `f32` that lives across the frames |

The choice: use fixed steps for all that has a rule, such as a speed, a hit or a score. Use `w.time()` for what is only seen.

### Pitfalls

- A step that takes longer than `STEP` to compute falls behind, and each frame then holds more steps than the last. `LONGEST` ends that chain, and the game runs slower than the clock.
- A thing that moves further in one step than a wall is thick may jump over the wall. At 60 steps a second, a speed of 3.0 is a way of 0.05 per step.
- The wait of `vsync` is the default. Without it and without `set_target_fps`, the loop draws as many frames as the processor manages.

## Keys and mouse

### In short

The window tells which keys are down and which went down since the last frame. The first is for a walk, the second for a jump. This program has both. The arrow keys or A and D walk, and the space bar jumps.

```anti tested
//! name: input
import anti.graphics.{Canvas, Key, Rect, Window, xy};
import anti.math;

const STEP: f32 = 1.0 / 60.0;
const PLAYER: f32 = 0.08;
const WALK: f32 = 0.5;
const JUMP: f32 = 1.2;
const GRAVITY: f32 = 3.0;
const GROUND: f32 = 0.9;

struct Input
{
	push: f32 = 0.0,
	jump: bool = false,
}

struct Player
{
	x: f32 = 0.5,
	feet: f32 = GROUND,
	speed: f32 = 0.0,
}

fn read(w: Window, before: Input) -> Input
{
	let now = Input { jump: before.jump || w.key_pressed(Key.SPACE) };
	if w.key_down(Key.LEFT) || w.key_down(Key.A) {
		now.push -= 1.0;
	}
	if w.key_down(Key.RIGHT) || w.key_down(Key.D) {
		now.push += 1.0;
	}
	return now;
}

fn step(p: *Player, input: Input)
{
	p.x = math.clamp(p.x + input.push * WALK * STEP, 0.0, 1.0 - PLAYER);
	if input.jump && p.feet == GROUND {
		p.speed = -JUMP;
	}
	p.speed += GRAVITY * STEP;
	p.feet += p.speed * STEP;
	if p.feet > GROUND {
		p.feet = GROUND;
		p.speed = 0.0;
	}
}

fn draw(c: Canvas, p: *Player)
{
	c.clear(graphics.SKYBLUE);
	c.rect(Rect { x: 0.0, y: GROUND, width: 1.0, height: 1.0 - GROUND }, graphics.DARKGREEN);
	c.rect(Rect { x: p.x, y: p.feet - PLAYER, width: PLAYER, height: PLAYER }, graphics.RED);
}

fn main() -> int
{
	let w = graphics.open("Jump") catch fatal;
	let p = Player { };
	let input = Input { };
	let left: f32 = 0.0;
	for f in w.frames() {
		input = read(w, input);
		left += math.min(w.frame_time(), 0.25);
		while left >= STEP do {
			step(&p, input);
			input.jump = false;
			left -= STEP;
		}
		draw(f, &p);
	}
	return 0;
}

tests
{
	fn a_jump_leaves_the_ground_and_lands()
	{
		let p = Player { };
		step(&p, Input { jump: true });
		assert(p.feet < GROUND);
		for 0..60 {
			step(&p, Input { });
		}
		assert(p.feet == GROUND);
	}

	fn a_player_stops_at_the_right_edge()
	{
		let p = Player { };
		for 0..120 {
			step(&p, Input { push: 1.0 });
		}
		assert(p.x == 1.0 - PLAYER);
	}
}
```

```text output
ok input.a_jump_leaves_the_ground_and_lands
ok input.a_player_stops_at_the_right_edge
anti test: 2 tests in 1 modules, 0 modules failed
```

`read` turns the keys into an `Input`, and `step` knows the `Input` alone. The tests therefore play the game without a keyboard. A program with one key and no rules can ask the window in the loop.

Cost: each question is one compare and one read of an array of raylib.

### What you know

Swing and JavaFX call a listener for each key and each move of the mouse. SDL and GLFW hand the program a queue of events or call it back. A canvas of the web does the same. In Anti the program asks when it needs the answer, as in raylib.

### The feature

| Function of the window | Gives |
|---|---|
| `key_down(k)` | whether a key is held |
| `key_pressed(k)` | whether it went down since the last frame |
| `key_released(k)` | whether it came up since the last frame |
| `mouse()` | where the mouse is, as a `Vec2` in units of the square |
| `mouse_down(b)` | whether a button of the mouse is held |
| `mouse_pressed(b)` | whether a button went down since the last frame |
| `mouse_wheel()` | the last turn of the wheel that the system reported since the last frame, and 0.0 without one |
| `gamepad_button_down(pad, b)` | whether a button of a gamepad is held, the first gamepad being 0 |

The keys are the enum `graphics.Key`.

| Keys | Names |
|---|---|
| Letters and digits | `A` to `Z`, and `ZERO` to `NINE` |
| Arrows | `LEFT`, `RIGHT`, `UP`, `DOWN` |
| Moving in a text | `INSERT`, `HOME`, `END`, `PAGE_UP`, `PAGE_DOWN` |
| Large keys | `SPACE`, `ENTER`, `ESCAPE`, `TAB`, `BACKSPACE`, `DELETE` |
| Held with another | `LEFT_SHIFT`, `LEFT_CONTROL`, `LEFT_ALT`, `LEFT_SUPER`, and the same with `RIGHT` |
| Function keys | `F1` to `F12` |
| Punctuation | `COMMA`, `PERIOD`, `MINUS`, `EQUAL`, `SLASH`, `BACKSLASH`, `SEMICOLON`, `APOSTROPHE`, `GRAVE`, `LEFT_BRACKET`, `RIGHT_BRACKET` |
| Number block | `KP_0` to `KP_9`, `KP_ADD`, `KP_SUBTRACT`, `KP_MULTIPLY`, `KP_DIVIDE`, `KP_DECIMAL`, `KP_EQUAL`, `KP_ENTER` |
| Rarely used | `CAPS_LOCK`, `NUM_LOCK`, `SCROLL_LOCK`, `PRINT_SCREEN`, `PAUSE`, `KB_MENU` |
| Phones with Android | `BACK`, `MENU`, `VOLUME_UP`, `VOLUME_DOWN` |

The buttons of the mouse are `graphics.Mouse.LEFT`, `RIGHT` and `MIDDLE`, and `SIDE`, `EXTRA`, `FORWARD` and `BACK` for a mouse that has more. Those of a gamepad are the enum `graphics.Pad`.

| Buttons of a gamepad | Names |
|---|---|
| The four at the right | `A`, `B`, `X`, `Y` at the places of an Xbox pad, or `RIGHT_FACE_DOWN` and its neighbours |
| The cross | `LEFT_FACE_UP`, `LEFT_FACE_DOWN`, `LEFT_FACE_LEFT`, `LEFT_FACE_RIGHT` |
| The shoulders | `LEFT_TRIGGER_1`, `LEFT_TRIGGER_2`, and the same with `RIGHT` |
| The middle | `MIDDLE_LEFT` for select, `MIDDLE_RIGHT` for start, `MIDDLE` |
| Pushed sticks | `LEFT_THUMB`, `RIGHT_THUMB` |

No function tells that a button of a gamepad went down. Keep the answer of the last frame and compare.

A button on the screen is a rectangle and a question whether the mouse is in it. This program counts the clicks.

```anti tested
//! name: button
import anti.graphics.{Canvas, Mouse, Rect, Vec2, Window, xy};

const BUTTON: Rect = Rect { x: 0.35, y: 0.45, width: 0.3, height: 0.1 };

fn inside(p: Vec2, r: Rect) -> bool
{
	return p.x >= r.x && p.x < r.x + r.width && p.y >= r.y && p.y < r.y + r.height;
}

fn draw(c: Canvas, mouse: Vec2, clicks: int)
{
	let color = graphics.LIGHTGRAY;
	if inside(mouse, BUTTON) {
		color = graphics.GOLD;
	}
	c.clear(graphics.RAYWHITE);
	c.rect(BUTTON, color);
	c.rect_lines(BUTTON, 0.004, graphics.DARKGRAY);
	c.text(xy(BUTTON.x + 0.02, BUTTON.y + 0.03), 0.04, f"clicks {clicks}", graphics.BLACK);
}

fn main() -> int
{
	let w = graphics.open("Button") catch fatal;
	let clicks = 0;
	for f in w.frames() {
		if w.mouse_pressed(Mouse.LEFT) && inside(w.mouse(), BUTTON) {
			clicks += 1;
		}
		draw(f, w.mouse(), clicks);
	}
	return 0;
}

tests
{
	fn the_button_shines_under_the_mouse_alone()
	{
		let w = graphics.open("Button") catch fatal;
		for f in w.frames() {
			draw(f, xy(0.5, 0.5), 0);
			draw(f, xy(0.5, 0.6), 0);
		}
		let calls = graphics.recorded();
		assert(calls[1].color == graphics.GOLD);
		assert(calls[5].color == graphics.LIGHTGRAY);
	}
}
```

```text output
ok button.the_button_shines_under_the_mouse_alone
anti test: 1 tests in 1 modules, 0 modules failed
```

`draw` takes the place of the mouse as a parameter, so the test can put it on the button and beside it. The two calls of `draw` make four shapes each. `calls[1]` is the button of the first and `calls[5]` that of the second.

### How it works

The system reports keys and buttons at any time. raylib collects the reports at the end of a frame and keeps two arrays. One holds what was down in the last frame, and one what is down now. `key_down` reads the second one. `key_pressed` compares the two, so it is true for one frame alone. A key that goes down and up again within one frame leaves no trace in the arrays, and no function reports it. The buttons of the mouse behave the same.

A frame may hold no step or more than one. A loop that asks `key_pressed` inside the steps loses the press in the first case and counts it twice in the second. The program above asks once per frame, keeps the press in `input.jump` and clears it after the first step.

`mouse` takes the place that raylib gives in points of the screen and turns it into units with the size of the window. In a wide window it runs from below 0.0 to above 1.0, as `f.bounds` does.

### What it costs

| Cost | Count |
|---|---|
| A question about a key or a button | one compare of the handle and one call of raylib |
| `mouse()` | the same, and the inverse of a small matrix |
| Memory | none. raylib holds the arrays from the start |

The choice: `key_down` is right for what goes on while the key is held, `key_pressed` for what happens once.

### Pitfalls

- A `Key` names a place on a keyboard of the American layout. `Key.Z` is the key with a Y on a German keyboard.
- No function gives the text that a user types. `rl.GetCharPressed()` of `anti.raylib` gives the characters of a frame, one per call and 0 after the last.
- The sticks of a gamepad are not part of `anti.graphics`. `rl.GetGamepadAxisMovement` of `anti.raylib` reads them.
- Two keys may be down at once. `read` above adds the two pushes, so left and right together stand still.

## Text and fonts

### In short

`f.text(at, size, text, color)` writes a text from its top left corner. The size is the height of a line in units of the square, so a text grows with the window. The text is a literal or an `f"..."`, as `io.println` takes it. The next module shows a list of the best times.

```anti tested
//! name: board
import anti.graphics.{Canvas, xy};
import anti.io;

struct Entry
{
	name: str,
	points: int,
	time: f64,
}

fn board(c: Canvas, entries: []Entry)
{
	c.text(xy(0.1, 0.1), 0.08, "Best times", graphics.DARKBLUE);
	for i in 0..entries.len {
		let e = entries[i];
		let y = 0.25 + 0.07 * i as f32;
		c.text(xy(0.1, y), 0.05, e.name, graphics.BLACK);
		c.text(xy(0.45, y), 0.05, f"{e.points:05}", graphics.BLACK);
		c.text(xy(0.7, y), 0.05, f"{e.time:.1f} s", graphics.GRAY);
	}
}

tests
{
	fn each_entry_is_a_line_of_three_texts()
	{
		let entries = [
			Entry { name: "ann", points: 120, time: 61.25 },
			Entry { name: "bob", points: 95, time: 70.0 },
		];
		let w = graphics.open("Board") catch fatal;
		for f in w.frames() {
			board(f, entries[0..2]);
		}
		let texts = graphics.count(graphics.Shape.Text);
		assert(texts == 7);
		let last = graphics.recorded()[6];
		io.println(f"last text at {last.at.x:.2f}, {last.at.y:.2f}, {last.size.y:.2f} high");
	}
}
```

```text output
last text at 0.70, 0.32, 0.05 high
ok board.each_entry_is_a_line_of_three_texts
anti test: 1 tests in 1 modules, 0 modules failed
```

Each column starts at an x of its own, so the columns line up whatever the letters measure. `{e.points:05}` and `{e.time:.1f}` are the format specifications of [chapter 3]({{% relref "03-values" %}}).

Cost: four corners per character that shows. The text goes into 256 bytes that the window holds, so an `f"..."` allocates nothing here.

### What you know

In C a text for the screen is built with `snprintf` into a buffer of a guessed size, or by `TextFormat` of raylib into a buffer that raylib uses again. In Java `"Score " + n` builds a new `String` in each frame, and the garbage collector picks it up later.

### The feature

`text` writes in the font that raylib brings. It has 224 characters, those of Unicode from 32 to 255, and holds English and most languages of Western Europe. Any other character, such as the euro sign, shows as a question mark. Its letters are made of squares, which show at a large size. A `\n` in the text starts the next line, `size` below.

A program that wants another look of its letters ships a TTF file and loads it.

```anti
import anti.graphics.{Font, xy};

fn show(path: str) may fail
{
	let w = try graphics.open("Letters");
	let font = try Font.load(path, 64);
	for f in w.frames() {
		f.clear(graphics.BLACK);
		f.text_ex(font, xy(0.1, 0.1), 0.08, "A text in a font", graphics.WHITE);
		f.text(xy(0.1, 0.2), 0.05, f"at {w.time():.1f} seconds", graphics.GRAY);
	}
}
```

- `Font.load(path, size)` draws the letters of the font once, `size` pixels high, into an image on the graphics card. The window must be open.
- `text_ex` scales that image to the height it is given. Choose a `size` near the height that the text has on the screen, in pixels.
- A loaded font holds 95 characters, from the space to `~`. It has no `é` and no `ß`, which the font of raylib has, and shows a question mark for them. `LoadFontEx` of `anti.raylib` loads other characters, and its `DrawTextEx` writes with them.
- `font.unload()` gives a font back before the window closes. The end of the program gives back the rest.

To centre a text, a program needs its width. `text_width(size, f)` gives what `text` takes for it at that size, and `text_width_ex(font, size, f)` what `text_ex` takes. Of a text of more than one line it is the width of the widest one.

```anti tested
//! name: title
import anti.graphics.{Canvas, xy};
import anti.io;

fn title(c: Canvas, name: str)
{
	let width = c.text_width(0.1, name);
	c.text(xy(0.5 - width / 2.0, 0.1), 0.1, name, graphics.DARKBLUE);
}

tests
{
	fn a_title_stands_in_the_middle()
	{
		let w = graphics.open("Title") catch fatal;
		for f in w.frames() {
			title(f, "Anti");
		}
		let call = graphics.recorded()[0];
		io.println(f"the title starts at {call.at.x:.2f}");
	}
}
```

```text output
the title starts at 0.40
ok title.a_title_stands_in_the_middle
anti test: 1 tests in 1 modules, 0 modules failed
```

Under `anti test` there is no font. There each character is half as wide as the text is high, so the four letters of `Anti` take 0.2. A test so gives one number on every machine, and the window shows the text in the middle by its real width.

### How it works

`text` takes a `lang.Format`, the value that an `f"..."` is. The canvas writes it piece by piece into the room of the window. When 255 bytes are there, it draws the whole characters among them and goes on where it stopped. A text of any length is so drawn without an allocation.

A character is a rectangle with a part of the image of the font on it. The canvas looks the character up, draws it and moves on by its width. `text_width` goes the same way and draws nothing, so its number is the one that `text` arrives at.

### What it costs

| Cost | Count |
|---|---|
| Heap allocations of `text`, `text_ex` and the two functions of the width | 0, for a text of any length |
| A character | two searches through the list of the characters of the font, and one rectangle. A search ends at the character and takes two compares per entry. A space takes one search and no rectangle |
| Locks | none for `text` and `text_width`. `text_ex` and `text_width_ex` take that of the table of the handles, twice for a text of up to 255 bytes |
| The width of a text | one search per character, and no rectangle |
| `Font.load` | the file and an image, read once |
| A `Font` | 16 bytes, a handle |

The choice: the font of raylib is right for a score and for a first version. Load a font where the look matters, or the text is large.

### Pitfalls

- `text.format` in a frame makes a text on the heap that the program has to delete. Hand the `f"..."` to `f.text` itself.
- The size is in units. A size of 20.0, as raylib takes it, fills the window with a part of one letter.
- `Font.load` inside the loop reads the file at every frame, and no copy is given back before the program ends.

## Images

### In short

`graphics.Texture.load(path)` reads an image from a file and puts it on the graphics card. `f.texture(t, at, width, tint)` draws it. A texture is the name for an image that the card holds. The next module draws a ship about its centre, at any angle.

```anti tested
//! name: sprite
import anti.graphics.{Canvas, Texture, Vec2, xy};

const SIZE: f32 = 0.12;

pub fn sprite(c: Canvas, image: Texture, at: Vec2, degrees: f32)
{
	let here = c.move(at.x, at.y).turn(degrees);
	here.texture(image, xy(-SIZE / 2.0, -SIZE / 2.0), SIZE, graphics.WHITE);
}

tests
{
	fn a_sprite_stands_about_its_centre()
	{
		let w = graphics.open("Sprite") catch fatal;
		let ship = Texture.load("ship.png") catch fatal;
		for f in w.frames() {
			sprite(f, ship, xy(0.5, 0.5), 0.0);
		}
		let call = graphics.recorded()[0];
		assert(call.shape == graphics.Shape.Texture);
		let corner = xy(0.44, 0.44);
		assert(call.at == corner);
		assert(call.size.x == 0.12);
	}
}
```

```text output
ok sprite.a_sprite_stands_about_its_centre
anti test: 1 tests in 1 modules, 0 modules failed
```

A test loads no file, so it needs no `ship.png`. The image is drawn from its top left corner, half its size up and to the left of the origin. The origin is the place of the ship, so the ship turns about its centre. [Moving the canvas](#moving-the-canvas) describes `move` and `turn`.

Cost: the file is read once. Each drawing is one rectangle, whatever the size of the image.

### What you know

In Java `ImageIO.read` gives a `BufferedImage` in the memory of the program, and Swing draws it from there. In SDL a surface lies in the memory of the program and a texture on the card. raylib has the same two, and `anti.graphics` has the texture alone.

### The feature

```anti
import anti.graphics.{Texture, xy};

fn show(picture: str) may fail
{
	let w = try graphics.open("Picture");
	let t = try Texture.load(picture);
	for f in w.frames() {
		f.clear(graphics.BLACK);
		f.texture(t, xy(0.1, 0.1), 0.8, graphics.WHITE);
	}
}
```

- A PNG, BMP, GIF, QOI or DDS file loads. raylib is built without JPEG here. A GIF gives its first picture.
- The ending of the name, in small letters or in capitals, tells raylib the format. A file without an ending does not load, and neither does one that ends in `.Png`.
- The width is in units, and the height follows from the shape of the image.
- The tint multiplies the colours of the image, so `WHITE` leaves them as they are. A white image takes any colour that way, and a tint with half the alpha makes an image half transparent.
- `load` fails where the file is missing or holds no such image, and while no window is open. On another thread than the main one it fails with `graphics.NotMainThread`. `Font.load` fails for the same reasons.
- `t.unload()` gives an image back before the window closes. The end of the window gives back the rest.

A path is relative to the directory in which the user started the program. An image that travels with the program stands beside the executable. `os.program_dir()` of [chapter 14]({{% relref "14-files-time-system" %}}) gives that directory.

```anti
import anti.graphics.{Texture};
import anti.os;
import anti.text;

fn image(name: str) -> Texture may fail
{
	let dir = os.program_dir();
	defer delete(dir);
	let path = text.format(f"{dir}/images/{name}");
	defer delete(path);
	return try Texture.load(path);
}
```

### How it works

raylib unpacks the file in the memory of the program, copies the pixels to the card and frees its own copy. A `Texture` is a handle, so a copy names the same image. A call with one that was unloaded, or whose window closed, ends the program with `stale handle in`.

### What it costs

| Cost | Count |
|---|---|
| `Texture.load` | the file, its pixels for a moment, and one small struct on the heap |
| On the card | 4 bytes per pixel for a PNG with colour and alpha |
| `texture` in a frame | 4 corners, the lock of the table of the handles once, and no allocation |
| A `Texture` | 16 bytes, a handle |

The choice: draw with shapes while the look is open. An image wins where the drawing has many parts, or an artist makes it.

### Pitfalls

- Load an image before the loop. A `Texture.load` in the loop reads the file at every frame.
- An image that is drawn larger than it is shows its pixels as squares. Make the image as large as the screen shows it.
- Unload an image or a font before the first shape of a frame. The card draws when the frame ends, so one that you unload after its call of `texture` does not show as it should.
- `texture` draws the whole image. A program that keeps many pictures in one image draws a part of it with `DrawTexturePro` of `anti.raylib`.

## Moving the canvas

### In short

`c.move(x, y)`, `c.turn(degrees)` and `c.scale(k)` give a new canvas whose unit square is moved, turned or scaled. A function that draws into the unit square can so draw at any place, size and angle. The next module turns one petal to make a flower.

```anti tested
//! name: flower
import anti.graphics.{Canvas, xy};
import anti.io;

fn petal(c: Canvas)
{
	c.circle(xy(0.3, 0.0), 0.12, graphics.PINK);
}

pub fn flower(c: Canvas, petals: int)
{
	for i in 0..petals {
		petal(c.turn(360.0 * i as f32 / petals as f32));
	}
	c.circle(xy(0.0, 0.0), 0.2, graphics.GOLD);
}

tests
{
	fn the_petals_stand_in_a_ring()
	{
		let w = graphics.open("Flower") catch fatal;
		for f in w.frames() {
			flower(f.move(0.5, 0.5), 4);
		}
		for part in graphics.recorded() {
			io.println(f"{part.at.x:.2f}, {part.at.y:.2f} radius {part.size.x:.2f}");
		}
		let circles = graphics.count(graphics.Shape.Circle);
		assert(circles == 5);
	}
}
```

```text output
0.80, 0.50 radius 0.12
0.50, 0.80 radius 0.12
0.20, 0.50 radius 0.12
0.50, 0.20 radius 0.12
0.50, 0.50 radius 0.20
ok flower.the_petals_stand_in_a_ring
anti test: 1 tests in 1 modules, 0 modules failed
```

`petal` knows nothing of the others. It draws one circle to the right of the origin, and `turn` takes that circle around the ring. The canvas `c` itself stays as it is, so nothing has to be turned back.

Cost: a canvas is 64 bytes in the frame of the function. `move` and `scale` are a few multiplications, and `turn` takes a sine and a cosine as well.

### What you know

`Graphics2D` of Java and the canvas of the web change one current transform. A function that turns it has to save the old one and put it back. raylib has the same pair in `rlPushMatrix` and `rlPopMatrix`. Forgetting the second one moves all that is drawn after it.

### The feature

| Function | The new unit square |
|---|---|
| `c.move(x, y)` | starts at the point `x`, `y` of `c` |
| `c.turn(degrees)` | is turned clockwise about the top left corner of `c` |
| `c.scale(k)` | is `k` times as large, from the top left corner of `c` |

The calls are read from left to right, and each works in the square of the one before. The order matters, as this test shows.

```anti tested
//! name: order
import anti.graphics.{Canvas, xy};
import anti.io;

tests
{
	fn the_order_of_the_steps_matters()
	{
		let w = graphics.open("Order") catch fatal;
		for f in w.frames() {
			f.move(0.5, 0.5).scale(0.5).circle(xy(0.0, 0.0), 0.1, graphics.RED);
			f.scale(0.5).move(0.5, 0.5).circle(xy(0.0, 0.0), 0.1, graphics.RED);
			f.move(0.5, 0.5).turn(90.0).circle(xy(0.2, 0.0), 0.1, graphics.RED);
			f.turn(90.0).move(0.5, 0.5).circle(xy(0.2, 0.0), 0.1, graphics.RED);
		}
		for part in graphics.recorded() {
			io.println(f"{part.at.x:.2f}, {part.at.y:.2f} radius {part.size.x:.2f}");
		}
	}
}
```

```text output
0.50, 0.50 radius 0.05
0.25, 0.25 radius 0.05
0.50, 0.70 radius 0.10
-0.50, 0.70 radius 0.10
ok order.the_order_of_the_steps_matters
anti test: 1 tests in 1 modules, 0 modules failed
```

- The first two differ in the move. After `scale(0.5)` the half of a unit is a quarter of the square.
- The last two differ in the turn. `move` and then `turn` turns about the new origin. `turn` and then `move` goes along the turned axes, here out of the window.

To turn a thing about its centre, move to the centre, turn, and draw about `(0.0, 0.0)`. The hands of a clock do that. The next module draws a clock, and then four of them.

```anti tested
//! name: clock
import anti.graphics.{Canvas, xy};

fn hand(c: Canvas, turn: f32, length: f32)
{
	let from = c.move(0.5, 0.5).turn(turn * 360.0);
	from.line(xy(0.0, 0.0), xy(0.0, -length), 0.02, graphics.BLACK);
}

pub fn clock(c: Canvas, minutes: f32)
{
	c.circle_lines(xy(0.5, 0.5), 0.45, graphics.BLACK);
	hand(c, minutes / 60.0, 0.4);
	hand(c, minutes / 720.0, 0.25);
}

tests
{
	fn four_clocks_in_one_window()
	{
		let w = graphics.open("Clocks") catch fatal;
		for f in w.frames() {
			let quarter = f.scale(0.5);
			clock(quarter, 15.0);
			clock(quarter.move(1.0, 0.0), 30.0);
			clock(quarter.move(0.0, 1.0), 45.0);
			clock(quarter.move(1.0, 1.0), 60.0);
		}
		let hands = graphics.count(graphics.Shape.Line);
		assert(hands == 8);
	}
}
```

```text output
ok clock.four_clocks_in_one_window
anti test: 1 tests in 1 modules, 0 modules failed
```

A move after a scale moves by the scaled unit, so `quarter.move(1.0, 0.0)` is half the square to the right.

Call a function from itself with a smaller canvas to draw a tree or a snowflake in a few lines. `f.square(color)` fills the unit square of a canvas and is the natural leaf of such a drawing.

### How it works

A canvas holds six numbers, which say where its square lies in that of the frame. `move`, `turn` and `scale` copy the canvas and compute the six anew. Each shape lays them over the matrix of raylib and takes them off again, so no state stays behind. raylib applies the matrix to every corner on the processor.

`pixel` follows a `scale`, so a line of `c.pixel` stays one pixel thick. `bounds` stays that of the frame, in units of the frame.

### What it costs

| Cost | Count |
|---|---|
| A `Canvas` | 64 bytes, on the stack |
| `move` | 4 multiplications and the copy |
| `scale` | 4 multiplications, a division and the copy |
| `turn` | a sine, a cosine, 9 multiplications and the copy |
| A shape on any canvas | one product of two matrices, and one position per corner. A canvas that was never moved costs the same |

The choice: give each thing a function that takes a canvas, and place it with `move`. Add the place to each number by hand where a thing is one shape.

### Pitfalls

- A `turn` before a `move` turns about the top left corner of the square and not about the thing. A thing that is far from that corner can leave the picture.
- `scale` has one factor for both axes. A negative one turns the drawing over, left to right and top to bottom at once.
- A canvas belongs to its frame. One kept for the next frame has the `bounds` and the `pixel` of the old one.

## Tests of a drawing

### In short

Under `anti test` no window opens. `graphics.open` gives a window over a recorder, which is a list of the calls of the canvas. It runs one frame, and the test then asks what was drawn. The next module draws a bar of health, and its tests hold the length and the colour.

```anti tested
//! name: bar
import anti.graphics.{Call, Canvas, Rect};

const PLACE: Rect = Rect { x: 0.1, y: 0.1, width: 0.4, height: 0.05 };

pub fn health(c: Canvas, part: f32)
{
	let color = graphics.GREEN;
	if part < 0.25 {
		color = graphics.RED;
	}
	c.rect(PLACE, graphics.DARKGRAY);
	c.rect(Rect { x: PLACE.x, y: PLACE.y, width: PLACE.width * part, height: PLACE.height },
		color);
}

fn drawn(part: f32) -> []Call
{
	let w = graphics.open("Health") catch fatal;
	for f in w.frames() {
		health(f, part);
	}
	return graphics.recorded();
}

tests
{
	fn half_the_health_is_half_the_bar()
	{
		let bar = drawn(0.5)[1];
		assert(bar.size.x == 0.2 && bar.color == graphics.GREEN);
	}

	fn little_health_is_red()
	{
		let bar = drawn(0.1)[1];
		assert(bar.color == graphics.RED);
	}
}
```

```text output
ok bar.half_the_health_is_half_the_bar
ok bar.little_health_is_red
anti test: 2 tests in 1 modules, 0 modules failed
```

`drawn` opens a window, draws one frame and gives the record. A test of a picture so reads like a test of any other value. Use it for what a rule decides, such as a colour, a count or a place. Whether a picture looks good, only an eye can tell.

Cost: one compare per shape in the program. The `tests` block is left out of every build but that of `anti test`.

### What you know

A test of a drawing in Java or C usually saves an image and compares its pixels. It needs a display or a drawing in memory, and it fails when a font changes. A record of calls needs neither.

### The feature

| Function | Gives |
|---|---|
| `graphics.recorded()` | the calls of the last frame as a `[]graphics.Call`, in their order |
| `graphics.count(shape)` | the number of calls of one kind, such as `graphics.Shape.Circle` |

A `Call` has four fields. Every number is in units of the frame, with the canvas applied that drew it.

| Field | Holds |
|---|---|
| `shape` | the kind: `Clear`, `Square`, `Rect`, `RectLines`, `RectGradient`, `Circle`, `CircleGradient`, `CircleLines`, `Ellipse`, `Line`, `Triangle`, `Poly`, `Text` or `Texture` |
| `at` | the centre of a circle, an ellipse and a polygon, the first point of a line and a triangle, and the top left corner of the rest |
| `size` | the width and height of a rectangle and an image, the radius on each axis of a round shape, the way from the start of a line to its end, and the height of a text in `y`. A triangle and a `clear` have the size 0 |
| `color` | the colour, and the first one of a gradient |

The world of a test is fixed, so a test gives one result on every machine.

| Part | Under `anti test` |
|---|---|
| The monitor | 1920 by 1080 points |
| The window | its `width` and `height`, at most those of the monitor, or 1280 by 720. With `fullscreen`, `maximized` or `borderless` it is 1920 by 1080 |
| The loop over `frames()` | one turn |
| `frame_time()` | a 60th of a second |
| `time()` | 0.0 before the frame, and a 60th of a second in it |
| Keys, buttons, wheel | up, and still |
| `mouse()` | the top left corner of the square |
| `Texture.load`, `Font.load` | give a square image and a font without reading the file. An empty path fails |
| `text_width`, `text_width_ex` | count each character as half as wide as the text is high |

Test the rules of a game without a window at all: call `step` with an `Input`, as [Keys and mouse](#keys-and-mouse) does. Test the drawing with the recorder.

### How it works

The runner of `anti test` tells the runtime which test runs. `open` asks the runtime and takes the recorder in place of raylib. Each shape then writes one `Call` into an array and calls nothing of raylib.

### What it costs

| Cost | Count |
|---|---|
| A `Call` | 24 bytes |
| The record | one array for 65,536 calls, made at the first window of the run |
| A call past the room | counted and not kept |
| A program outside `anti test` | one compare per shape |

### Pitfalls

- The record holds the last frame. The next `open` empties it, so read it before.
- A `break` in a test leaves the window open, and the next `open` of the module fails. Let the loop end by itself.
- The record leaves out the text of a `Text`, the thickness of a line, the second colour of a gradient and the sides of a polygon. Give such a value a function of its own and test that one.
- An `assert` that calls a function is a warning. Bind the count to a name first, as `half_the_health_is_half_the_bar` does with the bar.

## A frame

### In short

A frame is one turn of the loop. In it the program computes, draws and hands the picture over. A screen of 60 pictures a second leaves it a 60th of a second for all of that. A frame that takes longer comes too late, and the screen shows the old picture once more. That is why a frame should do no work of unknown length, and an allocation is such work.

What a frame needs is made before the loop. The next module keeps sparks that way. An array holds the most there can be, and `live` counts those that exist. `[Spark { }; MOST]` is such an array: `MOST` values of `Spark { }`. The second burst finds 50 places free and fills those alone.

```anti tested
//! name: sparks
import anti.graphics.{Canvas, Vec2, xy};
import anti.io;
import anti.random;

const STEP: f32 = 1.0 / 60.0;
const MOST: int = 200;

struct Spark
{
	at: Vec2 = Vec2 { x: 0.0, y: 0.0 },
	speed: Vec2 = Vec2 { x: 0.0, y: 0.0 },
	life: f32 = 0.0,
}

struct Sparks
{
	room: [MOST]Spark = [Spark { }; MOST],
	live: int = 0,
}

fn burst(s: *Sparks, at: Vec2, count: int, chance: *random.Random)
{
	for 0..count {
		if s.live == MOST {
			return;
		}
		let way = xy(chance.fraction() as f32 - 0.5, chance.fraction() as f32 - 0.8);
		s.room[s.live] = Spark { at: at, speed: way, life: 0.5 + chance.fraction() as f32 };
		s.live += 1;
	}
}

fn step(s: *Sparks)
{
	let i = 0;
	while i < s.live do {
		let spark = &s.room[i];
		spark.speed.y += 1.5 * STEP;
		spark.at.x += spark.speed.x * STEP;
		spark.at.y += spark.speed.y * STEP;
		spark.life -= STEP;
		if spark.life <= 0.0 {
			s.live -= 1;
			s.room[i] = s.room[s.live];
		} else {
			i += 1;
		}
	}
}

pub fn draw(c: Canvas, s: *Sparks)
{
	for i in 0..s.live {
		c.circle(s.room[i].at, 0.006, graphics.GOLD);
	}
}

tests
{
	fn sparks_live_and_end_in_one_array()
	{
		let chance = random.Random(1);
		let s = Sparks { };
		burst(&s, xy(0.5, 0.5), 150, &chance);
		burst(&s, xy(0.5, 0.5), 150, &chance);
		for quarter in 0..7 {
			io.println(f"after {15 * quarter:>2} steps {s.live:>3} sparks");
			for 0..15 {
				step(&s);
			}
		}
		assert(s.live == 0);
	}
}
```

```text output
after  0 steps 200 sparks
after 15 steps 200 sparks
after 30 steps 200 sparks
after 45 steps 156 sparks
after 60 steps 105 sparks
after 75 steps  54 sparks
after 90 steps   0 sparks
ok sparks.sparks_live_and_end_in_one_array
anti test: 1 tests in 1 modules, 0 modules failed
```

A spark that ends gives its place to the last one, so the first `live` places are always the ones in use. The loops run to `live` and never ask whether a place is empty. Use this form for all that comes and goes in a game, such as shots, enemies and drops of rain.

Cost: 200 sparks take 4,000 bytes, reserved once. A new spark is the store of its 20 bytes, and one that ends is the copy of another.

### What you know

A game in Java is written to make no garbage in a frame, since the collector may stop the program at any time. C and C++ have no collector, and `malloc` in a frame is avoided all the same. It takes a lock and sometimes asks the system for memory.

### The feature

The loop over `frames()` does these things between two turns of your code, in this order.

1. It ends the last frame. raylib sends the corners to the card and shows the picture, and waits for the screen with `vsync`.
2. raylib measures the time of the frame and collects the keys, the mouse and the other events.
3. It fills the music that plays, as `audio.update()` of [chapter 23]({{% relref "23-audio" %}}) does.
4. It asks whether the user wants to close the window. If so, it closes the window and the loop ends.
5. It reads the size of the window, places the square in it and gives your code the canvas.

Your part of the frame has an order that works for every game: read the keys, take the steps, draw. What it uses is made before the loop.

| In a frame, leave out | Do this |
|---|---|
| `Texture.load`, `Font.load`, `audio.load` | load before the loop |
| `text.format` for a score | hand the `f"..."` to `f.text` |
| `alloc` for each thing that appears | keep an array of the most there can be, and a count |
| a `List` that grows without a limit | the same array and count |
| `io.println` | print after the loop, or draw the number |
| reading and writing files | do it when a level starts or ends |

The array with a count does not keep an order, since the last thing moves into the gap. Where the order matters, as in a list of scores, move the later elements down by one place. [A complete game](#a-complete-game) uses the array for its stars.

### How it works

raylib collects the corners of a frame in one buffer and sends it when the frame ends. The card takes them in pieces, which are called draw calls. A piece holds shapes with one image and of one kind, so a change of either starts the next piece. Most shapes and the text of the font of raylib share one image and one kind. Lines, ellipses and gradients of a circle are of another kind, `circle_lines` of a third, and each `Texture` and each loaded `Font` has an image of its own.

The buffer has room for 8,192 quads and 256 pieces. A frame that needs more is sent in parts, with the same picture.

The library holds itself to the rule that a frame allocates nothing. Its test `std_graphics_allocations` counts the allocations of a thousand rounds of all shapes, texts and questions over the recorder, and finds 0. The functions of raylib that draw and send the corners call no allocator either. What the system and the driver of the card do below them is their own matter.

### What it costs

| Cost | Count |
|---|---|
| Heap allocations of a frame | 0 |
| Locks | that of the table of the handles, once per `texture` and twice for a `text_ex` of up to 255 bytes. Each piece of music that plays takes the lock of the mixer once |
| A shape | one compare, one product of two matrices, and its corners |
| A draw call | one for each change of image or kind |
| `frames()` between two turns | the events, the clock, and the music that plays |
| The buffer of the corners | made once, when the window opens |

The types of the module are small values that a frame passes around on the stack.

```anti
//! name: sizes
import anti.graphics;
import anti.io;

fn main() -> int
{
	io.println(f"Vec2    {size_of(graphics.Vec2):>4}");
	io.println(f"Rect    {size_of(graphics.Rect):>4}");
	io.println(f"Color   {size_of(graphics.Color):>4}");
	io.println(f"Canvas  {size_of(graphics.Canvas):>4}");
	io.println(f"Window  {size_of(graphics.Window):>4}");
	io.println(f"Texture {size_of(graphics.Texture):>4}");
	io.println(f"Font    {size_of(graphics.Font):>4}");
	io.println(f"Call    {size_of(graphics.Call):>4}");
	return 0;
}
```

```text output
Vec2       8
Rect      16
Color      4
Canvas    64
Window    40
Texture   16
Font      16
Call      24
```

The time of a frame depends on the machine, so measure yours. `w.frame_time()` in a text in the corner is the first tool. [Chapter 21]({{% relref "21-performance" %}}) describes how to measure.

The choice: draw shapes of one kind and one image after each other where the layers allow it. This matters from thousands of shapes on.

### Pitfalls

- With `vsync` the number `frame_time()` is the time between two pictures and not the time of your code. Set `vsync: false` to see what the code takes.
- A frame that loads a file is late once, and the music may be silent for a moment.
- A thread may compute for the game, and must not draw. [Chapter 13]({{% relref "13-threads" %}}) shows how a worker hands its result back.

## A complete game

### In short

The game is called Stars. Stars and rocks fall, and the arrow keys move a basket. A star that touches the basket is a point. A star that falls past it costs a life, and so does a rock that touches it. The game ends after three lost lives, and Enter starts it again. P pauses a running game, and P again lets it go on.

The program uses every step of the chapter but images and the mouse. Read it from the end: `main` holds the loop, `draw` the picture and `Game` the rules. In `main` the name `f` is the frame, and a `fall` is one star or rock.

```anti tested
//! name: stars
import anti.graphics.{Canvas, Color, Key, Rect, Vec2, Window, xy};
import anti.math;
import anti.random;
import anti.time;

// The rules of the game, in units of the square and in seconds.
const STEP: f32 = 1.0 / 60.0;
const LONGEST: f32 = 0.25;
const MOST: int = 32;
const LIVES: int = 3;
const BASKET: Vec2 = Vec2 { x: 0.16, y: 0.04 };
const BASKET_TOP: f32 = 0.92;
const BASKET_SPEED: f32 = 0.9;
const RADIUS: f32 = 0.025;
const SLOWEST: f32 = 0.25;
const FASTEST: f32 = 0.60;
const FIRST_WAIT: f32 = 0.9;
const LEAST_WAIT: f32 = 0.3;

struct Fall
{
	at: Vec2 = Vec2 { x: 0.0, y: 0.0 },
	speed: f32 = 0.0,
	rock: bool = false,
}

class Game
{
	falls: [MOST]Fall = [Fall { }; MOST],
	live: int = 0,
	basket: f32 = 0.42,
	score: int = 0,
	lives: int = LIVES,
	wait: f32 = FIRST_WAIT,
	paused: bool = false,
	chance: random.Random,

	/// Start again. The random numbers go on where they were.
	fn restart(self)
	{
		self.live = 0;
		self.basket = 0.42;
		self.score = 0;
		self.lives = LIVES;
		self.wait = FIRST_WAIT;
	}

	/// Pause a running game, or let a paused one go on.
	fn toggle_pause(self)
	{
		if self.lives > 0 {
			self.paused = !self.paused;
		}
	}

	/// Add a star or a rock above the window, when there is room for one.
	fn add(self)
	{
		if self.live == MOST {
			return;
		}
		self.falls[self.live] = Fall {
			at: xy(self.between(RADIUS, 1.0 - RADIUS), -RADIUS),
			speed: self.between(SLOWEST, FASTEST),
			rock: self.chance.below(4) == 0,
		};
		self.live += 1;
	}

	fn between(self, low: f32, high: f32) -> f32
	{
		return math.lerp(low, high, self.chance.fraction() as f32);
	}

	/// Remove number `i`. The last one takes its place.
	fn remove(self, i: int)
	{
		self.live -= 1;
		self.falls[i] = self.falls[self.live];
	}

	/// Whether the square around `fall` touches the basket.
	fn caught(self, fall: *Fall) -> bool
	{
		return fall.at.x + RADIUS > self.basket && fall.at.x - RADIUS < self.basket + BASKET.x
			&& fall.at.y + RADIUS > BASKET_TOP && fall.at.y - RADIUS < BASKET_TOP + BASKET.y;
	}

	/// Take one step of the game, with the basket pushed to one side.
	fn step(self, push: f32)
	{
		if self.lives == 0 || self.paused {
			return;
		}
		self.basket = math.clamp(self.basket + push * BASKET_SPEED * STEP, 0.0, 1.0 - BASKET.x);
		self.wait -= STEP;
		if self.wait <= 0.0 {
			self.add();
			self.wait = math.max(LEAST_WAIT, FIRST_WAIT - 0.02 * self.score as f32);
		}
		let i = 0;
		while i < self.live do {
			let fall = &self.falls[i];
			fall.at.y += fall.speed * STEP;
			if self.caught(fall) {
				if fall.rock {
					self.lives -= 1;
				} else {
					self.score += 1;
				}
				self.remove(i);
			} else if fall.at.y > 1.0 + RADIUS {
				if !fall.rock {
					self.lives -= 1;
				}
				self.remove(i);
			} else {
				i += 1;
			}
			if self.lives == 0 {
				return;
			}
		}
	}
}

fn star(c: Canvas, at: Vec2)
{
	let here = c.move(at.x, at.y).scale(RADIUS);
	here.triangle(xy(0.0, -1.0), xy(0.87, 0.5), xy(-0.87, 0.5), graphics.GOLD);
	here.triangle(xy(0.0, 1.0), xy(0.87, -0.5), xy(-0.87, -0.5), graphics.GOLD);
}

/// Write `message` in the middle of the window, `size` high.
fn centred(c: Canvas, y: f32, size: f32, message: str, color: Color)
{
	c.text(xy(0.5 - c.text_width(size, message) / 2.0, y), size, message, color);
}

fn draw(c: Canvas, g: *Game)
{
	c.rect_gradient_v(c.bounds, graphics.DARKBLUE, graphics.BLACK);
	for i in 0..g.live {
		let fall = &g.falls[i];
		if fall.rock {
			c.poly(fall.at, 7, RADIUS, 15.0, graphics.GRAY);
		} else {
			star(c, fall.at);
		}
	}
	c.rect(Rect { x: g.basket, y: BASKET_TOP, width: BASKET.x, height: BASKET.y },
		graphics.ORANGE);
	c.text(xy(0.02, 0.02), 0.05, f"{g.score}", graphics.WHITE);
	for i in 0..g.lives {
		c.circle(xy(0.97 - 0.05 * i as f32, 0.045), 0.015, graphics.RED);
	}
	if g.lives == 0 {
		centred(c, 0.4, 0.1, "Game over", graphics.WHITE);
		centred(c, 0.52, 0.04, "Press Enter to play again", graphics.LIGHTGRAY);
	} else if g.paused {
		centred(c, 0.4, 0.1, "Paused", graphics.WHITE);
		centred(c, 0.52, 0.04, "Press P to go on", graphics.LIGHTGRAY);
	}
}

fn push_of(w: Window) -> f32
{
	let push: f32 = 0.0;
	if w.key_down(Key.LEFT) {
		push -= 1.0;
	}
	if w.key_down(Key.RIGHT) {
		push += 1.0;
	}
	return push;
}

fn main() -> int
{
	let w = graphics.open("Stars") catch fatal;
	let g = Game { chance: random.Random(time.wall() as u64) };
	let left: f32 = 0.0;
	for f in w.frames() {
		if w.key_pressed(Key.P) {
			g.toggle_pause();
		}
		if w.key_pressed(Key.ENTER) && g.lives == 0 {
			g.restart();
		}
		let push = push_of(w);
		left += math.min(w.frame_time(), LONGEST);
		while left >= STEP do {
			g.step(push);
			left -= STEP;
		}
		draw(f, &g);
	}
	return 0;
}

tests
{
	fn a_star_in_the_basket_is_a_point()
	{
		let g = Game { chance: random.Random(1) };
		g.falls[0] = Fall { at: xy(0.5, 0.9), speed: 0.3 };
		g.live = 1;
		g.step(0.0);
		assert(g.score == 1 && g.live == 0 && g.lives == LIVES);
	}

	fn a_star_counts_as_soon_as_it_touches_the_basket()
	{
		let g = Game { chance: random.Random(1) };
		g.falls[0] = Fall { at: xy(0.60, 0.93), speed: 0.3 };
		g.falls[1] = Fall { at: xy(0.61, 0.93), speed: 0.3 };
		g.live = 2;
		g.step(0.0);
		assert(g.score == 1 && g.live == 1 && g.falls[0].at.x == 0.61);
	}

	fn a_star_that_is_missed_costs_a_life()
	{
		let g = Game { chance: random.Random(1) };
		g.falls[0] = Fall { at: xy(0.1, 1.02), speed: 0.5 };
		g.live = 1;
		g.step(0.0);
		assert(g.score == 0 && g.live == 0 && g.lives == LIVES - 1);
	}

	fn one_seed_gives_one_game()
	{
		let a = Game { chance: random.Random(7) };
		let b = Game { chance: random.Random(7) };
		for 0..600 {
			a.step(0.0);
			b.step(0.0);
		}
		assert(a.live == b.live && a.falls[0].at == b.falls[0].at);
	}

	fn a_paused_game_stands_still_and_says_so()
	{
		let g = Game { chance: random.Random(1) };
		g.falls[0] = Fall { at: xy(0.1, 0.5), speed: 0.3 };
		g.live = 1;
		g.toggle_pause();
		g.step(1.0);
		assert(g.falls[0].at.y == 0.5 && g.basket == 0.42);
		let w = graphics.open("Stars") catch fatal;
		for f in w.frames() {
			draw(f, &g);
		}
		let texts = graphics.count(graphics.Shape.Text);
		assert(texts == 3);
	}

	fn a_game_that_is_over_cannot_be_paused()
	{
		let g = Game { chance: random.Random(1) };
		g.lives = 0;
		g.toggle_pause();
		g.restart();
		g.step(1.0);
		assert(!g.paused && g.basket > 0.42);
	}

	fn the_end_of_the_game_is_shown()
	{
		let g = Game { chance: random.Random(1) };
		g.lives = 0;
		let w = graphics.open("Stars") catch fatal;
		for f in w.frames() {
			draw(f, &g);
		}
		let texts = graphics.count(graphics.Shape.Text);
		assert(texts == 3);
	}
}
```

```text output
ok stars.a_star_in_the_basket_is_a_point
ok stars.a_star_counts_as_soon_as_it_touches_the_basket
ok stars.a_star_that_is_missed_costs_a_life
ok stars.one_seed_gives_one_game
ok stars.a_paused_game_stands_still_and_says_so
ok stars.a_game_that_is_over_cannot_be_paused
ok stars.the_end_of_the_game_is_shown
anti test: 7 tests in 1 modules, 0 modules failed
```

Build it with `antic stars.anti` and start `./stars`.

- `Game` holds all that changes. It draws nothing and knows no window, so five of its seven tests need none.
- `falls` is an array with a count. `add` puts a new one behind the last, and `remove` moves the last one into the gap. `step` stays at the place `i` after a `remove`, since another one stands there now.
- `chance` is a generator of [chapter 14]({{% relref "14-files-time-system" %}}). Each game has one from start to end, so the field holds the generator itself and no pointer to it. A field that holds an object is why `Game` is a class and not a struct. `main` starts it from the clock, so each game differs. A test starts it from a number, so each run is the same.
- `caught` compares the square around a star with the basket. A star counts as soon as it touches the basket, also at a side, and so does a rock.
- `toggle_pause` pauses a running game alone. `draw` then writes how to go on, so nobody waits before a game that stands still.
- `centred` puts a message in the middle with the width of its text.
- `star` draws into a canvas that is scaled to the size of a star, so its corners are written in units of the star.
- `push` is read once per frame and used in each step. `key_pressed` is read outside the steps.
- All numbers of the rules stand at the top. Change `FIRST_WAIT` or `FASTEST` to change how hard the game is.

Cost: the game itself takes no block of the heap. It is a local of `main`, with the generator and the 512 bytes of the array inside it. A frame allocates nothing.

### What you can change

Each of these is a small step from here.

- Let `FASTEST` grow with the score.
- Give a star a colour of `graphics.hsv` by its speed.
- Keep the best score in a file with [`anti.json`]({{% relref "24-json" %}}), written when a game ends.
- Draw the basket with an image of your own.
- Add a sound for a star and one for a rock. [Chapter 23]({{% relref "23-audio" %}}) shows how, with a second game.
