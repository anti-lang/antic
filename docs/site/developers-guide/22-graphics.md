---
title: "Graphics"
description: "A window, shapes, colours, input, movement and transforms with anti.graphics, and tests of a drawing without a window."
summary: "`anti.graphics`: a window, the unit square, shapes and colours, the keyboard and the mouse, a game loop of fixed steps, transforms, images and fonts, and tests of a drawing without a window."
date: 2026-12-23T12:00:00+01:00
lastmod: 2026-12-23T12:00:00+01:00
draft: true
weight: 220
tags: [compilers, programming-languages]
keywords: [graphics, window, drawing, raylib, animation, input, game loop]
---

`import anti.graphics;` is all a program needs to draw. The package holds the library underneath, raylib, for all six targets, and the build links it. No option, no download and no set-up call is needed.

## A window

### What you know

In C a window takes a library such as SDL, GLFW or raylib, its headers and its flags for the linker. Java has Swing and JavaFX, whose program hands control to an event loop and draws in callbacks. In all of them a position is a pixel, so a program looks different on every screen until it does the arithmetic itself.

### The feature

This program opens a window and draws a circle until the user closes it.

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

Save it as `hello_window.anti`, build it with `antic hello_window.anti` and start `./hello_window`. Escape or the close button ends it.

- `import anti.graphics.{xy};` makes `xy` visible without the name of its module. It makes `graphics` visible as well, as a plain import does.
- `graphics.open(title)` opens a window of two thirds of the monitor. It may fail with `graphics.NoDisplay`, on a machine without a display.
- `for f in w.frames()` runs once per frame, as often as the screen shows one. `f` is the canvas of that frame, and what the body draws appears at its end. The loop ends when the user closes the window.
- Each frame starts with `f.clear(color)` and draws everything again. What must live from one frame to the next is a variable before the loop.

Every position and size is in units of a square, the largest one that fits the window, in its centre. Its top left corner is `(0.0, 0.0)` and its bottom right corner `(1.0, 1.0)`, so y points down. `xy(0.5, 0.5)` is the middle of every window on every screen. The circle above has a radius of a quarter of the square.

`f.bounds` is the rectangle of the whole window in the same units, which is wider than the square in a wide window. `f.pixel` is the length of one pixel.

### Shapes and colours

| Function of the canvas | Draws |
|---|---|
| `clear(color)` | the whole window in one colour |
| `rect(r, color)`, `rect_lines(r, thick, color)` | a rectangle, filled or its edges |
| `rect_gradient_v(r, top, bottom)` | a rectangle from one colour to another |
| `circle(at, radius, color)`, `circle_lines(at, radius, color)` | a circle about `at`, filled or its edge |
| `circle_gradient(at, radius, inner, outer)` | a circle from one colour to another |
| `ellipse(at, rx, ry, color)` | an ellipse about `at` |
| `line(a, b, thick, color)` | a line |
| `triangle(a, b, c, color)` | a triangle |
| `poly(at, sides, radius, degrees, color)` | a regular polygon |
| `square(color)` | the unit square of the canvas |
| `text(at, size, f, color)` | a text whose top left corner is `at` |

A point is a `Vec2`, which `xy(x, y)` makes. A rectangle is `graphics.Rect { x: 0.1, y: 0.1, width: 0.3, height: 0.2 }`. A text is an `f"..."` or a `str`, as in `io.println`.

A colour has a name, as `graphics.RED`, or comes from `graphics.hex(0xFF8800FF)`, whose last byte is the alpha, or from `graphics.hsv(hue, saturation, value)`. `c.fade(0.5)` gives a colour half transparent. `a.lerp(b, t)` is the colour `t` of the way from `a` to `b`, and `c.brightness(k)` a lighter or a darker one.

A program can draw without a window. Under `anti test` a window opens over a recorder, which keeps the calls of one frame. The next module draws a face, and its test counts what the face is made of.

