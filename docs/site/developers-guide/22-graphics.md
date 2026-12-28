---
title: "Graphics"
description: "How to open a window and draw in it with anti.graphics: shapes, colours, movement, input, text, images, sprites, images that the program draws itself, tests of a drawing, and a complete game."
summary: "How to draw in a window with `anti.graphics`, step by step. You learn to draw shapes and texts, to move them, to read the keyboard and the mouse, to draw animated figures from an image file, to draw in an image of your own, and to test a drawing without a window. The chapter ends with one complete small game."
date: 2026-12-23T12:00:00+01:00
lastmod: 2026-12-28T10:00:00+01:00
draft: true
weight: 220
tags: [compilers, programming-languages]
keywords: [graphics, window, drawing, raylib, animation, input, text, images, sprites, transparency, render texture, offscreen, game loop, game]
---

In this chapter you learn to draw in a window. It starts with an empty window and ends with a complete small game. You use the module `anti.graphics`, and the only thing you need for it is the line `import anti.graphics;`.

The module does its work with raylib, a C library for games. raylib is part of the Anti package for all six targets, and the build links it into your program. You do not download anything, and you do not need an option or a set-up call.

Each section adds one step. It opens with "In short", which tells what the step is for, shows a small program and says what it costs. If you are learning, read those parts first. The parts after them contain every rule, how the library works and the exact cost. [Chapter 23]({{% relref "23-audio" %}}) adds sound.

| You want to | Section |
|---|---|
| open a window and choose its size | [A window](#a-window) |
| draw a picture and choose its colours | [Shapes and colours](#shapes-and-colours) |
| let something move at the same speed on every screen | [Movement at the same speed on every computer](#movement-at-the-same-speed-on-every-computer) |
| react to the keyboard, the mouse or a gamepad | [Keys and mouse](#keys-and-mouse) |
| write a score or a menu | [Text and fonts](#text-and-fonts) |
| show a picture from a file | [Images](#images) |
| draw an animated figure, or a small picture that is part of a larger one | [Sprites](#sprites) |
| draw something once and show it many times, or keep what you drew | [Images you draw yourself](#images-you-draw-yourself) |
| draw an object at any place, size and angle | [Moving the canvas](#moving-the-canvas) |
| check a drawing without a window | [Testing what you draw](#testing-what-you-draw) |
| know what happens in a frame and what it costs | [A frame](#a-frame) |
| read a whole game | [A complete game](#a-complete-game) |

Four rules apply in the whole chapter.

- You give a position as a part of a square, for example 0.5 for the middle. You never give it in pixels.
- The program draws the whole picture again for every frame. A frame is one picture on the screen.
- Only the main thread opens the window and draws. The main thread is the one that runs `main`.
- Drawing a frame reserves no memory.

The programs use structs from [chapter 8]({{% relref "08-structs-enums" %}}), arrays from [chapter 12]({{% relref "12-memory" %}}) and the `tests` blocks from [chapter 19]({{% relref "19-tests" %}}). Copy a program into a file with the name in its first line, such as `hello_window.anti`. Then build it with `antic hello_window.anti`.

Many programs here end with a `tests` block. For example, `anti test flower.anti` runs the tests in `flower.anti`. `anti test` opens no window. Instead, it records what the program draws in a list. A test can read that list and check, for example, where a shape was drawn. [Testing what you draw](#testing-what-you-draw) describes the list.

## A window

### In short

A program opens a window and then runs a loop. The loop runs once for every picture that the screen shows. Such a picture is called a frame. In every turn, the loop draws the whole frame again. The loop stops when the user closes the window. This program shows a pink circle on a light grey background.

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

Build it with `antic hello_window.anti` and start `./hello_window`. The escape key or the close button closes the window.

`graphics.open("Hello")` opens a window with the title "Hello". If no window can be opened, `catch fatal` stops the program with a message.

In the loop, `f` is a `Canvas`. A canvas is the object that you draw on, and you get a new one for each frame. The program first fills the window with a light grey, and then draws the circle. `xy(0.5, 0.5)` is the middle of the window, whatever the size of the window is. The window closes when the loop ends, so the program does not have to close it.

If your program only prints and reads lines, you need no window. `anti.io` from [chapter 1]({{% relref "01-getting-started" %}}) is enough.

Cost: the executable contains the used parts of raylib. Memory is reserved when the window opens, but not when a frame is drawn.

### Compared with Java, C and C++

In C you need a library to open a window, such as SDL, GLFW or raylib. You also need its header files and the right options for the linker. The linker is the tool that joins the parts of a program into one executable.

Java has Swing and JavaFX. There you hand control to an event loop, and the library calls your code when it is time to draw.

In all of them, you give a position in pixels. Screens have different numbers of pixels, so the same program looks different on every screen. You have to correct that with your own calculations.

### All the rules

These are the parts of `hello_window`.

- `import anti.graphics.{xy};` lets you write `xy` without the name of its module. It also makes `graphics` available, as a plain import does.
- `graphics.open(title)` opens a window in the centre of the monitor. Its size is two thirds of the monitor.
- `for f in w.frames()` runs once per frame, as often as the screen shows a new picture. `f` is the canvas of that frame, and all functions for drawing belong to it. The user sees what you drew when the body of the loop ends.
- Each frame starts with `f.clear(color)` and draws everything again. If you want to remember something from one frame to the next, store it in a variable that you declare before the loop.
- The window closes at the end of the loop.

### The unit square

A window can have any size and shape, and the user can change it. That is why you do not draw in pixels. All positions and sizes are given in units of a square. This is the largest square that fits in the window, and it is in the centre of the window.

The top left corner of the square is `(0.0, 0.0)` and the bottom right corner is `(1.0, 1.0)`. So `y` becomes larger when you go down. One unit is equally long in both directions, so a circle is round in every window.

If the window is wider than it is high, it also shows a part to the left and to the right of the square. If it is higher than it is wide, it shows a part above and below the square.

Two fields of the canvas help you with this. `f.bounds` is the rectangle of the whole window, in the same units. `f.pixel` is the length of one pixel, which you can use to draw the thinnest line that the screen can show.

The next module draws a badge in the top right corner of the window. Its test opens three windows of different sizes and prints what each of them shows.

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

The first window is wider than it is high, so `x` runs from -0.39 to 1.39 instead of from 0.00 to 1.00. The second one is higher than it is wide, so there `y` starts below 0.00. The third is a square and shows exactly the unit square.

The function `badge` calculates its place from `c.bounds`. The badge therefore has another position in each window, but it is always in the corner. Use `f.bounds` in this way for everything that belongs at an edge of the window, such as a score. Draw the game itself inside the unit square, because every window shows the whole square.

### The size and the flags

`graphics.open(title)` is a short form. It makes a `graphics.Window { }` with the default values and calls `start(title)` on it. If you want another kind of window, make the `Window` yourself and set the fields that you want to change.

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

This window is 800 by 600 points, and the user cannot change its size. A point is the unit in which the operating system measures windows. A dense screen, such as the Retina screen of a Mac, has two pixels per point in each direction.

| Field | Default | Meaning |
|---|---|---|
| `width`, `height` | 0, which is two thirds of the monitor | the size in screen points, at most the size of the monitor |
| `resizable` | `true` | the user can change the size |
| `vsync` | `true` | a frame waits until the screen is ready for the next picture |
| `highdpi` | `true` | the window uses every pixel of a dense screen |
| `msaa` | `true` | edges look smooth, because four samples are taken for each pixel |
| `fullscreen` | `false` | the window takes over the whole monitor |
| `maximized` | `false` | the window opens maximized |
| `borderless` | `false` | the window has no border and is as large as the monitor |

With `fullscreen`, `maximized` or `borderless`, the values of `width` and `height` are not used at first. If the window later leaves `maximized` or `borderless`, it gets that size.

The size in points only matters for the window. You still draw in units of the square.

These are the functions of a window.

| Function | What it does |
|---|---|
| `start(title)` | opens the window. It can fail |
| `frames()` | gives the `for` loop the canvas of each frame |
| `close()` | closes the window before the loop has ended |
| `time()` | returns the seconds since the window opened, as an `f64` |
| `frame_time()` | returns the seconds that the last frame took, as an `f32` |
| `set_target_fps(n)` | limits the program to at most `n` frames per second |
| `toggle_borderless()` | switches to a borderless window of the size of the monitor, and back |
| `screen_width()`, `screen_height()` | return the size of the window in points, or 0 before it is open |
| `monitor_width()`, `monitor_height()` | return the size of the monitor in points |

You can ask for the size of the monitor before you open the window. This is useful if the size of your window depends on it, as here.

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

The call of `monitor_width()` already creates the window, but keeps it hidden. It uses the flags that the fields contain at that moment. `start` then makes the window visible. For this reason, set `width` and `height` after you ask for the monitor size, and set all other fields before it. If another field changed in between, `start` fails, and its message names the field.

### When no window opens

`open` and `start` can fail for three reasons.

| Error | Reason |
|---|---|
| `graphics.NoDisplay` | the system cannot give the program a window, for example on a server without a display |
| `graphics.NotMainThread` | the call was made on another thread than the main thread |
| a plain `Error` | a window is already open, or a flag changed after you asked for the monitor size |

Some programs want to do something else when there is no display. Such a program checks the type of the error with `as?`.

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

Here the variable `missing` only has a value if the error is a `NoDisplay`. In that case the program prints a message of its own. In every case it returns 1, so that the caller knows that it failed.

### How it works

A `Window` is a struct that contains the flags, the size and a handle. A handle is a number that refers to an entry in a table of the runtime. The runtime is the library that is part of every Anti program. A file in [chapter 14]({{% relref "14-files-time-system" %}}) uses the same kind of handle.

If you copy an open window, the copy refers to the same window. If you use a window that was already closed, the program stops. The message starts with `stale handle in`, followed by the name of the function. This happens in dev builds and in release builds.

raylib draws with OpenGL, the interface through which programs talk to the graphics card. raylib can only have one window at a time, so your program can have only one as well. After the window has closed, you can open another one. One restriction applies then. If the first window had `highdpi` or `msaa` turned on, the next window cannot turn it off, because raylib keeps both settings. When the program ends, it closes everything that is still open.

raylib writes messages about what it does to the standard output. These lines start with `INFO:` or `WARNING:`. Call the next function before you open the window to hide the `INFO:` lines. Use `LOG_NONE` instead of `LOG_WARNING` if you want to hide the warnings too.

```anti
import anti.c;
import anti.raylib as rl;

fn quiet()
{
	rl.SetTraceLogLevel(rl.TraceLogLevel.LOG_WARNING as c.int);
}
```

The module `anti.raylib` gives you all functions of raylib. Use it when you need more than `anti.graphics` offers. Examples are a shader, a camera in three dimensions, or a picture that is drawn into another picture. A shader is a small program that runs on the graphics card.

The build is different on two systems.

- On a Mac, the linker needs the frameworks of Apple, which are the libraries of macOS. It reads them from the Command Line Tools, because their licence does not allow Anti to include them in the package.
- A program with a window for Linux links with glibc, the usual C library of Linux. It needs the OpenGL and X11 libraries of the system.

Chapters [20]({{% relref "20-targets" %}}) and [17]({{% relref "17-c-interop" %}}) give the details.

### What it costs

The heap is the memory that a program reserves and frees while it runs. A lock makes sure that only one thread at a time uses something, and taking it costs a little time.

| What | Cost |
|---|---|
| The executable | the parts of raylib that the program uses. `hello_window` is 527,632 bytes in a release build for macos-arm64. A program that prints one line is 51,520 bytes. Both were measured with antic 0.3.0 |
| A `Window` | 40 bytes, and one struct on the heap that its handle refers to |
| Opening a window | raylib and the system reserve memory, once |
| A call on the open window | one comparison of the handle, without a lock |
| A frame | no memory is reserved on the heap. [A frame](#a-frame) lists the other costs |

Which form to use: call `graphics.open` if the default window is good enough. Write a `Window` literal if you want to choose the size or a flag.

### What to watch out for

- Do not give positions in pixels, as you do with raylib. The window ends near 1.0, so a position such as 200 is far outside it.
- Call `clear` in every frame. Otherwise the frame starts with whatever was still in the memory of the graphics card, which is often an older frame.
- `break` leaves the loop but does not close the window. The window closes when you call `w.close()`, or when the program ends.
- You can only open a window on the main thread. macOS requires this, and Anti requires it on every system.
- The escape key closes the window. If your game uses this key for a menu, call `rl.SetExitKey(0)` from `anti.raylib` after the window has opened.
- F12 saves a picture of the window, because raylib has this built in. The first file is `screenshot000.png` and the next one is `screenshot001.png`. The files are written to the directory from which the program was started. So do not use F12 for something else.

## Shapes and colours

### In short

A canvas has a function for each shape: rectangles, circles, lines, triangles and a few more. A shape that you draw later covers what is already there, as with paint. The next module draws a house with four shapes. Its test draws the house without a window, and prints what was drawn.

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

The function `house` draws the wall, the roof, the door and a round window, in that order. The door and the round window must come after the wall, because otherwise the wall would cover them. The output shows the same four shapes in the same order, each with its position.

To see the house on the screen, call `house(f)` in the loop of `hello_window`, after `clear`. The function has a parameter of the type `Canvas`, so you can use it in any frame. It is common to divide a picture in this way, with one function for each object.

Cost: the graphics card receives four corners for a rectangle. For a circle it receives 20 corners at a radius of 10 pixels, and 128 at a radius of 400 pixels. No shape reserves memory.

### Compared with Java, C and C++

In Java, a `Graphics2D` remembers a current colour and a current stroke, which is the style of the lines. Every call uses them until you set another one. The renderer of SDL in C works the same way. A canvas in Anti does not remember such settings. You pass the colour and the thickness in every call that needs them.

### All the rules

| Function of the canvas | What it draws |
|---|---|
| `clear(color)` | fills the whole window with one colour, and covers everything drawn before |
| `rect(r, color)` | a filled rectangle |
| `rect_lines(r, thick, color)` | the edges of a rectangle. The lines are inside the rectangle |
| `rect_gradient_v(r, top, bottom)` | a rectangle that changes from one colour at the top to another at the bottom |
| `circle(at, radius, color)` | a filled circle with its centre at `at` |
| `circle_lines(at, radius, color)` | the edge of a circle, as the thinnest possible line |
| `circle_gradient(at, radius, inner, outer)` | a circle that changes from one colour in the centre to another at the edge |
| `ellipse(at, rx, ry, color)` | a filled ellipse with its centre at `at` |
| `line(a, b, thick, color)` | a line from `a` to `b` |
| `triangle(a, b, c, color)` | a filled triangle. The corners can be in any order |
| `poly(at, sides, radius, degrees, color)` | a filled polygon with equal sides, turned by `degrees`. If `sides` is less than 3, it counts as 3 |
| `square(color)` | the unit square of the canvas |
| `text(at, size, f, color)` | a text with its top left corner at `at` |
| `text_ex(font, at, size, f, color)` | a text in a font that you loaded |
| `texture(t, at, width, tint)` | an image with its top left corner at `at` |
| `sprite(s, at, width, tint)` | a part of an image, with its top left corner at `at`. [Sprites](#sprites) describes it |

A position or a size is a `Vec2`, a struct with the fields `x` and `y`. The function `xy(x, y)` makes one. A rectangle is a `Rect`, such as `Rect { x: 0.1, y: 0.1, width: 0.3, height: 0.2 }`. Its `x` and `y` are the position of its top left corner.

All these numbers have the type `f32`. A literal such as `0.1` gets that type automatically. You must convert an `int` with `as f32`.

A colour consists of four numbers from 0 to 255: red, green, blue and alpha. The alpha says how much the colour covers. With alpha 255 it covers everything below it, and with alpha 0 it is invisible. These are the ways to get a colour.

| You write | You get |
|---|---|
| `graphics.RED` | a colour with a name |
| `graphics.hex(0xFF8800FF)` | the colour of eight hexadecimal digits. The last two are the alpha |
| `graphics.hsv(hue, saturation, value)` | the colour for a hue from 0.0 to 360.0. The other two numbers go from 0.0 to 1.0 |
| `c.fade(0.5)` | the colour `c` with half of the full alpha |
| `a.lerp(b, t)` | a colour between `a` and `b`. With `t` as 0.0 you get `a`, and with 1.0 you get `b` |
| `c.brightness(k)` | a lighter `c` if `k` is between 0.0 and 1.0, and a darker one if `k` is between -1.0 and 0.0 |

`hsv` describes a colour in another way than red, green and blue. The hue is the place on the colour circle: 0.0 is red, 120.0 is green and 240.0 is blue. The saturation says how strong the colour is, and the value says how bright it is.

The names of the colours are the names that raylib uses.

| Group | Names |
|---|---|
| Greys | `WHITE`, `RAYWHITE`, `LIGHTGRAY`, `GRAY`, `DARKGRAY`, `BLACK` |
| Reds and yellows | `RED`, `MAROON`, `ORANGE`, `GOLD`, `YELLOW`, `PINK`, `MAGENTA` |
| Greens and blues | `LIME`, `GREEN`, `DARKGREEN`, `SKYBLUE`, `BLUE`, `DARKBLUE` |
| Purples and browns | `PURPLE`, `VIOLET`, `DARKPURPLE`, `BEIGE`, `BROWN`, `DARKBROWN` |
| No colour | `BLANK`, whose alpha is 0 |

The functions for colours do not need a window. The next program prints the four numbers of a few colours.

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

The columns of the output are red, green, blue and alpha. "dusk" is halfway between "day" and "night". "glass" has the same red, green and blue as "day", but its alpha is 63 instead of 255.

You can call `fade`, `lerp` and `brightness` only on a colour that is stored in memory, such as a variable. A constant is not stored anywhere, so the compiler gives an error for `graphics.RED.fade(0.5)`. Put the colour in a variable first, as the program above does with `day`.

```anti refused
//! error: calling `Color.fade` needs a place
import anti.graphics;

let half = graphics.RED.fade(0.5);
```

### How it works

Each function of the canvas calls a function of raylib. Its documentation gives the name of that function. For example, `rect` calls `DrawRectangleRec`.

raylib writes the corners of the shape into a buffer, which is a block of memory where they wait. For each corner it stores a position, a colour and a place in an image. When the frame ends, the graphics card fills the triangles between the corners.

A circle is drawn as a polygon. The number of sides depends on the size. The library calculates it with the rule of raylib, so that the edge is at most half a pixel away from the real circle. A circle with a radius of 10 pixels has 10 sides. With a radius of 100 pixels it has 32 sides, and with 400 pixels it has 63.

### What it costs

raylib counts four corners as one quad. The buffer has room for 8,192 quads. This table shows how many corners each shape needs.

| Shape | Corners |
|---|---|
| `rect`, `square`, `triangle`, `rect_gradient_v`, `texture`, `sprite` | 4 |
| `rect_lines` | 16 |
| `line` | 6 |
| `circle` | 4 for every two sides. If the number of sides is odd, the last side also needs 4 |
| `poly` | 4 for each side |
| `circle_lines` | 2 for each side |
| `ellipse`, `circle_gradient` | 108, whatever the size is |
| `text`, `text_ex` | 4 for each visible character |
| `clear` | none. raylib first sends the earlier shapes to the graphics card, and the card then fills the window itself |

A `Color` is 4 bytes, a `Vec2` is 8 bytes and a `Rect` is 16 bytes. No function in the table reserves memory. `text_ex`, `texture` and `sprite` look up the font or the image in the table of handles, and they lock that table while they do so. The other functions use no lock.

Which form to use: a rectangle is the cheapest shape, and an image costs as much as a rectangle. If you have a drawing of a hundred circles that never changes, it is cheaper to draw it as one image. [Images you draw yourself](#images-you-draw-yourself) shows how.

### What to watch out for

- The order of the calls decides what is on top. Draw the background first and the score last.
- `circle_lines` has no parameter for the thickness. To draw a thick ring, draw a large circle, and then a smaller one in the colour of the background on top of it.
- `f.rect(Rect { x: 0.0, y: 0.0, width: 1.0, height: 1.0 }, color)` fills only the unit square. In a wide window, the parts to the left and right of the square do not change. Use `clear(color)` or `rect(f.bounds, color)` to fill the whole window.
- A `line` with the thickness 0.0 draws nothing. A round shape with a radius of 0.0 or less also draws nothing. The thinnest line that you can draw has the thickness `f.pixel`.

## Movement at the same speed on every computer

### In short

To make something move, you draw it at a slightly different place in every frame. But how far should it move per frame? One screen shows 60 frames per second and another shows 144. If the distance per frame is fixed, the game runs faster on the second screen.

Games solve this by calculating the movement in steps that all have the same length, such as a 60th of a second. In each frame, the program checks how much time has passed since the last one. It then does as many steps as fit in that time.

The next program shows why this matters. A ball falls for one second, at four different frame rates. The program calculates how far it falls in two ways: once with the length of each frame, and once with fixed steps. It needs no window.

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

The column "by frame" shows a different distance for every frame rate. With steps, all four distances are the same, so the game behaves the same on every screen.

In `by_step`, the variable `left` contains the time for which no step has been done yet. It starts at half a step. Without that, a rounding error could add or lose a step at the end.

Cost: one addition and one comparison per frame. Each step costs a subtraction, a comparison and the work of the step itself, 60 times a second.

### Compared with Java, C and C++

Suppose a program moves something by a fixed distance in each frame. At 120 frames per second it then runs twice as fast as at 60. The common solution is to multiply every speed by the time of the last frame.

That solution has its own problem, because the result still depends on the frames. If one frame takes a long time, a ball moves so far at once that it passes through a wall. You also never get the same result twice, because the frame times are different in every run.

### All the rules

`w.frame_time()` returns how many seconds the last frame took. The loop adds this to the time that is left over, and does one step for every whole `STEP` in it. What remains is kept for the next frame. In the next program, a ball bounces off the four sides of the square.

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

- `step` changes the position of the ball but draws nothing. The loop draws the ball but does not change it. Because of this separation, a test can call `step` without a window.
- A speed is given in units of the square per second. With a speed of `0.4`, the ball crosses the square in two and a half seconds. Each step multiplies the speed by `STEP`.
- On a fast screen, some frames contain no step. On a slow screen, one frame can contain more than one step. The ball moves at the same speed on both.
- `LONGEST` limits the time that one frame can add. Suppose the system stops the program for a minute. Without the limit, the program would then do 3,600 steps at once.

Some movements are only decoration, and no rule of the game depends on them. For these you can use the clock of the window. For example, `math.sin(w.time() as f32)` moves back and forth between -1.0 and 1.0. You can use it for a flag or for a star that twinkles.

### How it works

raylib reads the clock at the end of each frame. It stores how much time has passed since the end of the frame before. `frame_time` returns that number, so it is about the frame that has already finished.

In the first frame of a program, the number is 0.0. In the second frame, it is the time since the window opened. That includes the time in which the program loaded its files, so it can be long. `LONGEST` limits this time too.

With `vsync`, the end of a frame waits until the screen shows the picture. The loop therefore runs as often as the screen shows a new picture. `set_target_fps(n)` also waits, until 1/n of a second has passed.

While the window is minimized, raylib waits for an event. The loop stops during that time, and so does the music. Each event lets the loop run for one frame. The return of the window is such an event. After each wait, raylib starts measuring time again, so the game does not try to catch up on the pause.

### What it costs

| What | Cost |
|---|---|
| `frame_time()`, `time()` | one comparison and one call of raylib. No lock is used and no memory is reserved |
| A frame without a step | one addition and two comparisons. One of the comparisons is for `LONGEST` |
| Memory | one `f32` variable that is declared before the loop |

Which one to use: use fixed steps for everything that belongs to the rules of the game. Examples are a speed, a hit and a score. Use `w.time()` for things that only change how the game looks.

### What to watch out for

- If calculating one step takes longer than `STEP`, the program cannot keep up. Each frame then has more steps to do than the one before. `LONGEST` puts a limit on this, and the game runs slower than the real time.
- An object that moves fast can jump over a thin wall. This happens if it moves further in one step than the wall is thick. At 60 steps per second, an object with a speed of 3.0 moves 0.05 per step.
- By default, the program waits for the screen because of `vsync`. If you turn `vsync` off and do not call `set_target_fps`, the loop draws as many frames as the processor can.

## Keys and mouse

### In short

The window can tell you which keys are down at this moment, and which keys went down since the last frame. You use the first for something that continues while the key is held, such as walking. You use the second for something that happens once, such as a jump. The next program has both. The player walks with the arrow keys or with A and D, and jumps with the space bar.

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

The function `read` asks for the keys and stores the result in an `Input`. The function `step` only uses that `Input` and never asks for a key. That is why the tests can play the game without a keyboard: they make an `Input` themselves. If your program only uses one key and has no rules to test, you can ask for the key directly in the loop.

Cost: each question about a key is one comparison, and raylib reads one element of an array.

### Compared with Java, C and C++

Swing and JavaFX call a listener function for each key and each mouse movement. A canvas in a web page does the same. SDL and GLFW give the program a queue of events, or call a function of yours for each event. In Anti the program asks when it needs to know, as in raylib.

### All the rules

| Function of the window | What it returns |
|---|---|
| `key_down(k)` | whether a key is held down now |
| `key_pressed(k)` | whether the key went down since the last frame |
| `key_released(k)` | whether the key was released since the last frame |
| `mouse()` | the position of the mouse, as a `Vec2` in units of the square |
| `mouse_down(b)` | whether a mouse button is held down now |
| `mouse_pressed(b)` | whether the button went down since the last frame |
| `mouse_wheel()` | the last turn of the wheel that the system reported since the last frame, or 0.0 if there was none |
| `gamepad_button_down(pad, b)` | whether a button of a gamepad is held down. The first gamepad is number 0 |

The keys are the values of the enum `graphics.Key`.

| Keys | Names |
|---|---|
| Letters and digits | `A` to `Z`, and `ZERO` to `NINE` |
| Arrows | `LEFT`, `RIGHT`, `UP`, `DOWN` |
| Moving in a text | `INSERT`, `HOME`, `END`, `PAGE_UP`, `PAGE_DOWN` |
| Large keys | `SPACE`, `ENTER`, `ESCAPE`, `TAB`, `BACKSPACE`, `DELETE` |
| Keys that you hold together with another key | `LEFT_SHIFT`, `LEFT_CONTROL`, `LEFT_ALT`, `LEFT_SUPER`, and the same names with `RIGHT` |
| Function keys | `F1` to `F12` |
| Punctuation | `COMMA`, `PERIOD`, `MINUS`, `EQUAL`, `SLASH`, `BACKSLASH`, `SEMICOLON`, `APOSTROPHE`, `GRAVE`, `LEFT_BRACKET`, `RIGHT_BRACKET` |
| Number block | `KP_0` to `KP_9`, `KP_ADD`, `KP_SUBTRACT`, `KP_MULTIPLY`, `KP_DIVIDE`, `KP_DECIMAL`, `KP_EQUAL`, `KP_ENTER` |
| Rarely used | `CAPS_LOCK`, `NUM_LOCK`, `SCROLL_LOCK`, `PRINT_SCREEN`, `PAUSE`, `KB_MENU` |
| Android phones | `BACK`, `MENU`, `VOLUME_UP`, `VOLUME_DOWN` |

The mouse buttons are `graphics.Mouse.LEFT`, `RIGHT` and `MIDDLE`. If a mouse has more buttons, they are `SIDE`, `EXTRA`, `FORWARD` and `BACK`. The buttons of a gamepad are the values of the enum `graphics.Pad`.

| Buttons of a gamepad | Names |
|---|---|
| The four buttons on the right | `A`, `B`, `X`, `Y`, placed as on an Xbox gamepad. `RIGHT_FACE_DOWN` and the similar names mean the same buttons |
| The cross on the left | `LEFT_FACE_UP`, `LEFT_FACE_DOWN`, `LEFT_FACE_LEFT`, `LEFT_FACE_RIGHT` |
| The shoulder buttons | `LEFT_TRIGGER_1`, `LEFT_TRIGGER_2`, and the same names with `RIGHT` |
| The middle | `MIDDLE_LEFT` for select, `MIDDLE_RIGHT` for start, and `MIDDLE` |
| The sticks when you push them down | `LEFT_THUMB`, `RIGHT_THUMB` |

There is no function that tells you that a gamepad button went down since the last frame. If you need this, store the answer of `gamepad_button_down` from the last frame and compare it with the new one.

The module has no ready-made buttons for the screen. To make one, you draw a rectangle and check whether the mouse is inside it. The next program counts how often you click its button.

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

`main` adds one to `clicks` when the left mouse button went down while the mouse was inside `BUTTON`. `draw` gives the button another colour when the mouse is on it.

`draw` receives the position of the mouse as a parameter. The test can therefore choose a position itself: first on the button, then next to it. Each call of `draw` makes four drawing calls, so `calls[1]` is the button of the first call and `calls[5]` is the button of the second call.

### How it works

The operating system can report a key or a button at any time. raylib collects these reports at the end of a frame and keeps two arrays. One contains the keys that were down in the last frame, and the other the keys that are down now.

`key_down` reads the second array. `key_pressed` compares the two arrays, so it is only true for one frame. If a key goes down and up again within one frame, neither array shows it, and no function reports it. The mouse buttons work in the same way.

A frame can contain no step of the game, or more than one. So do not call `key_pressed` inside a step. In a frame without a step you would miss the press, and in a frame with two steps you would count it twice. The program `input` asks once per frame and stores the answer in `input.jump`. After the first step it sets `input.jump` back to `false`.

raylib gives the position of the mouse in points of the screen. `mouse` converts that to units, with the size of the window. In a wide window, the values go from below 0.0 to above 1.0, in the same way as `f.bounds`.

### What it costs

| What | Cost |
|---|---|
| A question about a key or a button | one comparison of the handle and one call of raylib |
| `mouse()` | the same, and the calculation of the inverse of a small matrix. A matrix is a table of numbers |
| Memory | none. raylib has the arrays from the start |

Which form to use: `key_down` for something that continues while the key is held, and `key_pressed` for something that happens once.

### What to watch out for

- A `Key` is the name of a place on a keyboard with the American layout. On a German keyboard, `Key.Z` is the key with a Y on it.
- `anti.graphics` has no function that returns the text a user types. Use `rl.GetCharPressed()` from `anti.raylib` instead. Each call returns one of the characters typed in this frame, and 0 when there are no more.
- `anti.graphics` cannot read the sticks of a gamepad. Use `rl.GetGamepadAxisMovement` from `anti.raylib`.
- Two keys can be down at the same time. The function `read` above adds -1.0 for left and 1.0 for right. If you hold both, the player does not move.

## Text and fonts

### In short

`f.text(at, size, text, color)` draws a text. `at` is the position of its top left corner, and `size` is the height of a line in units of the square. The text therefore becomes larger when the window does. The text can be a literal or an `f"..."`, as with `io.println`. The next module draws a list of the best times.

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

The title and the two entries give seven texts: one for the title and three for each entry. The last of them is the time of "bob".

Each column starts at its own `x`: 0.1, 0.45 and 0.7. The columns therefore line up, even though the letters have different widths. `{e.points:05}` and `{e.time:.1f}` contain format specifications, which [chapter 3]({{% relref "03-values" %}}) describes.

Cost: four corners for each visible character. The text is written into 256 bytes that belong to the window. So an `f"..."` reserves no memory here.

### Compared with Java, C and C++

In C you usually build a text with `snprintf`, in a buffer whose size you have to guess. With raylib you can also call `TextFormat`, but it uses the same buffer again for later texts. In Java, `"Score " + n` makes a new `String` in every frame, and the garbage collector has to remove it later.

### All the rules

`text` uses the font that is built into raylib. Unicode is the standard that gives every character a number. This font has 224 characters, which are the numbers 32 to 255. That is enough for English and most languages of Western Europe. Every other character, such as the euro sign, is shown as a question mark. The letters of this font consist of small squares, which you can see when the text is large.

A `\n` in the text starts a new line. The new line is `size` lower than the one before.

If you want letters that look different, add a font file of the type TTF to your program and load it.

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

- `Font.load(path, size)` draws all letters of the font once into an image on the graphics card. In that image they are `size` pixels high. The window must be open when you call it.
- `text_ex` scales the letters of that image to the height you ask for. The text looks best if `size` is close to its height on the screen in pixels.
- A loaded font has 95 characters, from the space to `~`. It has no `é` and no `ß`, although the font of raylib has them. It shows a question mark instead. If you need other characters, load the font with `LoadFontEx` from `anti.raylib` and draw with its `DrawTextEx`.
- `font.unload()` frees a font before the window closes. The fonts that you did not unload are freed when the program ends.

To place a text in the middle, you need to know how wide it is. `text_width(size, f)` returns the width of a text that you draw with `text`. For `text_ex`, use `text_width_ex(font, size, f)`. If the text has more than one line, you get the width of the widest line.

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

The function `title` starts the text half its width to the left of the middle, so that the text is centred.

`anti test` has no font. There, every character counts as half as wide as the text is high. The four letters of `Anti` at size 0.1 are therefore 0.2 wide, and the title starts at 0.40. Because of this rule, a test gives the same number on every computer. In a real window, the function uses the real width.

### How it works

The parameter of `text` has the type `lang.Format`, which is the type of an `f"..."`. The canvas writes the text piece by piece into the 256 bytes that belong to the window. When 255 bytes are filled, it draws the complete characters among them. A character can need more than one byte, so the last one can still be incomplete. Then the canvas continues with the rest of the text. In this way it can draw a text of any length without reserving memory.

Each character is drawn as a rectangle that shows a part of the image of the font. The canvas looks up the character in the font, draws it and moves to the right by its width. `text_width` does the same without drawing. That is why its result is exactly the width that `text` uses.

### What it costs

| What | Cost |
|---|---|
| Memory reserved by `text`, `text_ex` and the two width functions | none, whatever the length of the text is |
| A character | two searches in the list of characters of the font, and one rectangle. A search stops when it finds the character, and does two comparisons for each entry. A space needs one search and no rectangle |
| Locks | none for `text` and `text_width`. `text_ex` and `text_width_ex` lock the table of handles, twice for a text of up to 255 bytes |
| The width of a text | one search for each character, and no rectangle |
| `Font.load` | reads the file and makes an image, once |
| A `Font` | 16 bytes, because it is a handle |

Which form to use: the font of raylib is fine for a score and for a first version. Load a font if the look matters, or if the text is large.

### What to watch out for

- Do not call `text.format` in a frame. It reserves memory for a text on the heap, and you have to delete that text. Pass the `f"..."` directly to `f.text`.
- The size is given in units of the square. If you write 20.0, as you would with raylib, the window shows only a part of one letter.
- Do not call `Font.load` inside the loop. It would read the file again in every frame, and none of these fonts would be freed before the program ends.

## Images

### In short

`graphics.Texture.load(path)` reads an image from a file and copies it to the graphics card. `f.texture(t, at, width, tint)` draws it. An image that is stored on the graphics card is called a texture. The next module draws a ship at any position and at any angle.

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

`sprite` first moves the canvas to the position of the ship and turns it. [Moving the canvas](#moving-the-canvas) explains `move` and `turn`. The point `(0.0, 0.0)` of the new canvas is the position of the ship. `texture` needs the top left corner of the image, so the program gives a point that is half the size to the left and half the size up. The middle of the image is then at `(0.0, 0.0)`, and the ship turns around its own centre.

`anti test` does not read image files. The test therefore works without a file `ship.png`.

Cost: the file is read once. Each time you draw the image, it costs as much as one rectangle, whatever the size of the image is.

### Compared with Java, C and C++

In Java, `ImageIO.read` returns a `BufferedImage`. It is stored in the memory of the program, and Swing draws it from there. SDL has two kinds: a surface is in the memory of the program, and a texture is on the graphics card. raylib has these two kinds as well. `anti.graphics` only has the texture.

### All the rules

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

- You can load files of the types PNG, BMP, GIF, QOI and DDS. JPEG does not work, because the raylib in the Anti package is built without it. If a GIF contains more than one picture, you get the first one.
- raylib recognizes the type from the ending of the file name, which must be all small letters or all capitals. A file without an ending does not load. A file that ends in `.Png` does not load either.
- You give the width in units. The height is calculated, so that the image keeps its shape.
- The tint is a colour that is multiplied with the colours of the image. With `WHITE` the image does not change. A white image gets the colour of the tint. If the tint has half the alpha, the image is half transparent.
- `load` fails if the file does not exist or does not contain an image of these types, and also if no window is open. On another thread than the main thread it fails with `graphics.NotMainThread`. `Font.load` fails for the same reasons.
- `t.unload()` frees an image before the window closes. The images that you did not unload are freed when the window closes.

A relative path starts at the directory from which the user started the program. That can be any directory. If your program comes with its own images, put them next to the executable. `os.program_dir()` from [chapter 14]({{% relref "14-files-time-system" %}}) returns the directory of the executable.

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

raylib unpacks the file in the memory of the program, copies the pixels to the graphics card and frees its own copy. A `Texture` is a handle, so a copy of it refers to the same image. If you use a texture that was unloaded, or whose window has closed, the program stops with the message `stale handle in`.

### What it costs

| What | Cost |
|---|---|
| `Texture.load` | reads the file, needs memory for the pixels for a short time, and keeps one small struct on the heap |
| Memory on the graphics card | 4 bytes per pixel for a PNG with colour and alpha |
| `texture` in a frame | 4 corners, and one lock of the table of handles. No memory is reserved |
| A `Texture` | 16 bytes, because it is a handle |

Which form to use: draw with shapes as long as you have not decided how the game should look. Use an image if the drawing has many parts, or if an artist makes it. Your program can also draw the image itself, as [Images you draw yourself](#images-you-draw-yourself) shows.

### What to watch out for

- Load an image before the loop. If you call `Texture.load` in the loop, the program reads the file again in every frame.
- If you draw an image larger than it is, you see its pixels as squares. Make the image as large as it will be on the screen.
- If you unload an image or a font, do it before you draw the first shape of a frame. The graphics card only draws when the frame ends. An image that you unload after you drew it in the same frame is not shown as it should be.
- `texture` always draws the whole image. To draw a part of an image, use `f.sprite`, which the next section describes.

## Sprites

### In short

A sprite is a small picture that a game draws at any place in the window, such as a figure, a coin or a tree. A figure that walks needs more than one picture. You draw it with its legs in different positions, and the program shows these pictures one after the other.

Games usually put all pictures of a figure in one image file, next to each other. Such a file is called a sprite sheet. The program then loads one file instead of many. If the pictures are equally large, they form a grid, and each place in the grid is called a cell.

Suppose the file `walk.png` contains eight pictures, in two rows of four. The first row shows a figure that walks. The next module draws that figure.

```anti tested
//! name: walk
import anti.graphics.{Canvas, Texture, xy};
import anti.io;

fn cell_at(seconds: f64) -> int
{
	return (seconds * 8.0) as int % 4;
}

pub fn walk(c: Canvas, image: Texture, seconds: f64)
{
	let picture = image.frame(cell_at(seconds), 4, 2);
	c.sprite(picture, xy(0.4, 0.4), 0.2, graphics.WHITE);
}

tests
{
	fn the_four_pictures_repeat()
	{
		for i in 0..6 {
			let seconds = 0.125 * i as f64;
			io.println(f"after {seconds:.3f} seconds: cell {cell_at(seconds)}");
		}
	}

	fn the_figure_is_one_picture()
	{
		let w = graphics.open("Walk") catch fatal;
		let image = Texture.load_indexed("walk.png") catch fatal;
		for f in w.frames() {
			walk(f, image, w.time());
		}
		let pictures = graphics.count(graphics.Shape.Texture);
		assert(pictures == 1);
	}
}
```

```text output
after 0.000 seconds: cell 0
after 0.125 seconds: cell 1
after 0.250 seconds: cell 2
after 0.375 seconds: cell 3
after 0.500 seconds: cell 0
after 0.625 seconds: cell 1
ok walk.the_four_pictures_repeat
ok walk.the_figure_is_one_picture
anti test: 2 tests in 1 modules, 0 modules failed
```

`cell_at` calculates which picture to show. It shows eight pictures per second and starts again after the fourth one. The output shows that the cell number goes from 0 to 3 and then back to 0.

In `walk`, `image.frame(i, 4, 2)` returns cell `i` of an image with four columns and two rows. The result is a `graphics.Sprite`, and `c.sprite` draws it. Its parameters are the same as those of `texture`: the place of the top left corner, the width in units and the tint.

`Texture.load_indexed` loads the image and makes its background transparent, so that you see the background of the game around the figure. It needs a file with a palette, and [Transparency](#transparency) explains what that is. If the background of your file is already transparent, use `Texture.load`.

Cost: the file is read once. Drawing a sprite costs as much as drawing one rectangle, and reserves no memory.

### Compared with Java, C and C++

In Java, `getSubimage` returns a part of a `BufferedImage`. `drawImage` can also draw a part, but then you give the corners of the part and the corners of the place on the screen. In SDL and raylib you pass a rectangle with the position and the size of the part in pixels. In all of them, you calculate the position of a cell yourself. In Anti, `frame` calculates it.

To mirror a picture, you exchange two corners in Java, pass a flag in SDL and pass a negative width in raylib. In Anti you call `flip_x`.

SDL can make one colour or one index transparent with `SDL_SetColorKey`. raylib can replace a colour, but it does not tell you the index of a pixel. `load_indexed` finds the pixels of an index for you.

### All the rules

A `Sprite` is a small struct. It says which image to use, which part of it to show, and whether that part is mirrored. It does not contain pixels. The table shows the functions that make a sprite. In it, `t` is a `Texture` and `s` is a `Sprite`.

| You write | You get |
|---|---|
| `t.sprite()` | the whole image |
| `t.part(x, y, width, height)` | a part of the image. The four numbers are pixels of the image, and `x` and `y` are the top left corner of the part |
| `t.frame(i, columns, rows)` | cell `i` of an image that is divided into `columns` times `rows` equal cells |
| `s.flip_x()` | the same picture with left and right exchanged |
| `s.flip_y()` | the same picture with top and bottom exchanged |

The cells are counted from 0, from left to right, and then the next row. This is the grid of an image with four columns and two rows.

```text
         column 0   column 1   column 2   column 3
       +----------+----------+----------+----------+
row 0  |    0     |    1     |    2     |    3     |
       +----------+----------+----------+----------+
row 1  |    4     |    5     |    6     |    7     |
       +----------+----------+----------+----------+
```

For example, `t.frame(6, 4, 2)` is the third picture in the second row. If the image is 64 by 48 pixels, each cell is 16 by 24 pixels. The same picture is then `t.part(32, 24, 16, 24)`.

The next function draws an image in each of these ways.

```anti
import anti.graphics.{Canvas, Texture, xy};

fn show(c: Canvas, t: Texture, seconds: f64)
{
	c.sprite(t.sprite(), xy(0.0, 0.0), 0.4, graphics.WHITE);
	c.sprite(t.part(32, 24, 16, 24), xy(0.5, 0.0), 0.1, graphics.WHITE);
	let third = t.frame(6, 4, 2);
	c.sprite(third, xy(0.7, 0.0), 0.1, graphics.WHITE);
	c.sprite(third.flip_x(), xy(0.8, 0.0), 0.1, graphics.WHITE);
	let now = (seconds * 8.0) as int % 4;
	c.sprite(t.frame(now, 4, 2), xy(0.5, 0.5), 0.1, graphics.WHITE);
}
```

- The numbers of `part` are pixels of the image, because they describe a place in the file. The position and the width in `c.sprite` are still units of the square. The size on the screen therefore does not depend on the size of the image.
- You only give the width on the screen. The height is calculated, so that the part keeps its shape. A cell of 16 by 24 pixels that is 0.1 wide is 0.15 high.
- `flip_x` and `flip_y` do not change the place of the sprite. They also do not change `third`, but return a new sprite. If you mirror a sprite twice in the same direction, you get the first picture again.
- For an animation, pass `w.time()` as `seconds`. The number `8.0` is the number of pictures per second, and `4` is the number of pictures. The figure moves at the same speed on every screen, because the clock decides which cell is shown.
- The tint works as it does for `texture`. With `WHITE` the picture does not change.

A cell always consists of whole pixels. If the image cannot be divided evenly, some pixels are left over at its right and bottom edges, and they are in no cell. For example, an image that is 66 pixels wide has four cells of 16 pixels, and two pixels are left over.

You can turn a cell with `turn`, which the section [Moving the canvas](#moving-the-canvas) explains. Its edges then almost never show pixels of the cell next to it. If a sprite moves between whole pixels, a thin line of the next cell can still appear now and then. raylib picks the nearest pixel of the image, and on the border between two cells that can be the wrong one. To rule this out, leave one empty pixel around each picture in your sheet. If you call `EndShaderMode` of `anti.raylib`, the edges of turned cells can show such pixels until the end of that frame.

The number of a cell must be in the grid. With four columns and two rows, only the numbers 0 to 7 exist. A dev build, which you make with `antic --dev`, stops the program at `frame` if the number is outside the grid. The message contains `the cell of an image stands outside its grid`. A release build does not stop. Instead, `frame` returns a sprite that draws nothing. The same happens if `columns` or `rows` is 0 or less.

`part` does not check its numbers. If the part extends past the edge of the image, the image is repeated there. If its width or height is 0 or less, nothing is drawn.

To move or turn a sprite, move or turn the canvas and draw the sprite around `(0.0, 0.0)`. The next function turns a sprite around its own centre.

```anti
import anti.graphics.{Canvas, Sprite, Vec2, xy};

fn turned(c: Canvas, s: Sprite, at: Vec2, width: f32, degrees: f32)
{
	let height = width * s.height as f32 / s.width as f32;
	c.move(at.x, at.y).turn(degrees).sprite(s, xy(-width / 2.0, -height / 2.0), width,
		graphics.WHITE);
}
```

The parameter `at` is the centre of the sprite. The fields `s.width` and `s.height` are the size of the part in pixels, and the function uses them to calculate the height on the screen. [Moving the canvas](#moving-the-canvas) explains `move` and `turn`.

### Transparency

An image is always a rectangle, but a figure is not. The pixels around the figure must be transparent. Otherwise you see a coloured rectangle around it. There are three functions to load an image, and they differ in how they decide which pixels are transparent.

| Your file | Use | Which pixels become transparent |
|---|---|---|
| already has a transparent background | `Texture.load(path)` | those that are transparent in the file |
| has a palette, and one entry of it is the background | `Texture.load_indexed(path)` | those with index 0 |
| the same, but the background is another entry, such as 3 | `Texture.load_indexed(path, 3)` | those with index 3 |
| has no palette, and the background has a colour that is used for nothing else | `Texture.load_keyed(path, color)` | those with exactly that colour |

A palette is a numbered list of colours in the image file. In such a file, a pixel does not contain a colour. It contains an index, which is the number of an entry in the list. The first entry has index 0. A palette has at most 256 entries. Programs for drawing often call this kind of image "indexed colour". Many old games and many programs for pixel art use it.

Most of these images use index 0 for the background. For this reason, `load_indexed` uses 0 if you do not give an index.

The index is exact, but a colour is not. Take a yellow face on a black background, with a black outline and black eyes. In this drawing of the file, each number is the index of one pixel.

```text
0 0 5 5 5 5 0 0
0 5 3 3 3 3 5 0        index   colour
5 3 5 3 3 5 3 5        0       black    the background
5 3 3 3 3 3 3 5        3       yellow   the face
0 5 3 3 3 3 5 0        5       black    the outline and the eyes
0 0 5 5 5 5 0 0
```

The palette contains the same black twice, at index 0 and at index 5. The next function loads the file in two ways.

```anti
import anti.graphics.{Texture};

fn load_twice(path: str) may fail
{
	let good = try Texture.load_indexed(path);
	let bad = try Texture.load_keyed(path, graphics.BLACK);
}
```

- In `good`, only the pixels with index 0 are transparent. The outline and the eyes have index 5, so they stay black.
- In `bad`, every black pixel is transparent. The outline and the eyes are gone, and you see the background of the game through them.

So use `load_indexed` when the file has a palette. If you need `load_keyed`, let the artist choose a background colour that the figure does not contain. Bright magenta is a common choice. In Anti this is `graphics.MAGENTA`, with red 255, green 0 and blue 255.

`load_keyed` compares red, green and blue, and they must all be equal. It ignores the alpha of the colour that you pass. A pixel with a slightly different colour stays visible. Some programs mix the colours at the edge of a figure to make the edge look smooth. You then see a thin border in a colour close to that of the background. Save such an image with a transparent background and use `load`.

`load_indexed` and `load_keyed` also keep the transparency that the file already has.

### Files and errors

The three functions do not accept the same files.

| Function | Files | How it recognizes the type |
|---|---|---|
| `load` | PNG, BMP, GIF, QOI, DDS | from the ending of the file name, as in [Images](#images) |
| `load_keyed` | the same, but no DDS file with compressed pixels | from the ending of the file name |
| `load_indexed` | PNG, BMP and GIF with a palette | from the first bytes of the file. The name does not matter |

If a GIF contains more than one picture, you get the first one. To animate a figure, put its pictures next to each other in one image.

All three functions can fail. `catch fatal` stops the program and prints the message. If the problem is in the file, the message contains the path that you passed. In this table the file is `ship.png`.

| Message | Reason | What you can do |
|---|---|---|
| `` `ship.png` cannot be read `` | the file does not exist or is empty. Only `load_indexed` and `load_keyed` have this message | check the path. A relative path starts at the directory from which the program was started |
| `` `ship.png` has no palette `` | the pixels of the file contain colours or greys, and no indexes. You also get it if the file is not a PNG, a BMP or a GIF. Only `load_indexed` has this message | save the image as "indexed colour" in your program for drawing, or use `load` or `load_keyed` |
| `` the palette of `ship.png` has 4 entries and no index 7 `` | you gave an index that is not in the palette. The two numbers depend on your file and your call | use an index from 0 to one less than the number of entries |
| `` `ship.png` does not load `` | the file is damaged, or its type is not supported. `load` also gives this message if the file does not exist | save the image again, as a PNG. For `load`, check the path too |
| `no window is open` | you called the function before `graphics.open` | open the window first |
| `images and fonts are made on the main thread alone` | the call was made on another thread. The error has the type `graphics.NotMainThread` | load the image on the main thread |

### A walking figure

In this program, a figure walks to the left and to the right with the arrow keys. It is animated while it walks. The artist only drew it walking to the right, so the program mirrors it when it walks to the left.

You need an image file with the name `walker.png`. You can draw it yourself in a program for pixel art.

- The image is 80 pixels wide and 24 pixels high. It contains five cells next to each other, each of 16 by 24 pixels.
- In cell 0 the figure stands still. Cells 1 to 4 are the four pictures of a walk.
- The figure looks to the right in all cells, and its feet touch the bottom of the cell.
- The file is saved as a PNG with a palette. The background has index 0.

```anti tested
//! name: walker
import anti.graphics.{Canvas, Key, Rect, Texture, Window, xy};
import anti.math;

const STEP: f32 = 1.0 / 60.0;
const GROUND: f32 = 0.8;
const WIDTH: f32 = 0.1;
const SPEED: f32 = 0.3;
const CELLS: int = 5;
const WALKING: int = 4;
const PER_SECOND: f64 = 8.0;

struct Walker
{
	x: f32 = 0.45,
	walks: bool = false,
	to_left: bool = false,
}

fn read(w: Window) -> f32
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

fn step(p: *Walker, push: f32)
{
	p.walks = push != 0.0;
	if p.walks {
		p.to_left = push < 0.0;
	}
	p.x = math.clamp(p.x + push * SPEED * STEP, 0.0, 1.0 - WIDTH);
}

fn cell_of(p: *Walker, seconds: f64) -> int
{
	if !p.walks {
		return 0;
	}
	return 1 + (seconds * PER_SECOND) as int % WALKING;
}

fn draw(c: Canvas, image: Texture, p: *Walker, seconds: f64)
{
	c.clear(graphics.SKYBLUE);
	c.rect(Rect { x: c.bounds.x, y: GROUND, width: c.bounds.width, height: 1.0 }, graphics.DARKGREEN);
	let picture = image.frame(cell_of(p, seconds), CELLS, 1);
	if p.to_left {
		picture = picture.flip_x();
	}
	let height = WIDTH * picture.height as f32 / picture.width as f32;
	c.sprite(picture, xy(p.x, GROUND - height), WIDTH, graphics.WHITE);
}

fn main() -> int
{
	let w = graphics.open("Walker") catch fatal;
	let image = Texture.load_indexed("walker.png") catch fatal;
	let p = Walker { };
	let left: f32 = 0.0;
	for f in w.frames() {
		let push = read(w);
		left += math.min(w.frame_time(), 0.25);
		while left >= STEP do {
			step(&p, push);
			left -= STEP;
		}
		draw(f, image, &p, w.time());
	}
	return 0;
}

tests
{
	fn a_figure_that_stands_still_shows_cell_0()
	{
		let p = Walker { };
		step(&p, 0.0);
		let cell = cell_of(&p, 0.3);
		assert(cell == 0);
	}

	fn a_walk_starts_again_after_its_fourth_picture()
	{
		let p = Walker { };
		step(&p, 1.0);
		let last = cell_of(&p, 0.375);
		let next = cell_of(&p, 0.5);
		assert(last == 4 && next == 1);
	}

	fn a_figure_keeps_looking_to_the_left_when_it_stops()
	{
		let p = Walker { };
		step(&p, -1.0);
		step(&p, 0.0);
		assert(p.to_left && !p.walks);
	}

	fn the_figure_stands_on_the_ground()
	{
		let w = graphics.open("Walker") catch fatal;
		let image = Texture.load_indexed("walker.png") catch fatal;
		let p = Walker { };
		for f in w.frames() {
			draw(f, image, &p, 0.0);
		}
		let figure = graphics.recorded()[2];
		let gap = math.abs(figure.at.y + figure.size.y - GROUND);
		assert(figure.shape == graphics.Shape.Texture && gap < 0.001);
	}
}
```

```text output
ok walker.a_figure_that_stands_still_shows_cell_0
ok walker.a_walk_starts_again_after_its_fourth_picture
ok walker.a_figure_keeps_looking_to_the_left_when_it_stops
ok walker.the_figure_stands_on_the_ground
anti test: 4 tests in 1 modules, 0 modules failed
```

Build it with `antic walker.anti`. Put `walker.png` in the same directory and start `./walker` there.

- `read` returns -1.0 for left, 1.0 for right, and 0.0 if no arrow key or both are held down.
- `step` moves the figure. It also stores whether the figure walks and in which direction it looks. If the player releases the keys, `to_left` does not change, so the figure keeps looking in the same direction.
- `cell_of` returns 0 when the figure stands still. Otherwise it calculates a number from 1 to 4 from the clock, because the pictures of the walk are in these cells.
- `draw` gets the cell and mirrors it if the figure looks to the left. It calculates the height of the figure and draws it so that its feet are on the ground.
- `main` loads the image once, before the loop.

The program finds `walker.png` only if you start it from the directory of that file. [Images](#images) shows how to load an image that is next to the executable.

### Scenery that scrolls

The figure of `walker` stops at the side of the window. Many games continue there: the figure stays where it is, and the scenery moves past it. It then looks as if the figure walks on.

Two things are needed for this. The program must know when to move the figure and when to move the scenery. It must also draw scenery that never ends. The next module does both.

```anti tested
//! name: scroll
import anti.graphics.{Canvas, Texture, xy};
import anti.io;
import anti.math;

const WIDTH: f32 = 0.1;
const SPACING: f32 = 0.3;

struct Walker
{
	x: f32 = 0.0,
	scrolled: f32 = 0.0,
}

fn move(p: *Walker, distance: f32)
{
	let wanted = p.x + distance;
	p.x = math.clamp(wanted, 0.0, 1.0 - WIDTH);
	p.scrolled += wanted - p.x;
}

fn draw_trees(c: Canvas, tree: Texture, scrolled: f32, pace: f32)
{
	let shift = scrolled * pace;
	let first = math.floor((c.bounds.x + shift) / SPACING) as int - 1;
	let count = (c.bounds.width / SPACING) as int + 3;
	for i in first..first + count {
		c.sprite(tree.sprite(), xy(i as f32 * SPACING - shift, 0.6), 0.2, graphics.WHITE);
	}
}

tests
{
	fn the_scenery_moves_only_at_a_side()
	{
		let p = Walker { x: 0.5 };
		for distance in [0.3 as f32, 0.3, 0.3, -0.3, -0.3, -0.3, -0.3] {
			move(&p, distance);
			io.println(f"figure at {p.x:.1f}, scenery at {p.scrolled:.1f}");
		}
	}

	fn the_trees_fill_the_window_after_a_long_walk()
	{
		let w = graphics.open("Trees") catch fatal;
		let tree = Texture.load_indexed("tree.png") catch fatal;
		let right: f32 = 0.0;
		for f in w.frames() {
			right = f.bounds.x + f.bounds.width;
			draw_trees(f, tree, 100.0, 1.0);
		}
		let calls = graphics.recorded();
		assert(calls[calls.len - 1].at.x > right);
	}
}
```

```text output
figure at 0.8, scenery at 0.0
figure at 0.9, scenery at 0.2
figure at 0.9, scenery at 0.5
figure at 0.6, scenery at 0.5
figure at 0.3, scenery at 0.5
figure at 0.0, scenery at 0.5
figure at 0.0, scenery at 0.2
ok scroll.the_scenery_moves_only_at_a_side
ok scroll.the_trees_fill_the_window_after_a_long_walk
anti test: 2 tests in 1 modules, 0 modules failed
```

`move` first calculates the place where the figure wants to be. `clamp` keeps the figure inside the window. The part of the distance that the figure could not walk is `wanted - p.x`, and this part moves the scenery. As long as the figure is between the two sides, that part is 0.0 and the scenery stands still.

The output shows this. In the first three lines, the figure walks to the right. It reaches the side at 0.9, and from there the scenery moves. Then the figure turns around. The scenery stands still while the figure crosses the window. In the last line, the figure is at the left side and still walks to the left, so the scenery moves back.

`draw_trees` calculates the number of the first tree that can be visible, and draws only the trees that fit in the window. Tree `i` is at `i * SPACING`, minus the distance that the scenery has moved. The numbers can go on for ever in both directions, so the row of trees never ends. The program does not need a list of trees.

The parameter `pace` gives the drawing depth. If you look out of a train, the trees next to the track pass quickly, and the hills far away hardly move. You get the same effect by drawing the scenery in layers, one after the other.

| Layer, drawn in this order | Pace |
|---|---|
| clouds and hills | 0.1 to 0.2 |
| small trees at the back | 0.45 |
| trees next to the figure | 1.0 |
| the figure itself | does not scroll |
| flowers in front of the figure | 1.25 |

The things that are far away come first, because each layer covers the ones before it. A pace of 1.0 is the speed of the figure. This way of drawing is often called parallax scrolling.

The complete game is in the directory `examples/walker` of the Anti repository, with both image files. It repeats a row of four different pictures in each layer, so the trees do not all look the same.

The game does one more thing. As [Movement at the same speed on every computer](#movement-at-the-same-speed-on-every-computer) explains, it moves in fixed steps. A frame seldom falls exactly on a step, and on a large moving background you see that as small jerks. The function `between` of the game therefore calculates a place between the last two steps, and the game draws the scenery there.

### Sprites in a test

`anti test` does not read image files, so these tests work without `walker.png`. The three functions to load an image return a square image there, and they only fail if the path is empty. A test therefore does not tell you whether a file has a palette or contains the index.

Each sprite is one `Call` in the list of [Testing what you draw](#testing-what-you-draw), and its `shape` is `Shape.Texture`. The `Call` contains the place, the size and the tint. The size depends on how you made the sprite.

- The whole image counts as a square, and so does each cell of a grid.
- A `part` keeps the shape that its width and height give it.

The list does not tell you which cell you drew, or whether the sprite was mirrored. For this reason, `walker` calculates the cell in a function of its own, `cell_of`, and two tests call that function. `anti test` makes a dev build, so a cell outside the grid stops the test.

### How it works

The whole image is one texture on the graphics card. A sprite only says which part of it to show. `c.sprite` draws a rectangle with four corners and tells the graphics card which point of the image belongs to each corner. For a mirrored sprite, these points are exchanged. The picture itself is not copied.

raylib gives the colours of an image, but not the indexes. `load_indexed` therefore reads the file into memory and changes the palette there. The entry with your index gets a colour that no other entry has. raylib then decodes this changed copy, and every pixel with the new colour becomes transparent. The file on the disk does not change.

`load_keyed` lets raylib decode the file as it is. It then makes every pixel with the given colour transparent.

### What it costs

| What | Cost |
|---|---|
| `load_indexed`, `load_keyed` | read the file and look at every pixel, once. They need memory for the file and the pixels for a short time, and keep one small struct on the heap |
| Memory on the graphics card | 4 bytes per pixel. The transparent pixels count too |
| A `Sprite` | 56 bytes, on the stack |
| `t.part`, `s.flip_x`, `s.flip_y` | make a new struct. No lock |
| `t.sprite`, `t.frame` | the same, and one lock of the table of handles. `frame` also does a few divisions |
| `c.sprite` | 4 corners, and one lock of the table of handles |
| Memory reserved in a frame | none |

A sprite sheet also saves work for the graphics card. If you draw sprites from the same image one after the other, raylib can send them to the card together. If each picture is a separate file, the card must change to another image each time. [A frame](#a-frame) explains this.

Which form to use: `frame` if all pictures are equally large, and `part` if they are not. Use `texture` if the file contains only one picture. A program can also paint its own sprite sheet, as [Images you draw yourself](#images-you-draw-yourself) shows.

### What to watch out for

- Load the image before the loop, and make the sprites in the loop. A sprite is so small that you do not have to store it.
- The first cell has number 0. In a grid with four columns and two rows, the last cell is 7. A release build draws nothing for cell 8, and `antic` makes a release build unless you add `--dev`. So test your program in a dev build.
- `frame` first needs the number of columns and then the number of rows. If you exchange them, you see parts of two pictures.
- `flip_x` mirrors a figure in its own place. Do not use `scale(-1.0)` for this. It mirrors in both directions, and around the corner of the canvas.
- Some programs for drawing change the order of the palette when they save a file. If the wrong pixels become transparent, look up the index of the background in your program for drawing.
- A sprite uses the image that it was made from. If you draw it after `unload` of that image, the program stops with the message `stale handle in`.

## Images you draw yourself

### In short

So far, every image came from a file. A program can also make an image itself and draw in it, with the same functions that draw in the window. It keeps the image and shows it as often as it likes.

This is useful in two cases.

- A drawing has many parts and does not change, such as a background with hundreds of stars. You draw it once. After that, you draw one image in each frame instead of hundreds of shapes.
- A picture must stay and grow. Examples are a program for painting, or the tracks of a car in the snow. The window starts again in every frame, but an image keeps what you drew in it.

Other books call such an image an offscreen buffer or a render texture. The next module draws a badge with a text once, and shows it three times.

```anti tested
//! name: badge
import anti.graphics.{Canvas, Texture, xy};
import anti.io;

fn design(c: Canvas)
{
	c.clear(graphics.MAROON);
	c.rect_lines(c.bounds, 0.06, graphics.GOLD);
	c.circle(xy(-0.4, 0.5), 0.3, graphics.GOLD);
	c.text(xy(0.1, 0.25), 0.5, "Winner", graphics.WHITE);
}

fn make_badge() -> Texture may fail
{
	let badge = try Texture.make(0.3, 0.1);
	badge.paint(design);
	return badge;
}

fn draw(c: Canvas, badge: Texture)
{
	c.clear(graphics.RAYWHITE);
	for i in 0..3 {
		c.texture(badge, xy(0.35, 0.2 + 0.2 * i as f32), 0.3, graphics.WHITE);
	}
}

fn main() -> int
{
	let w = graphics.open("Badge") catch fatal;
	let badge = make_badge() catch fatal;
	for f in w.frames() {
		draw(f, badge);
	}
	return 0;
}

tests
{
	fn the_badge_is_painted_once()
	{
		let w = graphics.open("Badge") catch fatal;
		let badge = make_badge() catch fatal;
		for f in w.frames() {
			draw(f, badge);
		}
		let images = graphics.count(graphics.Shape.Texture);
		io.println(f"{graphics.painted().len} calls in the image, {images} images in the window");
	}
}
```

```text output
4 calls in the image, 3 images in the window
ok badge.the_badge_is_painted_once
anti test: 1 tests in 1 modules, 0 modules failed
```

`Texture.make(0.3, 0.1)` makes an empty image. The two numbers are its width and its height, in units of the square of the window. This image is therefore as large as a rectangle of 0.3 by 0.1 in the window.

`badge.paint(design)` calls the function `design` once and gives it a canvas. Everything that `design` draws on this canvas goes into the image and not into the window. When `paint` returns, the image is ready.

In the loop, `draw` shows the image three times with `texture`, in the same way as an image from a file. The output of the test shows this. The four calls in the image were made once, and the window only draws three images.

Cost: `make` reserves memory on the graphics card, once. `paint` and drawing the image reserve no memory.

### Compared with Java, C and C++

In Java, you make a `BufferedImage`, call `createGraphics` and draw with the object that you get. In SDL, you make a texture that can be a target and pass it to `SDL_SetRenderTarget`. From then on, all calls draw in the texture, until you set the target back to the window.

raylib works with `BeginTextureMode` and `EndTextureMode`. There are a few things that you must do yourself. The finished image is upside down, so you mirror it when you draw it. Its edges are not smooth, and half transparent shapes get the wrong colour unless you change a setting.

In Anti, `paint` takes care of all this. The function that you pass to it gets a canvas, and after `paint` your program draws in the window again. You cannot forget to switch back.

### All the rules

| You write | What it does |
|---|---|
| `Texture.make(width, height)` | makes an empty image, in which every pixel is transparent. It can fail |
| `t.paint(f)` | calls `f` with a canvas that draws in the image |
| `t.unload()` | frees the image before the window closes. Images that you did not unload are freed when the window closes |

Instead of a function with a name, you can pass an anonymous function to `paint`. It can use the variables of the function around it, as [chapter 5]({{% relref "05-functions#anonymous-functions-and-closures" %}}) explains. You do not write the type of its parameter `c`. The compiler knows that it is a `Canvas`.

```anti
import anti.graphics.{Texture, xy};

fn number(value: int) -> Texture may fail
{
	let image = try Texture.make(0.1, 0.1);
	image.paint(fn(c) {
		c.circle(xy(0.5, 0.5), 0.5, graphics.DARKBLUE);
		c.text(xy(0.3, 0.2), 0.6, f"{value}", graphics.WHITE);
	});
	return image;
}
```

The circle fills the image from edge to edge, although the image is only a tenth of the square of the window. The next section explains why.

### The square of an image

The canvas that `paint` gives you works as if the image were a window. Its unit square is the largest square that fits in the image, and it is in the middle of the image. The square always goes from 0.0 to 1.0, however small the image is.

The badge above is 0.3 by 0.1, so it is three times as wide as it is high. The square is as high as the image. To its left and to its right there is one more unit.

```text
  x = -1.0         0.0         1.0         2.0
y = 0.0 +-----------+-----------+-----------+
        |           |   unit    |           |
        |           |   square  |           |
y = 1.0 +-----------+-----------+-----------+
```

For this reason, `design` draws the circle at `x` -0.4. As in a window, `c.bounds` is the rectangle of the whole image, here from -1.0 to 2.0. `c.pixel` is the length of one pixel of the image.

`make` always uses units of the window, also when you call it inside a `paint`.

### What stays in the image

An image keeps its content until you draw over it. A second `paint` therefore adds something to what is already there. If you want to start again, call `clear` first.

- `c.clear(color)` fills the whole image with one colour.
- `c.clear(graphics.BLANK)` makes the whole image transparent again, as it was after `make`.

You can call `paint` before the loop or in the loop. In the loop it does not disturb the frame. What you drew in the window before the `paint` is still there, and you continue with `f` afterwards. The next program is a small program for painting. It adds a line to the image as long as the left mouse button is held down.

```anti built
//! name: brush
import anti.graphics.{Key, Mouse, Texture, xy};

fn main() -> int
{
	let w = graphics.open("Brush") catch fatal;
	let paper = Texture.make(1.0, 1.0) catch fatal;
	paper.paint(fn(c) {
		c.clear(graphics.RAYWHITE);
	});
	let last = w.mouse();
	for f in w.frames() {
		let now = w.mouse();
		if w.key_pressed(Key.C) {
			paper.paint(fn(c) {
				c.clear(graphics.RAYWHITE);
			});
		}
		if w.mouse_down(Mouse.LEFT) {
			paper.paint(fn(c) {
				c.line(last, now, 0.01, graphics.DARKBLUE);
				c.circle(now, 0.005, graphics.DARKBLUE);
			});
		}
		last = now;
		f.clear(graphics.GRAY);
		f.texture(paper, xy(0.0, 0.0), 1.0, graphics.WHITE);
	}
	return 0;
}
```

- `paper` is as large as the square of the window and is drawn exactly there. A position in the window is therefore the same position in the image, and the program can use the position of the mouse directly.
- In each frame, the program draws one line from the last position of the mouse to the new one. The circle makes the end of the line round. The older lines are still in the image, so the program does not have to remember them.
- The C key clears the image.

You can also paint one image while you paint another. Inside the inner `paint`, you use the inner canvas. When it returns, you continue with the outer one. In this way you can draw the inner image in the outer one, but only after the inner `paint` has returned.

### Drawing the image

You draw a painted image with `texture` or `sprite`, like any other image. Everything from [Sprites](#sprites) works: `part`, `frame`, `flip_x`, `flip_y` and the tint. You can also move, turn and scale the canvas first.

You can even make a sprite sheet yourself. In the next example, `make_wheels` paints four cells next to each other. Each of them shows the same wheel, turned a bit further.

```anti
import anti.graphics.{Canvas, Texture, xy};

fn wheel(c: Canvas)
{
	c.circle(xy(0.0, 0.0), 0.45, graphics.DARKGRAY);
	c.rect(graphics.Rect { x: -0.4, y: -0.05, width: 0.8, height: 0.1 }, graphics.LIGHTGRAY);
	c.rect(graphics.Rect { x: -0.05, y: -0.4, width: 0.1, height: 0.8 }, graphics.LIGHTGRAY);
}

fn make_wheels() -> Texture may fail
{
	let sheet = try Texture.make(0.4, 0.1);
	sheet.paint(fn(c) {
		for i in 0..4 {
			let middle = c.bounds.x + 0.5 + i as f32;
			wheel(c.move(middle, 0.5).turn(22.5 * i as f32));
		}
	});
	return sheet;
}

fn roll(c: Canvas, sheet: Texture, seconds: f64)
{
	let cell = (seconds * 12.0) as int % 4;
	c.sprite(sheet.frame(cell, 4, 1), xy(0.45, 0.45), 0.1, graphics.WHITE);
}
```

The image is four times as wide as it is high, so each cell is one unit wide. The first cell starts at `c.bounds.x`, which is -1.5 here. The wheel looks the same again after a quarter of a turn. Four steps of 22.5 degrees are therefore enough.

`part` needs pixels, and an image that you make has a different number of pixels on every screen. For such an image, use `frame`. If you need `part`, calculate its numbers from the size of the image. `t.sprite().width` and `t.sprite().height` tell you this size in pixels.

### Pixels and smooth edges

`make` gives the image as many pixels as that part of the window has at that moment. Draw the image as large as you made it, and at a place on whole pixels. It then looks almost the same as if you had drawn its shapes in the window. Between two pixels, the image looks a little softer. The edges of round and slanted shapes can differ a little.

A pixel at the edge of a circle is only partly covered. The field `msaa` of the window makes such edges look smooth, and it is turned on by default. In such a window, the image stores two by two smaller pixels for each pixel. When the image is drawn, the graphics card mixes them, and the edge looks smooth. You never see the smaller pixels in a number: `part`, `sprite`, `frame` and `c.pixel` do not count them. If the graphics card does not accept an image of that size, the image stores only one pixel for each. It then works in the same way, but its edges are not smooth.

The pixels of a painted image are mixed with the pixels next to them when you turn or scale it. An image from a file shows its pixels as squares, because this is what you want for pixel art. A painted image that you draw much larger looks blurred instead.

The number of pixels does not change afterwards, also not when the user makes the window larger. The image still has the right place and size, because you give both in units. But it is now drawn larger than it was made, so it becomes a little blurred. To get sharp edges again, make a new image. The next program does this for a background that fills the whole window.

```anti built
//! name: backdrop
import anti.graphics.{Canvas, Rect, Texture, xy};

fn painted_for(c: Canvas) -> Texture may fail
{
	let image = try Texture.make(c.bounds.width, c.bounds.height);
	image.paint(fn(d) {
		d.rect_gradient_v(d.bounds, graphics.SKYBLUE, graphics.DARKBLUE);
	});
	return image;
}

fn main() -> int
{
	let w = graphics.open("Backdrop") catch fatal;
	let image: ?Texture = none;
	let bounds = Rect { x: 0.0, y: 0.0, width: 0.0, height: 0.0 };
	let pixel: f32 = 0.0;
	for f in w.frames() {
		if f.bounds != bounds || f.pixel != pixel {
			if let old = image {
				old.unload();
			}
			image = painted_for(f) catch fatal;
			bounds = f.bounds;
			pixel = f.pixel;
		}
		if let back = image {
			f.texture(back, xy(f.bounds.x, f.bounds.y), f.bounds.width, graphics.WHITE);
		}
	}
	return 0;
}
```

`f.bounds` changes when the window gets another shape, and `f.pixel` changes when it gets another size. If one of them is different from the last frame, the program frees the old image and paints a new one. In all other frames, it only draws the image. In the first frame there is no image yet, so the program makes one there too.

A text needs some care. In the font of raylib, the letters have straight edges. They are only sharp if their pixels are exactly on the pixels of the screen. If you draw the image at a place between two pixels, the edges of the letters look soft. The same happens if you draw the text between two pixels of the image.

### Mistakes and errors

`make` can fail. These are its messages.

| Message | Reason |
|---|---|
| `an image needs a width and a height above 0.0` | the width or the height is 0.0 or less, or it is not a number |
| `an image of 1000 by 1000 is too large for the display` | the graphics card cannot store an image with so many pixels. The two numbers are the ones that you passed, in units. Perhaps you passed pixels |
| `no window is open` | you called `make` before `graphics.open` |
| `images and fonts are made on the main thread alone` | the call was made on another thread. The error has the type `graphics.NotMainThread` |

`paint` cannot fail, but a wrong use of it stops the program. This happens in dev builds and in release builds. The name at the start of a message is the function that you called.

| Message | What you did |
|---|---|
| `` `Texture.paint` takes an image of `Texture.make`, and this one was loaded `` | you called `paint` on an image from a file. Make an image, draw the one from the file in it, and then paint the rest |
| `` `Canvas.circle` on a canvas that waits for the end of a `Texture.paint` `` | inside `paint`, you drew on the canvas of the window or of an outer `paint`. Use the canvas that the function receives |
| `` `Canvas.texture` of an image that is being painted `` | you drew an image in itself. `paint` and `unload` give the same message if the image is being painted at that moment |
| `` `Window.frames` starts a frame inside a `Texture.paint` `` | you started the loop over the frames inside `paint` |
| `` `Texture.paint` runs on the main thread alone `` | you called `paint` on another thread |
| `` stale handle in `Canvas.circle` `` | you kept the canvas of a `paint` and used it after the `paint` had returned |
| `` stale handle in `Texture.paint` `` | the image was unloaded, or its window was closed, before the `paint` or during it |

### A sky full of stars

This program shows a night sky with 400 stars above a row of hills. A balloon floats past them. The stars and the hills never change, so the program paints them in an image before the loop. The balloon moves, so it is drawn in every frame.

```anti tested
//! name: night
import anti.graphics.{Canvas, Rect, Texture, Vec2, Window, xy};
import anti.math;
import anti.random;

const STARS: int = 400;
const HILLS: int = 6;
const CROSSING: f64 = 40.0;

fn sky(c: Canvas, chance: *random.Random)
{
	let all = c.bounds;
	c.rect_gradient_v(all, graphics.BLACK, graphics.DARKBLUE);
	let white = graphics.WHITE;
	for 0..STARS {
		let at = xy(all.x + all.width * chance.fraction() as f32, chance.fraction() as f32);
		let radius = 0.001 + 0.002 * chance.fraction() as f32;
		c.circle(at, radius, white.fade(0.3 + 0.7 * chance.fraction() as f32));
	}
	for i in 0..HILLS {
		let x = all.x + all.width * (i as f32 + 0.5) / HILLS as f32;
		let height = 0.12 + 0.12 * chance.fraction() as f32;
		c.ellipse(xy(x, 1.0), 0.25, height, graphics.DARKGREEN);
	}
}

fn make_sky(w: Window) -> Texture may fail
{
	let width = w.screen_width() as f32;
	let height = w.screen_height() as f32;
	let side = math.min(width, height);
	let image = try Texture.make(width / side, height / side);
	let chance = random.Random(1);
	image.paint(fn(c) {
		sky(c, &chance);
	});
	return image;
}

fn balloon_at(seconds: f64) -> Vec2
{
	let part = math.fmod(seconds / CROSSING, 1.0) as f32;
	return xy(-0.4 + 1.8 * part, 0.4 + 0.03 * math.sin(seconds) as f32);
}

fn balloon(c: Canvas)
{
	c.line(xy(-0.03, 0.05), xy(-0.015, 0.12), 0.003, graphics.BEIGE);
	c.line(xy(0.03, 0.05), xy(0.015, 0.12), 0.003, graphics.BEIGE);
	c.rect(Rect { x: -0.02, y: 0.12, width: 0.04, height: 0.03 }, graphics.BROWN);
	c.ellipse(xy(0.0, 0.0), 0.06, 0.07, graphics.RED);
	c.ellipse(xy(0.0, 0.0), 0.02, 0.07, graphics.GOLD);
}

fn draw(c: Canvas, image: Texture, seconds: f64)
{
	c.texture(image, xy(c.bounds.x, c.bounds.y), c.bounds.width, graphics.WHITE);
	let at = balloon_at(seconds);
	balloon(c.move(at.x, at.y));
}

fn main() -> int
{
	let w = Window { width: 900, height: 600, resizable: false };
	w.start("Night") catch fatal;
	let image = make_sky(w) catch fatal;
	for f in w.frames() {
		draw(f, image, w.time());
	}
	return 0;
}

tests
{
	fn the_sky_has_all_its_stars()
	{
		let w = Window { width: 900, height: 600 };
		w.start("Night") catch fatal;
		make_sky(w) catch fatal;
		for f in w.frames() { }
		let stars = 0;
		for call in graphics.painted() {
			if call.shape == graphics.Shape.Circle {
				stars += 1;
			}
		}
		assert(stars == STARS);
	}

	fn a_frame_draws_the_image_and_the_balloon()
	{
		let w = Window { width: 900, height: 600 };
		w.start("Night") catch fatal;
		let image = make_sky(w) catch fatal;
		for f in w.frames() {
			draw(f, image, w.time());
		}
		let calls = graphics.recorded();
		assert(calls.len == 6);
		assert(calls[0].size.x == 1.5 && calls[0].size.y == 1.0);
	}

	fn the_balloon_starts_again_on_the_left()
	{
		let start = balloon_at(0.0);
		let middle = balloon_at(CROSSING / 2.0);
		let again = balloon_at(CROSSING);
		assert(start.x == -0.4 && middle.x > start.x && again.x == start.x);
	}
}
```

```text output
ok night.the_sky_has_all_its_stars
ok night.a_frame_draws_the_image_and_the_balloon
ok night.the_balloon_starts_again_on_the_left
anti test: 3 tests in 1 modules, 0 modules failed
```

- `make_sky` makes an image for the whole window. The width of the window in units is its width divided by its shorter side. For 900 by 600 points, the image is 1.5 by 1.0.
- `sky` draws the background, the stars and the hills. The places come from a generator of random numbers that always starts with 1, so you see the same sky each time. `fade` gives each star its own brightness.
- `balloon_at` calculates the place of the balloon from the clock. After 40 seconds, the balloon starts again on the left. Its start and its end are outside the window, so you do not see the jump.
- `draw` draws the image first, because it covers the whole window. It then draws the balloon on top of it. This is why the program does not call `clear` in the frame.
- In `main`, the window has a fixed size. For a window that the user can change, make a new image as `backdrop` does above.

A frame consists of one image and the five shapes of the balloon. Without the image, it would have 412 shapes.

### Painted images in a test

Under `anti test`, `make` and `paint` work without a graphics card. `graphics.painted()` returns the calls of every `paint` since the window opened, in the order in which they were made. All images are in this one list. The numbers of a call are in units of the square of its own image.

`recorded` and `count` do not contain these calls. They only contain what you drew in the window. That is why the second test of `night` finds only six calls.

A painted image keeps its shape in a test. In this it differs from an image from a file, which counts as a square there. The image also has the number of pixels that it would have in the window of the test. For example, `Texture.make(0.5, 0.25)` has 360 by 180 pixels in a window of 1280 by 720.

### How it works

The image is a texture on the graphics card, together with a setting that makes the card draw in it. `paint` first sends the waiting shapes to the card. It then lets the card draw in the image, calls your function, and lets the card draw in the window again.

Each `paint` has a number, and its canvas contains the same number. Every shape compares the two. This is how the library notices a canvas that does not belong to the `paint` that is running.

The image stores each colour already multiplied by its alpha. Half transparent shapes therefore get the same colour as in the window. When you draw a part of the image, a small program on the graphics card makes sure that only pixels of that part are mixed. You therefore never see a line of the cell next to it.

### What it costs

| What | Cost |
|---|---|
| `Texture.make` | memory on the graphics card, and one small struct on the heap |
| Memory on the graphics card with `msaa`, the default | 32 bytes per pixel of the image |
| The same without `msaa` | 8 bytes per pixel. Four are for the colour, and four are for the depth, which raylib always adds |
| `paint` | one lock of the table of handles, the shapes that you draw, and at least one draw call. No memory is reserved |
| Drawing the image | 4 corners, one lock of the table of handles, and a draw call of its own. No memory is reserved |

A draw call is one request to the graphics card to draw something. [A frame](#a-frame) explains it. Shapes and sprites from the same file can share a draw call, but each painted image needs its own.

The memory can be large. Take a window of 1280 by 720 points on a dense screen with two pixels per point in each direction. An image for the whole window has 2560 by 1440 pixels. That is 3,686,400 pixels of 32 bytes, or about 118 megabytes. The badge of 0.3 by 0.1 has 432 by 144 pixels in the same window, which is about 2 megabytes.

Which form to use: paint an image if a drawing consists of many shapes and rarely changes. Also paint one if the picture must keep what you drew. If the drawing changes in every frame, draw it directly, because you would paint it again each time. A drawing of a few shapes does not need an image either. The image would use memory and add a draw call, and you would save almost nothing. For a drawing from an artist, use a file.

### What to watch out for

- Call `make` before the loop, or in the loop only when the size of the window changes. If you call it in every frame, the program soon uses all the memory of the graphics card.
- The image is empty after `make`, and its pixels are transparent. If you want a background, call `clear` with a colour first.
- Give the size of the image in units, not in pixels.
- Draw the image as large as you made it. If you draw it larger, it looks blurred.
- Things that you draw outside the image are lost. In an image that is not square, use `c.bounds` for positions at its edges.
- Inside `paint`, draw with the canvas that your function receives. If you use `f` by mistake, the program stops.
- Some programs also call `BeginBlendMode` or `BeginShaderMode` of `anti.raylib`. A `paint` ends the first of these settings, and drawing a painted image ends both. Call the function again afterwards.
- `EndBlendMode` inside a `paint` turns on the usual blending of raylib. Shapes with half the alpha then become too transparent in the image. End your own blending before the `paint`, or as its last step.
- `BeginScissorMode` of `anti.raylib` limits all drawing to a rectangle. If it is on during a `paint`, it also cuts off what you draw in the image. Call `EndScissorMode` before the `paint`.

## Moving the canvas

### In short

`c.move(x, y)`, `c.turn(degrees)` and `c.scale(k)` return a new canvas. Its unit square is moved, turned or scaled compared with that of `c`. This is useful because you can write a function that draws an object in one place. With another canvas, the same function draws the object at any place, size and angle. The next module draws a flower by turning one petal.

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

`petal` only draws one circle, to the right of the point `(0.0, 0.0)`. In each turn of the loop, `flower` calls it with a canvas that is turned a bit further, so the circles form a ring. The output shows the four petals around the middle, and then the circle in the centre of the flower.

`turn` does not change the canvas `c`. You therefore never have to turn it back.

Cost: a canvas is 64 bytes on the stack, the memory for the local variables of the running functions. `move` and `scale` do a few multiplications. `turn` also calculates a sine and a cosine.

### Compared with Java, C and C++

`Graphics2D` in Java and the canvas in a web page have one current transform, which every call uses. A transform says how a drawing is moved, turned and scaled. A function that changes it has to save the old one and restore it afterwards. raylib does this with `rlPushMatrix` and `rlPopMatrix`. If you forget the second one, everything that you draw later is in the wrong place.

### All the rules

| Function | The new unit square |
|---|---|
| `c.move(x, y)` | has its top left corner at the point `x`, `y` of `c` |
| `c.turn(degrees)` | is turned clockwise around the top left corner of `c` |
| `c.scale(k)` | is `k` times as large, and has the same top left corner as `c` |

You can put the calls behind each other. They are done from left to right, and each one uses the square that the one before returned. For this reason the order matters, as the next test shows.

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

- The first two circles are at different places because of the scale. After `scale(0.5)`, a unit is only half as long, so `move(0.5, 0.5)` moves by a quarter of the original square.
- The last two circles are at different places because of the turn. `move` and then `turn` turns around the new corner, so the circle stays near the middle. `turn` and then `move` moves in the turned directions, which here leads out of the window.

To turn an object around its centre, first move to the centre, then turn, and then draw around `(0.0, 0.0)`. The hands of a clock are an example. The next module draws one clock, and its test draws four of them.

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

`hand` moves to the middle of the clock, turns, and draws a line upwards from `(0.0, 0.0)`. The function `clock` draws the circle and two hands in the unit square.

The test makes a canvas `quarter` that is half as wide and half as high as the window's square. Here `quarter.move(1.0, 0.0)` moves by one unit of the smaller square. That is half of the original square to the right. In this way the four clocks are next to and below each other.

You can also draw a tree or a snowflake in a few lines. Write a function that calls itself with a smaller canvas. When the canvas is small enough, the function stops calling itself and draws something, for example with `f.square(color)`, which fills the unit square of a canvas.

### How it works

A canvas contains six numbers. They say where its square is in the square of the frame. `move`, `turn` and `scale` copy the canvas and calculate the six numbers of the copy.

raylib has a matrix, a small table of numbers with which it calculates the position of every corner. Before a canvas draws a shape, it combines that matrix with its own six numbers. After the shape it restores the old matrix, so a later shape is not affected. The processor applies the matrix to each corner, and the graphics card does not.

`pixel` is adjusted by `scale`, so a line with the thickness `c.pixel` is always one pixel thick. `bounds` does not change. It is always the rectangle of the window in units of the frame.

### What it costs

| What | Cost |
|---|---|
| A `Canvas` | 64 bytes, on the stack |
| `move` | 4 multiplications and the copy |
| `scale` | 4 multiplications, a division and the copy |
| `turn` | a sine, a cosine, 9 multiplications and the copy |
| A shape on any canvas | one multiplication of two matrices, and the calculation of one position per corner. A canvas that was never moved costs the same |

Which form to use: write a function with a canvas parameter for each object, and place the object with `move`. If the object is only one shape, you can add the position to its numbers yourself.

### What to watch out for

- If you call `turn` before `move`, the canvas turns around the top left corner of the square, and not around the object. An object that is far from that corner can end up outside the picture.
- `scale` uses one factor for both directions. A negative factor mirrors the drawing from left to right and from top to bottom at the same time.
- Use a canvas only in its own frame. If you keep one for the next frame, its `bounds` and `pixel` are still those of the old frame.

## Testing what you draw

### In short

You can test what a program draws, without a window and without looking at the screen. Under `anti test`, `graphics.open` returns a window that is not shown. This window has a recorder, which stores every call of the canvas in a list. The loop runs for one frame. After that, the test can read the list and check what was drawn. The next module draws a health bar, and its tests check the length and the colour of the bar.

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

The function `drawn` opens a window, draws one frame and returns the list of calls. The first call is the grey background, so `[1]` is the coloured bar on top of it. The first test checks that the bar has half the width, and the second checks that a low value gives a red bar.

Test the things that follow from a rule, such as a colour, a count or a position. A test cannot tell you whether a picture looks good. You have to look at it for that.

Cost: when the program runs normally, each shape needs one comparison to see that there is no recorder. The `tests` block is only compiled by `anti test`, and every other build leaves it out.

### Compared with Java, C and C++

In Java or C, a test of a drawing usually saves an image and compares its pixels with an older image. Such a test needs a display, or a way to draw into memory. It also fails when a font changes. With a list of calls you have neither problem.

### All the rules

| Function | What it returns |
|---|---|
| `graphics.recorded()` | the calls of the last frame in the order in which they were made, as a `[]graphics.Call` |
| `graphics.count(shape)` | how many calls there were of one kind, such as `graphics.Shape.Circle` |
| `graphics.painted()` | the calls of every `paint` since the window opened. [Painted images in a test](#painted-images-in-a-test) describes them |

A `Call` has six fields. All numbers are in units of the frame. If you drew on a canvas that was moved, turned or scaled, this is already included in them.

| Field | What it contains |
|---|---|
| `shape` | the kind: `Clear`, `Square`, `Rect`, `RectLines`, `RectGradient`, `Circle`, `CircleGradient`, `CircleLines`, `Ellipse`, `Line`, `Triangle`, `Poly`, `Text` or `Texture` |
| `at` | the centre of a circle, an ellipse or a polygon. The first point of a line or a triangle. The top left corner of everything else |
| `size` | the width and height of a rectangle or an image. For a round shape, the radius in each direction. For a line, the distance from its start to its end in each direction. For a text, `y` is its height. A triangle and a `clear` have the size 0 |
| `color` | the colour. For a gradient, the first of the two colours |
| `thick` | how thick the line is, for a line and for `rect_lines`. For everything else 0.0 |
| `second` | the second colour of a gradient. For everything else `BLANK`, which is transparent |

Under `anti test` the surroundings are always the same, so a test gives the same result on every computer.

| Part | Under `anti test` |
|---|---|
| The monitor | 1920 by 1080 points |
| The window | the size in `width` and `height`, but at most the size of the monitor. Without them, 1280 by 720. With `fullscreen`, `maximized` or `borderless`, 1920 by 1080 |
| The loop over `frames()` | runs once |
| `frame_time()` | a 60th of a second |
| `time()` | 0.0 before the frame, and a 60th of a second during the frame |
| Keys, buttons, wheel | no key or button is down, and the wheel does not turn |
| `mouse()` | the top left corner of the square |
| `Texture.load`, `Texture.load_indexed`, `Texture.load_keyed`, `Font.load` | return a square image and a font without reading the file. An empty path makes them fail |
| `Texture.make`, `paint` | work without a graphics card. The image has the shape and the pixels that it would have in this window |
| `text_width`, `text_width_ex` | count every character as half as wide as the text is high |

The next module draws a panel for a menu. Its edge is thicker when the panel is chosen. The test checks the thickness of the edge and both colours of the gradient.

```anti tested
//! name: panel
import anti.graphics.{Canvas, Rect};
import anti.io;

const PLACE: Rect = Rect { x: 0.2, y: 0.3, width: 0.6, height: 0.1 };

pub fn panel(c: Canvas, chosen: bool)
{
	let edge: f32 = 0.004;
	if chosen {
		edge = 0.012;
	}
	c.rect_gradient_v(PLACE, graphics.SKYBLUE, graphics.DARKBLUE);
	c.rect_lines(PLACE, edge, graphics.WHITE);
}

tests
{
	fn a_chosen_panel_has_a_thick_edge()
	{
		let w = graphics.open("Panel") catch fatal;
		for f in w.frames() {
			panel(f, false);
			panel(f, true);
		}
		let calls = graphics.recorded();
		assert(calls[0].color == graphics.SKYBLUE && calls[0].second == graphics.DARKBLUE);
		io.println(f"the edge is {calls[1].thick:.3f} thick, and {calls[3].thick:.3f} when chosen");
	}
}
```

```text output
the edge is 0.004 thick, and 0.012 when chosen
ok panel.a_chosen_panel_has_a_thick_edge
anti test: 1 tests in 1 modules, 0 modules failed
```

Each call of `panel` makes two drawing calls: first the gradient, then the edge. So `calls[0]` is the gradient of the first panel. `calls[1]` is its edge, and `calls[3]` is the edge of the second panel.

You do not need the recorder to test the rules of a game. Call `step` with an `Input`, as the tests in [Keys and mouse](#keys-and-mouse) do. Use the recorder to test the drawing.

### How it works

`anti test` tells the runtime which test is running. `open` asks the runtime about this and, during a test, uses the recorder instead of raylib. Each shape then writes one `Call` into an array and does not call raylib.

### What it costs

| What | Cost |
|---|---|
| A `Call` | 32 bytes |
| The list of calls | one array with room for 65,536 calls. It is reserved when the first window of the test run opens. The list of `painted` is a second array of this size, reserved at the first `Texture.make` |
| A call when the array is full | is counted but not stored |
| A program outside `anti test` | one comparison per shape |

### What to watch out for

- The list only contains the last frame. The next call of `open` empties it, so read the list before that.
- If you leave the loop with `break` in a test, the window remains open. The next `open` in the module then fails. Let the loop end by itself.
- The list does not contain the characters of a `Text` or the number of sides of a polygon. If you want to test such a value, calculate it in a function of its own and test that function.
- The compiler gives a warning for an `assert` that calls a function. Store the result in a variable first, as `half_the_health_is_half_the_bar` does with `bar`.

## A frame

### In short

A frame is one turn of the loop. In that time, the program calculates, draws and gives the picture to the screen. If the screen shows 60 pictures per second, you have a 60th of a second for all of this. If a frame takes longer, the new picture is late, and the screen shows the old one again. The user sees that as a small jerk.

For this reason, a frame should not do any work whose duration you do not know. Reserving memory is such work. So reserve everything that you need before the loop starts.

The next module does this for sparks. The number of sparks changes all the time, but the memory does not. `room` is an array with space for the largest number of sparks, and `live` counts how many of them exist now. The expression `[Spark { }; MOST]` makes an array of `MOST` values, each of them `Spark { }`.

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

The test asks for 150 sparks twice. There is only room for 200, so the second call of `burst` adds 50 and then stops. Every spark lives for at least half a second, which is 30 steps. After that, the number goes down to 0.

Look at how `step` removes a spark. It copies the last spark to the place of the one that is gone, and makes `live` one smaller. The sparks that exist are therefore always the first `live` elements of the array. The loops run up to `live` and never have to check whether an element is in use. This works well for everything that appears and disappears in a game, such as shots, enemies and raindrops.

Cost: 200 sparks need 4,000 bytes, which are reserved once. To add a spark, the program stores its 20 bytes. To remove one, it copies another spark.

### Compared with Java, C and C++

In Java, programmers of games avoid making new objects in a frame, because the garbage collector can stop the program at any time. C and C++ have no garbage collector, but there too you avoid `malloc` in a frame. It uses a lock, and sometimes it has to ask the operating system for memory.

### All the rules

Between two turns of your code, the loop over `frames()` does the following, in this order.

1. It ends the last frame. raylib sends the corners of the shapes to the graphics card and shows the picture. With `vsync` it also waits for the screen.
2. raylib measures the time of the frame, and collects what happened to the keys, the mouse and the window.
3. It prepares the next part of the music that is playing, as `audio.update()` in [chapter 23]({{% relref "23-audio" %}}) does.
4. It checks whether the user wants to close the window. If so, it closes the window and the loop ends.
5. It reads the size of the window, calculates the place of the square in it and gives your code the canvas.

For your own code in the frame, this order works for every game: first read the keys, then do the steps, then draw. Create everything that the frame uses before the loop.

| Do not do this in a frame | Do this instead |
|---|---|
| `Texture.load`, `Texture.load_indexed`, `Texture.load_keyed`, `Font.load`, `audio.load` | load before the loop |
| `Texture.make` | make the image before the loop, and again only when the size of the window changes. `paint` is allowed in a frame |
| `text.format` for a score | pass the `f"..."` directly to `f.text` |
| `alloc` for each object that appears | use an array with room for the largest number, and a count |
| a `List` that grows without a limit | use the same array and count |
| `io.println` | print after the loop, or draw the number |
| reading and writing files | do it when a level starts or ends |

An array with a count does not keep the elements in order, because the last element moves to the free place. Sometimes the order matters, for example in a list of scores. Then move all later elements down by one place instead. [A complete game](#a-complete-game) uses an array with a count for its stars.

### How it works

raylib collects the corners of all shapes of a frame in one buffer. It sends the buffer to the graphics card when the frame ends. The card draws the buffer in pieces, which are called draw calls. All shapes in one draw call must use the same image and be of the same kind. When either of them changes, a new draw call starts.

- Most shapes, and texts in the font of raylib, use the same image and are of the same kind.
- Lines, ellipses and circles with a gradient are of a second kind.
- `circle_lines` is of a third kind.
- Every `Texture` and every loaded `Font` has its own image.
- An image that the program painted always has a draw call of its own. Each `paint` also starts new draw calls.

The buffer has room for 8,192 quads and 256 draw calls. If a frame needs more, raylib sends it in more than one part. The picture is the same.

The library itself follows the rule that a frame reserves no memory. The test `std_graphics_allocations` checks this. It uses the recorder and draws all kinds of shapes and texts a thousand times. Each time it also reads the keys, the mouse and the clock. It counts how often memory is reserved, and the result is 0. The functions of raylib that draw and send the corners do not reserve memory either. What the operating system and the driver of the graphics card do is outside the control of the library.

### What it costs

| What | Cost |
|---|---|
| Memory reserved on the heap in a frame | none |
| Locks | the table of handles is locked once per `texture`, `sprite` or `paint`, once per `frame` of an image, and twice for a `text_ex` of up to 255 bytes. Each piece of music that is playing locks the mixer once. The mixer is the part that adds all sounds together |
| A shape | one comparison, one multiplication of two matrices, and its corners |
| A draw call | one more for each change of image or kind |
| `frames()` between two turns | collecting the events, reading the clock, and the music that is playing |
| The buffer for the corners | reserved once, when the window opens |

The types of the module are small values. A frame passes them around on the stack. The next program prints their sizes in bytes.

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
Call      32
```

How long a frame takes depends on the computer, so measure it on yours. A first step is to draw `w.frame_time()` as a text in a corner of the window. [Chapter 21]({{% relref "21-performance" %}}) describes how to measure.

Which order to use: draw shapes of the same kind and with the same image one after the other. You can only do this where it does not matter which shape is on top. The order only makes a difference when you draw thousands of shapes.

### What to watch out for

- With `vsync`, `frame_time()` returns the time between two pictures, and that includes waiting for the screen. To see how long your own code takes, set `vsync: false`.
- If a frame loads a file, that frame can be late, and the music can stop for a moment.
- Another thread can calculate something for the game, but it must not draw. [Chapter 13]({{% relref "13-threads" %}}) shows how such a thread returns its result.

## A complete game

### In short

The game is called Stars. Stars and rocks fall from above, and the player moves a basket with the arrow keys.

- When a star touches the basket, you get a point.
- When a star falls past the basket, you lose a life.
- When a rock touches the basket, you also lose a life.
- After three lost lives the game is over, and Enter starts a new game.
- P pauses the game, and P again continues it.

The program uses everything from this chapter except images, sprites, `paint` and the mouse. It is easiest to read it from the end. `main` contains the loop, `draw` makes the picture, and the class `Game` contains the rules. In `main`, `f` is the frame. In the rest of the program, a `fall` is one star or one rock.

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

- `Game` contains everything that changes during the game. It draws nothing and does not use the window, so five of its seven tests need no window.
- `falls` is an array with a count, as in the last section. `add` puts a new star or rock behind the last one. `remove` moves the last one to the free place. After a `remove`, `step` does not increase `i`, because another star or rock is at that place now and must be handled too.
- `chance` is a generator of random numbers from [chapter 14]({{% relref "14-files-time-system" %}}). Each game uses one generator from start to end, so the field contains the generator itself and not a pointer to it. A field that contains an object is only possible in a class, so `Game` is a class and not a struct.
- `main` starts the generator with the time of the clock, so every game is different. A test starts it with a fixed number, so every run of the test is the same.
- `caught` compares the square around a star or a rock with the basket. It counts as caught as soon as it touches the basket, also at the side.
- `toggle_pause` only does something while a game is running. During a pause, `draw` writes on the screen how to continue. Otherwise the player might not know why nothing moves.
- `centred` uses the width of a text to put it in the middle.
- `star` draws on a canvas that is scaled to the size of a star. The corners of the star are therefore given in units of the star.
- The program reads `push` once per frame and uses it in each step. It calls `key_pressed` outside the steps, so a press is never lost or counted twice.
- All numbers that belong to the rules are at the top. Change `FIRST_WAIT` or `FASTEST` to make the game easier or harder.

Cost: the game itself reserves no memory on the heap. The variable `g` in `main` contains the generator and the array, which is 512 bytes. A frame reserves no memory.

### What you can change

You can try these changes yourself. Each of them is small.

- Make `FASTEST` larger when the score goes up.
- Use `graphics.hsv` to give each star a colour that depends on its speed.
- Store the best score in a file with [`anti.json`]({{% relref "24-json" %}}) when a game ends.
- Draw the basket with an image of your own.
- Add one sound for a star and another for a rock. [Chapter 23]({{% relref "23-audio" %}}) shows how, in a second game.