```anti tested
//! name: face
import anti.graphics.{Canvas, xy};

pub fn face(c: Canvas)
{
	c.circle(xy(0.5, 0.5), 0.4, graphics.GOLD);
	c.circle(xy(0.35, 0.4), 0.05, graphics.BLACK);
	c.circle(xy(0.65, 0.4), 0.05, graphics.BLACK);
	c.line(xy(0.35, 0.65), xy(0.65, 0.65), 0.03, graphics.BLACK);
}

tests
{
	fn a_face_has_a_head_two_eyes_and_a_mouth()
	{
		let w = graphics.open("Face") catch fatal;
		for f in w.frames() {
			face(f);
		}
		let circles = graphics.count(graphics.Shape.Circle);
		let lines = graphics.count(graphics.Shape.Line);
		assert(circles == 3 && lines == 1);
		let head = graphics.recorded()[0];
		assert(head.size.x == 0.4 && head.color == graphics.GOLD);
	}
}
```

```text output
ok face.a_face_has_a_head_two_eyes_and_a_mouth
anti test: 1 tests in 1 modules, 0 modules failed
```

### The window and its size

`graphics.open(title)` is short for `graphics.Window { }` and `start(title)`. A program that wants another window writes the literal.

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
| `width`, `height` | 0, which is two thirds of the monitor | the size in screen points |
| `resizable` | `true` | the user may change the size |
| `vsync` | `true` | a frame waits for the screen |
| `highdpi`, `msaa` | `true` | all pixels of a dense screen, and smooth edges |
| `fullscreen`, `maximized`, `borderless` | `false` | the state the window opens in |

The size in points matters to the window alone. The drawing is in units of the square whatever the size is. `w.screen_width()` and `w.monitor_width()` give the sizes, with a `height` of each.

## Movement and input

### What you know

A program that moves a thing by a fixed amount per frame runs twice as fast on a screen of 120 frames a second. The common repair is to multiply each speed by the time of the last frame. The game then depends on the frames in another way. One long frame moves a ball through a wall, and no two runs are the same.

### The feature

A game takes steps of one fixed length and draws as often as the screen asks. `w.frame_time()` is the seconds that the last frame took. The loop adds it to the time that is left, and takes a step for each whole `STEP` in it. What remains waits for the next frame.

The next program moves a paddle with the arrow keys and lets a ball bounce. The space bar holds the game.

```anti tested
//! name: paddle
import anti.graphics.{Key, Rect, Window, xy};
import anti.math;

const STEP: f32 = 1.0 / 60.0;
const LONGEST: f32 = 0.25;

struct Game
{
	ball: graphics.Vec2,
	speed: graphics.Vec2,
	paddle: f32,
	score: int,
}

fn new_game() -> Game
{
	return Game { ball: xy(0.5, 0.1), speed: xy(0.4, 0.6), paddle: 0.4, score: 0 };
}

fn step(g: *Game, push: f32)
{
	g.paddle = math.clamp(g.paddle + push * STEP, 0.0, 0.8);
	g.ball.x += g.speed.x * STEP;
	g.ball.y += g.speed.y * STEP;
	if g.ball.x < 0.0 || g.ball.x > 1.0 {
		g.ball.x = math.clamp(g.ball.x, 0.0, 1.0);
		g.speed.x = -g.speed.x;
	}
	if g.ball.y < 0.0 {
		g.ball.y = 0.0;
		g.speed.y = -g.speed.y;
	}
	let over = g.ball.x > g.paddle && g.ball.x < g.paddle + 0.2;
	if g.ball.y > 0.95 && g.speed.y > 0.0 && over {
		g.speed.y = -g.speed.y;
		g.score += 1;
	}
	if g.ball.y > 1.0 {
		*g = new_game();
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
	let w = graphics.open("Paddle") catch fatal;
	let g = new_game();
	let left: f32 = 0.0;
	let held = false;
	for f in w.frames() {
		if w.key_pressed(Key.SPACE) {
			held = !held;
		}
		left += math.min(w.frame_time(), LONGEST);
		while left >= STEP do {
			if !held {
				step(&g, push_of(w));
			}
			left -= STEP;
		}
		f.clear(graphics.RAYWHITE);
		f.rect(Rect { x: g.paddle, y: 0.95, width: 0.2, height: 0.03 }, graphics.DARKGRAY);
		f.circle(g.ball, 0.02, graphics.RED);
		f.text(xy(0.02, 0.02), 0.06, f"{g.score}", graphics.GRAY);
	}
	return 0;
}

tests
{
	fn a_second_moves_the_ball_by_its_speed()
	{
		let g = new_game();
		for 0..60 {
			step(&g, 0.0);
		}
		let x_off = math.abs(g.ball.x - 0.9);
		let y_off = math.abs(g.ball.y - 0.7);
		assert(x_off < 0.001 && y_off < 0.001);
	}
}
```

```text output
ok paddle.a_second_moves_the_ball_by_its_speed
anti test: 1 tests in 1 modules, 0 modules failed
```

- A frame of a fast screen may hold no step, and a frame of a slow one more than one. The ball moves at one speed on both.
- `LONGEST` limits the time of one frame. Without it a program that stood still for a minute would take 3,600 steps at once.
- The loop reads `key_pressed` once per frame, outside the steps. It is true for one frame alone. Inside the steps, a frame without a step would lose the press, and one with two steps would count it twice.
- `step` changes the game and draws nothing, and the loop draws the game and changes nothing. The test therefore needs no window. It takes 60 steps, a second of the game, and finds the ball where its speed leads.

| Function of the window | Gives |
|---|---|
| `key_down(k)` | whether a key is held |
| `key_pressed(k)`, `key_released(k)` | whether it went down or came up since the last frame |
| `mouse()` | where the mouse is, in units of the square |
| `mouse_down(b)`, `mouse_pressed(b)`, `mouse_wheel()` | the buttons and the wheel |
| `gamepad_button_down(pad, b)` | a button of a gamepad, the first being 0 |
| `time()` | the seconds since the window opened |

The keys are the enum `graphics.Key`, the buttons `graphics.Mouse` and `graphics.Pad`. A jump is a `key_pressed`, which is true for one frame. A walk is a `key_down`.

## Moving the canvas

### The feature

`c.move(x, y)`, `c.turn(degrees)` and `c.scale(k)` give a new canvas whose unit square is moved, turned or scaled. The canvas they are called on stays as it is. A function that draws into the unit square can so draw anywhere, at any size.

```anti tested
//! name: clock
import anti.graphics.{Canvas, xy};
import anti.math;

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

A move after a scale moves by the scaled unit, so `quarter.move(1.0, 0.0)` is half the square to the right. A turn is clockwise, about the top left corner of the canvas. `hand` therefore moves to the centre first.

### Images and fonts

`graphics.Texture.load(path)` reads an image and `graphics.Font.load(path, size)` a font. Both may fail, and both need an open window, since the graphics card holds them.

```anti
import anti.graphics.{Font, Texture, xy};

fn show(picture: str, letters: str) may fail
{
	let w = try graphics.open("Picture");
	let t = try Texture.load(picture);
	let font = try Font.load(letters, 64);
	for f in w.frames() {
		f.clear(graphics.BLACK);
		f.texture(t, xy(0.1, 0.1), 0.8, graphics.WHITE);
		f.text_ex(font, xy(0.1, 0.9), 0.08, "a picture", graphics.WHITE);
	}
}
```

The width of the image is in units, and its height follows its shape. The tint multiplies the colours of the image, so `WHITE` leaves them as they are. `unload()` gives one back before the window closes, and the end of the window gives back the rest.

## How it works

`anti.graphics` is a module of Anti over raylib, and each function names the function of raylib under it in its documentation. A `Window`, a `Texture` and a `Font` are handles, as a file of [chapter 14]({{% relref "14-files-time-system" %}}) is. A copy names the same one, and a call on one that was closed ends the program.

`frames()` is an iterator of [chapter 4]({{% relref "04-flow" %}}). Each step ends the frame before, which shows it and waits for the screen, and begins the next. It also feeds the music of [chapter 23]({{% relref "23-audio" %}}).

`anti.raylib` binds the whole of raylib for a program that needs more, such as a shader or a camera in three dimensions.

## What it costs

| Cost | Count |
|---|---|
| Heap allocations of a frame | 0. The window makes its room when it opens |
| A canvas | a value in the frame of the function. `move`, `turn` and `scale` copy it |
| A program that imports `anti.graphics` | raylib in the executable. Nothing to install beside it |

## Pitfalls

- A window opens on the main thread alone. `start` fails with `graphics.NotMainThread` on any other.
- One program has one window at a time. A second `open` fails while the first is open.
- `break` leaves the loop and keeps the window. `w.close()` or the end of the program closes it.
- A position in pixels, as raylib takes, draws far outside the window. The window ends near 1.0.
- Load an image before the loop. A `Texture.load` in the loop reads the file at every frame.
