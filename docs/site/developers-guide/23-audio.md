---
title: "Audio"
description: "Tones, sounds from files, volume, pitch and pan, music that streams, tests without a device, and a complete game with sound, with anti.audio."
summary: "`anti.audio`: a tone from a sine wave, sounds from files, volume, pitch and pan, one effect several times at once, music that streams from its file, tests of what a program plays, how the sound reaches the speaker and what it costs, and one complete game with sound."
date: 2026-12-23T12:00:00+01:00
lastmod: 2026-12-23T23:00:00+01:00
draft: true
weight: 230
tags: [compilers, programming-languages]
keywords: [audio, sound, music, tone, raylib, game, streaming]
---

This chapter makes a program audible. `import anti.audio;` is all it needs, as `import anti.graphics;` of [chapter 22]({{% relref "22-graphics" %}}) is all a drawing needs. The two work together and each works alone. The package holds the library underneath, raylib, for all six targets. A program with sound is linked like one with a window. On Linux it therefore needs the OpenGL and X11 libraries of the system, also without a window.

Each section opens with "In short": what the feature is for, a small program and its cost. Read those parts first if you are learning. The parts after them hold every rule, how the library works and its exact cost.

| You want to | Section |
|---|---|
| hear a tone, or play a file | [Sounds](#sounds) |
| play a long piece while the program runs | [Music](#music) |
| check what a program plays, in silence | [Tests of a sound](#tests-of-a-sound) |
| read a whole game with sound | [A complete game with sound](#a-complete-game-with-sound) |

Three rules hold in the whole chapter. A call that plays returns at once, and the sound goes on beside the program. A machine without a sound device is no failure, and every sound is silent there. One thread, the main one, makes and plays sounds. No call checks this, and a sound from another thread is a race: two threads change the same memory at once.

## Sounds

### In short

A `Sound` is a short effect that lies whole in memory. `audio.tone(hz, seconds)` makes one from a sine wave, with no file, and `play()` starts it. The number of waves per second, the frequency, decides how high a tone is. This program plays the note A for a second.

```anti built
//! name: note
import anti.audio;
import anti.time;

fn main() -> int
{
	let a = audio.tone(440.0, 1.0);
	a.set_volume(0.3);
	a.play();
	while a.playing() do {
		time.sleep(time.Duration.milliseconds(10));
	}
	return 0;
}
```

`play` returns at once, so the program waits for the end of the sound. A program that ends stops every sound, and one that ends right after `playing()` turned to `false` may cut off the last moment. A volume of 1.0 is the sound as it is, which is loud for a tone.

You do not have to delete a sound. The end of the program gives its memory back, and `unload()` does so earlier.

Use a `Sound` for a step, a shot or a click. A piece that lasts minutes is [music](#music), which needs less memory.

Cost: a sound takes 384,000 bytes per second of its length on a device of 48,000 samples a second. `play` allocates nothing.

### What you know

C has no sound in its library, and a program opens a device, chooses a format and fills buffers in a callback. Java has `javax.sound.sampled`, whose `Clip` plays a file that was read before.

### The feature

| Function | Gives |
|---|---|
| `audio.tone(hz, seconds)` | a sine wave of the full height. It lasts at most ten minutes, and one of no length is silent |
| `audio.load(path)` | the sound of a WAV, OGG, MP3 or QOA file. It may fail |

| Function of a sound | Does |
|---|---|
| `play()` | plays it from its start |
| `stop()` | stops it |
| `playing()` | gives whether it plays. It turns to `false` when the last samples went to the system, a moment before they are heard |
| `set_volume(v)` | 1.0 is the sound as it is, 0.0 is silence and 100.0 the most |
| `set_pitch(p)` | 2.0 is an octave higher, in half the time |
| `set_pan(p)` | places it from -1.0 at the left to 1.0 at the right |
| `unload()` | gives its memory back |

The three settings stay until the next call of the same function, and hold for a sound that plays now as well. A number that is not finite changes nothing, and neither does a pitch of 0.0 or less.

A half tone is the step from one key of a piano to the next. Twelve of them double the frequency. The next module plays a tune whose notes are counted in half tones from the A of 440 Hz.

```anti tested
//! name: melody
import anti.audio;
import anti.io;
import anti.math;
import anti.time;

const A4: f32 = 440.0;

/// The frequency of the note `n` half tones above the A of 440 Hz.
fn hz_of(n: int) -> f32
{
	return A4 * math.exp2(n as f32 / 12.0);
}

fn play_tune(tune: []int)
{
	for n in tune {
		let note = audio.tone(hz_of(n), 0.3);
		note.set_volume(0.3);
		note.play();
		while note.playing() do {
			time.sleep(time.Duration.milliseconds(5));
		}
		note.unload();
	}
}

fn main() -> int
{
	let tune = [3, 5, 7, 8, 10, 10];
	play_tune(tune[0..6]);
	return 0;
}

tests
{
	fn a_tune_plays_each_note_once()
	{
		let tune = [3, 5, 7, 8, 10, 10];
		play_tune(tune[0..6]);
		let plays = audio.recorded();
		assert(plays.len == 6);
	}

	fn twelve_half_tones_are_twice_the_frequency()
	{
		io.println(f"{hz_of(0):.1f} {hz_of(3):.1f} {hz_of(12):.1f}");
		let off = math.abs(hz_of(12) - 880.0);
		assert(off < 0.01);
	}
}
```

```text output
ok melody.a_tune_plays_each_note_once
440.0 523.3 880.0
ok melody.twelve_half_tones_are_twice_the_frequency
anti test: 2 tests in 1 modules, 0 modules failed
```

Under `anti test` every sound is silent and is over at once, so the test takes no time. [Tests of a sound](#tests-of-a-sound) describes `recorded`.

A file may be missing, so `load` may fail. A game goes on without one effect. A tone of no length is a sound that never plays, and it can stand in for the file.

```anti
import anti.audio;
import anti.io;

fn effect(path: str) -> audio.Sound
{
	return audio.load(path) catch e {
		io.eprintln(f"{path}: {e.message}, so this effect is silent");
		yield audio.tone(0.0, 0.0);
	};
}
```

The path is relative to the directory in which the program was started. [Images]({{% relref "22-graphics#images" %}}) of chapter 22 shows how to find a file beside the executable.

A window and a sound meet in the loop of the frames. A ball that bounces between the sides pings at each.

```anti built
//! name: bounce
import anti.audio;
import anti.graphics;
import anti.math;

fn main() -> int
{
	let w = graphics.open("Bounce") catch fatal;
	let ping = audio.tone(880.0, 0.08);
	let x: f32 = 0.5;
	let speed: f32 = 0.6;
	for f in w.frames() {
		x += speed * w.frame_time();
		if x < 0.1 || x > 0.9 {
			x = math.clamp(x, 0.1, 0.9);
			speed = -speed;
			ping.play();
		}
		f.clear(graphics.RAYWHITE);
		f.circle(graphics.xy(x, 0.5), 0.1, graphics.PINK);
	}
	return 0;
}
```

The ball follows `frame_time` here, since nothing depends on where it turns. A game with rules takes [fixed steps]({{% relref "22-graphics#movement-with-a-fixed-step" %}}), as the one at the end of this chapter does.

### One effect that overlaps itself

A sound that plays starts again at the next `play`, and what was left of it is lost. A game that fires three shots in a second wants to hear all three. It makes the same sound four times and takes the four in turn. `[Sound { }; VOICES]` is an array of `VOICES` empty sounds, which the loop then replaces by real ones.

```anti tested
//! name: voices
import anti.audio.{Sound};

const VOICES: int = 4;

/// One effect that may sound up to four times at once.
struct Effect
{
	voices: [VOICES]Sound,
	next: int = 0,

	pub fn play(self)
	{
		self.voices[self.next].play();
		self.next = (self.next + 1) % VOICES;
	}
}

fn shot() -> Effect
{
	let e = Effect { voices: [Sound { }; VOICES] };
	for i in 0..VOICES {
		e.voices[i] = audio.tone(660.0, 0.4);
		e.voices[i].set_volume(0.2);
	}
	return e;
}

tests
{
	fn the_fifth_shot_takes_the_first_voice_again()
	{
		let e = shot();
		for 0..5 {
			e.play();
		}
		let plays = audio.recorded();
		assert(plays[0].sound != plays[1].sound);
		assert(plays[4].sound == plays[0].sound);
	}
}
```

```text output
ok voices.the_fifth_shot_takes_the_first_voice_again
anti test: 1 tests in 1 modules, 0 modules failed
```

Four sounds of one file cost four times its memory. Take as many as you can hear at once.

### How it works

A sound is a row of numbers, its samples, which say where the membrane of the speaker stands. A device takes 44,100 or 48,000 of them per second and ear. The first sound or music of a program opens the device, and the end of the program closes it.

`load` reads the whole file and turns it into the form of the device: a 32-bit float for each ear and each sample. `tone` computes the sine for each of 44,100 samples per second and turns them the same way.

From the first sound on, a thread of the library runs beside the program. It asks which sounds play, adds their samples and hands the sum to the system. `play` only marks the sound as playing and sets it to its start. This is why it returns at once.

The volume multiplies each sample. The pitch makes the thread go through the samples faster or slower. The pan scales the two ears. At 0.0 each gets its samples times 0.69. At 1.0 the right one gets them whole and the left one none, so a file in stereo loses its left half there.

The sum of all sounds has a limit. What goes past 1.0 is cut off, which sounds harsh. Two tones of volume 1.0 in the middle reach 1.38 together. Give each sound a volume that leaves room for the others, such as 0.3.

A `Sound` is a handle, a number that names an entry of a table in the runtime. A copy names the same sound, and a setting through one copy holds for all. A call on a sound that was unloaded ends the program with `stale handle in` and the name of the function, in both modes. The end of the program unloads the rest.

A machine without a device is no failure. Every sound is silent there, and `playing()` gives `false`, so a loop that waits for the end of a sound ends. `load` still reads the file and fails where it does not load.

`anti.raylib` binds the sound part of raylib as a whole. A volume for all sounds at once is there. Call it after the first sound or music, which opens the device.

```anti
import anti.raylib as rl;

fn mute(muted: bool)
{
	let volume: f32 = 1.0;
	if muted {
		volume = 0.0;
	}
	rl.SetMasterVolume(volume);
}
```

### What it costs

| Cost | Count |
|---|---|
| The samples of a sound | 8 bytes per sample of the device, whatever the file holds. At 48,000 a second, a ping of 0.08 seconds is 30,720 bytes and a minute is 23 million |
| A `Sound` | 16 bytes, a handle |
| `load`, `tone` | the file or the first samples as well, which they give back before they return |
| `play`, `stop`, `playing`, the settings | no heap allocation. Two locks: that of the table of the handles and that of the mixer |
| A sound that does not play | its memory. The mixer passes over it with one compare |
| The executable | the sound part of raylib. `note` is 269,936 bytes in a release build for macos-arm64 |

The mixer holds its lock while it adds the sounds of one round. `play` may wait for that long.

The choice: a `Sound` for what is short or must start at once. Music for what is long. A `tone` for a first version and for signals, since no file has to travel with the program.

### Pitfalls

- `play` on a sound that plays starts it again. Two overlapping plays of one effect need two sounds.
- Load a sound before the loop. `audio.tone` and `audio.load` in the loop make a new sound at every frame, and none of them is given back before the program ends.
- A tone ends where its time is up, also in the middle of a wave, and then clicks. It ends at rest when `hz` times `seconds` is a whole number, as 440.0 times 1.0 is.
- The ending of the name tells `load` the format, in small letters or in capitals. A file without an ending does not load, and neither does one that ends in `.Wav`. FLAC is not among the formats.
- A loop that waits for `playing()` may wait for good where the user pulls out the device. Give such a loop a limit of its own.
- A higher pitch makes a sound shorter as well. A tune of one sound at different pitches has notes of different lengths.

## Music

### In short

`audio.music(path)` opens a long file and reads it in parts while it plays. At its end it begins again, until the program calls `stop`. This program plays a file behind a window. The space bar lets the music sink to silence in two seconds.

```anti tested
//! name: ending
import anti.audio.{Music};
import anti.graphics;
import anti.io;
import anti.math;

const FADE: f32 = 2.0;
const LOUD: f32 = 0.6;

/// The volume of the music `since` seconds after its end began.
fn faded(since: f32) -> f32
{
	return LOUD * math.clamp(1.0 - since / FADE, 0.0, 1.0);
}

fn show(path: str) may fail
{
	let w = try graphics.open("The end");
	let song = try audio.music(path);
	song.set_volume(LOUD);
	song.play();
	let since: f32 = 0.0;
	let ends = false;
	for f in w.frames() {
		if w.key_pressed(graphics.Key.SPACE) {
			ends = true;
		}
		if ends && song.playing() {
			since += w.frame_time();
			song.set_volume(faded(since));
			if since >= FADE {
				song.stop();
			}
		}
		f.clear(graphics.BLACK);
	}
}

fn main(args: []str) -> int
{
	if args.len < 2 {
		io.eprintln("give the path of a piece of music");
		return 1;
	}
	show(args[1]) catch fatal;
	return 0;
}

tests
{
	fn the_music_sinks_to_silence()
	{
		for quarter in 0..5 {
			let since = 0.5 * quarter as f32;
			io.println(f"{since:.1f} s: volume {faded(since):.2f}");
		}
		let late = faded(9.0);
		assert(late == 0.0);
	}
}
```

```text output
0.0 s: volume 0.60
0.5 s: volume 0.45
1.0 s: volume 0.30
1.5 s: volume 0.15
2.0 s: volume 0.00
ok ending.the_music_sinks_to_silence
anti test: 1 tests in 1 modules, 0 modules failed
```

`faded` holds the rule for the volume, so the test needs neither a file nor a window. The loop over `frames()` keeps the music filled, and the program does nothing for it. The end of the program closes the music and its file, and `unload()` does so earlier.

Cost: the buffers of the stream, whatever the length of the file. An MP3 of ten minutes takes the memory of one of ten seconds.

### What you know

A `Clip` of Java holds the whole file in memory, and a program streams by hand with a `SourceDataLine`. SDL_mixer in C has both kinds, `Mix_Chunk` and `Mix_Music`, as `anti.audio` has.

### The feature

`audio.music(path)` takes a WAV, OGG, MP3, QOA, XM or MOD file. It fails where the file does not load, and for a WAV whose samples have other than 16, 24 or 32 bits. Samples of 24 bits are turned into 16.

| Function of music | Does |
|---|---|
| `play()` | plays it, and begins again at its end |
| `stop()` | stops it and goes back to its start |
| `pause()`, `resume()` | hold it where it is, and go on from there |
| `set_volume(v)` | 1.0 is the music as it is, 0.0 is silence and 100.0 the most. A number that is not finite changes nothing |
| `playing()` | gives whether it plays. Music that is paused does not |
| `unload()` | closes the file and gives the memory back |

Music has no pitch and no pan. More than one piece may play at once, as a change from one to the next needs.

The loop over `frames()` keeps the music filled. A program without a window calls `audio.update()` many times a second, at least every twentieth of one.

```anti
import anti.audio;
import anti.time;

fn play_for(path: str, span: time.Duration) may fail
{
	let m = try audio.music(path);
	m.play();
	let start = time.now();
	while time.Duration.between(start, time.now()).as_seconds() < span.as_seconds() do {
		audio.update();
		time.sleep(time.Duration.milliseconds(10));
	}
	m.unload();
}
```

### How it works

A stream has a buffer of two halves. The mixer plays one half while the other waits. `update` looks at each piece that plays, and where a half was played, it reads the next part of the file into it. It unpacks the part on the way, on the thread of the program.

A program that does not call `update` in time lets the mixer reach a half that was not filled. The music is silent then. At the next `update` it goes on from the place where it stopped.

`music` fills the stream once before it returns. All the memory that the later updates need is made there, so `play` and `update` allocate nothing. An MP3 that does not state its length is read through once in `music`, to count its samples. Open music before the loop for that reason.

### What it costs

| Cost | Count |
|---|---|
| The buffer of a stream | two halves of 12,800 samples each on a device of 48,000. In stereo that is 102,400 bytes for an OGG, a MOD or a WAV of 16 bits. An MP3, a QOA, an XM and a WAV of 32 bits take 204,800, since their samples are 32-bit floats |
| The file | read in parts. An XM or MOD, which holds notes and short samples, is read whole |
| The unpacking | a buffer of one half, which all music shares, and the state of the decoder of the format |
| `audio.update()` | a walk over the music that is loaded, with the lock of the mixer once per piece that was started. No heap allocation |
| A frame in which a half was played | the reading and unpacking of the next part, on the main thread. It holds the lock of the mixer meanwhile, so a slow disk can stop every sound and not the music alone |
| `Music` | 16 bytes, a handle |

The choice: music for what is longer than a few seconds. A sound for what must start many times, since a sound needs no reading.

### Pitfalls

- Music that stutters is music whose `update` comes too late. A frame that loads a file is one cause.
- `break` ends the loop of the frames, and nothing fills the music from then on. Call `stop`, or go on with `audio.update()`.
- Music falls silent while its window is minimized, since the loop over `frames()` waits there. It goes on when the window is back.
- `resume` after `stop` does nothing. `play` starts the piece again.

## Tests of a sound

### In short

Under `anti test` no device opens and nothing is heard. `audio.recorded()` gives a list of what the test played, each entry with its sound, its volume, its pitch and its pan. The next module plays a step from the side on which somebody walks.

```anti tested
//! name: footstep
import anti.audio;

pub fn step_at(s: audio.Sound, x: f32)
{
	s.set_pan(x * 2.0 - 1.0);
	s.set_volume(0.5);
	s.play();
}

tests
{
	fn a_step_at_the_right_edge_is_heard_at_the_right()
	{
		let step = audio.tone(110.0, 0.05);
		step_at(step, 0.5);
		step_at(step, 1.0);
		let plays = audio.recorded();
		assert(plays.len == 2);
		assert(plays[0].pan == 0.0 && plays[1].pan == 1.0);
		assert(plays[1].volume == 0.5);
	}
}
```

```text output
ok footstep.a_step_at_the_right_edge_is_heard_at_the_right
anti test: 1 tests in 1 modules, 0 modules failed
```

An x of 0.5 is the middle of the window and becomes the pan 0.0. The right edge becomes 1.0. The test reads both from the list.

Cost: in a program outside `anti test`, one question to the runtime per `play`.

### What you know

A test of sound in most languages needs a device, or a stand-in for the library that the program is written against. Here the library itself has the stand-in.

### The feature

`audio.recorded()` is a `[]audio.Play` in the order of the calls. Each test starts with an empty list.

| Field of a `Play` | Holds |
|---|---|
| `sound` | the sound. `==` tells whether two are the same |
| `volume`, `pitch`, `pan` | what the sound was set to when it was played |

- A silent sound never plays, so `playing()` is `false` in a test and a loop that waits for it ends at once.
- `load` and `music` still read their file, so a test finds a missing one. `Texture.load` of chapter 22 does not.
- Music leaves no entry. Put a rule such as `faded` above into a function and test that.

### How it works

The runner of `anti test` tells the runtime which test runs. `tone` and `load` ask the runtime and make a sound without samples. `play` writes one entry into an array.

### What it costs

| Cost | Count |
|---|---|
| A `Play` | 32 bytes |
| The list | one array for 65,536 plays, made at the first sound of the run |
| A play past the room | is not kept |

### Pitfalls

- The entry holds what the sound was set to at the `play`. A `set_volume` after it changes no entry.
- Compare a volume such as 0.3 with the same literal. A computed one may differ in its last bit, so ask for a range there, as for the pan of `bricks` below.

## A complete game with sound

### In short

The game is called Bricks. A ball breaks the bricks of a wall, and the arrow keys move the paddle that sends it back up. Space starts the ball. Each row of the wall has a note of its own, and a brick sounds from the side on which it stood. The game ends with the last brick or the third lost ball, and Enter starts it again.

```anti tested
//! name: bricks
import anti.audio.{Sound};
import anti.graphics.{Canvas, Key, Rect, Vec2, Window, xy};
import anti.math;

// The rules of the game, in units of the square and in seconds.
const STEP: f32 = 1.0 / 60.0;
const LONGEST: f32 = 0.25;
const ROWS: int = 5;
const COLUMNS: int = 8;
const BRICKS: int = ROWS * COLUMNS;
const BRICK: Vec2 = Vec2 { x: 0.12, y: 0.04 };
const GAP: f32 = 0.005;
const TOP: f32 = 0.12;
const SIDE: f32 = 0.02;
const RADIUS: f32 = 0.012;
const PADDLE: Vec2 = Vec2 { x: 0.18, y: 0.02 };
const PADDLE_TOP: f32 = 0.93;
const PADDLE_SPEED: f32 = 1.1;
const BALL_SPEED: f32 = 0.7;
const BALLS: int = 3;

/// What a step did that can be heard. `row` is that of the brick it hit.
struct Heard
{
	row: ?int = none,
	paddle: bool = false,
	lost: bool = false,
}

struct Game
{
	standing: [BRICKS]bool = [true; BRICKS],
	bricks: int = BRICKS,
	paddle: f32 = 0.41,
	ball: Vec2 = Vec2 { x: 0.5, y: 0.9 },
	speed: Vec2 = Vec2 { x: 0.0, y: 0.0 },
	flies: bool = false,
	balls: int = BALLS,

	fn over(self) -> bool
	{
		return self.balls == 0 || self.bricks == 0;
	}
}

/// Where brick `i` stands. The bricks are counted row by row.
fn place(i: int) -> Rect
{
	return Rect {
		x: SIDE + BRICK.x * (i % COLUMNS) as f32,
		y: TOP + BRICK.y * (i / COLUMNS) as f32,
		width: BRICK.x - GAP,
		height: BRICK.y - GAP,
	};
}

fn touches(ball: Vec2, r: Rect) -> bool
{
	return ball.x + RADIUS > r.x && ball.x - RADIUS < r.x + r.width
		&& ball.y + RADIUS > r.y && ball.y - RADIUS < r.y + r.height;
}

/// The speed of a ball that leaves the paddle: up in the middle, and up to 60
/// degrees to the side at an end.
fn bounce(ball: f32, paddle: f32) -> Vec2
{
	let part = math.clamp((ball - paddle) / PADDLE.x * 2.0 - 1.0, -1.0, 1.0);
	let turn = part * 60.0 * math.DEG2RAD;
	return xy(BALL_SPEED * math.sin(turn), -BALL_SPEED * math.cos(turn));
}

fn step(g: *Game, push: f32, launch: bool) -> Heard
{
	let heard = Heard { };
	if g.over() {
		return heard;
	}
	g.paddle = math.clamp(g.paddle + push * PADDLE_SPEED * STEP, 0.0, 1.0 - PADDLE.x);
	if !g.flies {
		g.ball = xy(g.paddle + PADDLE.x / 2.0, PADDLE_TOP - RADIUS);
		if launch {
			g.flies = true;
			g.speed = bounce(g.ball.x + 0.03, g.paddle);
			heard.paddle = true;
		}
		return heard;
	}
	let before = g.ball;
	g.ball.x += g.speed.x * STEP;
	g.ball.y += g.speed.y * STEP;
	if g.ball.x < RADIUS || g.ball.x > 1.0 - RADIUS {
		g.ball.x = math.clamp(g.ball.x, RADIUS, 1.0 - RADIUS);
		g.speed.x = -g.speed.x;
	}
	if g.ball.y < RADIUS {
		g.ball.y = RADIUS;
		g.speed.y = -g.speed.y;
	}
	for i in 0..BRICKS {
		let r = place(i);
		if g.standing[i] && touches(g.ball, r) {
			g.standing[i] = false;
			g.bricks -= 1;
			// A ball that was beside the brick before the step met its side.
			if before.y + RADIUS > r.y && before.y - RADIUS < r.y + r.height {
				g.speed.x = -g.speed.x;
			} else {
				g.speed.y = -g.speed.y;
			}
			// Back to where it touched nothing, so no step starts inside a brick.
			g.ball = before;
			heard.row = i / COLUMNS;
			break;
		}
	}
	let paddle = Rect { x: g.paddle, y: PADDLE_TOP, width: PADDLE.x, height: PADDLE.y };
	if g.speed.y > 0.0 && touches(g.ball, paddle) {
		g.speed = bounce(g.ball.x, g.paddle);
		heard.paddle = true;
	}
	if g.ball.y > 1.0 + RADIUS {
		g.flies = false;
		g.balls -= 1;
		heard.lost = true;
	}
	return heard;
}

struct Sounds
{
	rows: [ROWS]Sound,
	paddle: Sound,
	lost: Sound,
}

fn sounds() -> Sounds
{
	let s = Sounds {
		rows: [Sound { }; ROWS],
		paddle: audio.tone(220.0, 0.05),
		lost: audio.tone(110.0, 0.4),
	};
	let notes: [ROWS]f32 = [880.0, 784.0, 659.3, 587.3, 523.3];
	for i in 0..ROWS {
		s.rows[i] = audio.tone(notes[i], 0.1);
		s.rows[i].set_volume(0.3);
	}
	s.paddle.set_volume(0.4);
	s.lost.set_volume(0.4);
	return s;
}

/// Play what a step did, a brick from the side on which it stood.
fn play(s: *Sounds, heard: Heard, x: f32)
{
	if let row = heard.row {
		s.rows[row].set_pan(x * 2.0 - 1.0);
		s.rows[row].play();
	}
	if heard.paddle {
		s.paddle.play();
	}
	if heard.lost {
		s.lost.play();
	}
}

fn draw(c: Canvas, g: *Game)
{
	c.clear(graphics.BLACK);
	c.square(graphics.hex(0x101830FF));
	for i in 0..BRICKS {
		if g.standing[i] {
			c.rect(place(i), graphics.hsv(60.0 * (i / COLUMNS) as f32, 0.7, 0.9));
		}
	}
	c.rect(Rect { x: g.paddle, y: PADDLE_TOP, width: PADDLE.x, height: PADDLE.y },
		graphics.RAYWHITE);
	c.circle(g.ball, RADIUS, graphics.WHITE);
	c.text(xy(0.02, 0.03), 0.05, f"{BRICKS - g.bricks}", graphics.WHITE);
	c.text(xy(0.75, 0.03), 0.05, f"balls {g.balls}", graphics.WHITE);
	if g.bricks == 0 {
		c.text(xy(0.25, 0.5), 0.1, "You win", graphics.GOLD);
	} else if g.balls == 0 {
		c.text(xy(0.25, 0.5), 0.1, "Game over", graphics.WHITE);
	}
	if g.over() {
		c.text(xy(0.25, 0.62), 0.04, "Press Enter to play again", graphics.LIGHTGRAY);
	} else if !g.flies {
		c.text(xy(0.25, 0.62), 0.04, "Press Space to start the ball", graphics.LIGHTGRAY);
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
	let w = graphics.open("Bricks") catch fatal;
	let s = sounds();
	let g = Game { };
	let left: f32 = 0.0;
	let launch = false;
	for f in w.frames() {
		if w.key_pressed(Key.ENTER) && g.over() {
			g = Game { };
		}
		launch = launch || w.key_pressed(Key.SPACE);
		let push = push_of(w);
		left += math.min(w.frame_time(), LONGEST);
		while left >= STEP do {
			let heard = step(&g, push, launch);
			play(&s, heard, g.ball.x);
			launch = false;
			left -= STEP;
		}
		draw(f, &g);
	}
	return 0;
}

tests
{
	fn a_brick_that_is_hit_falls_and_sounds()
	{
		let s = sounds();
		let g = Game { ball: xy(0.08, 0.29), speed: xy(0.0, -0.7), flies: true };
		let heard = step(&g, 0.0, false);
		assert(g.bricks == BRICKS - 1 && g.speed.y > 0.0);
		play(&s, heard, g.ball.x);
		let plays = audio.recorded();
		assert(plays.len == 1 && plays[0].sound == s.rows[3]);
		assert(plays[0].pan < -0.8);
	}

	fn a_ball_that_meets_the_side_of_a_brick_turns_sideways()
	{
		let g = Game { ball: xy(0.12, 0.3), speed: xy(0.7, -0.1), flies: true };
		g.standing[32] = false;
		step(&g, 0.0, false);
		assert(!g.standing[33] && g.speed.x < 0.0 && g.speed.y < 0.0);
	}

	fn a_ball_in_a_corner_leaves_the_way_it_came()
	{
		let g = Game { ball: xy(0.125, 0.185), speed: xy(0.5, 0.5), flies: true };
		g.standing[8] = false;
		step(&g, 0.0, false);
		step(&g, 0.0, false);
		assert(!g.standing[9] && !g.standing[16]);
		assert(g.speed.x < 0.0 && g.speed.y < 0.0);
	}

	fn a_lost_ball_is_heard_once()
	{
		let s = sounds();
		let g = Game { ball: xy(0.5, 1.02), speed: xy(0.0, 0.7), flies: true };
		for 0..60 {
			let heard = step(&g, 0.0, false);
			play(&s, heard, g.ball.x);
		}
		let plays = audio.recorded();
		assert(g.balls == BALLS - 1 && plays.len == 1);
		assert(plays[0].sound == s.lost);
	}

	fn the_ball_leaves_an_end_of_the_paddle_to_the_side()
	{
		let g = Game { ball: xy(0.58, 0.915), speed: xy(0.0, 0.7), flies: true };
		let heard = step(&g, 0.0, false);
		assert(heard.paddle && g.speed.y < 0.0 && g.speed.x > 0.5);
	}

	fn a_player_who_follows_the_ball_clears_the_wall()
	{
		let g = Game { };
		let steps = 0;
		while !g.over() && steps < 100000 do {
			let aim = g.ball.x - PADDLE.x * (0.2 + 0.1 * (steps / 60 % 7) as f32);
			let push = math.clamp((aim - g.paddle) / (PADDLE_SPEED * STEP), -1.0, 1.0);
			step(&g, push, true);
			steps += 1;
		}
		assert(g.bricks == 0);
	}

	fn every_brick_is_drawn()
	{
		let g = Game { };
		let w = graphics.open("Bricks") catch fatal;
		for f in w.frames() {
			draw(f, &g);
		}
		let shapes = graphics.count(graphics.Shape.Rect);
		assert(shapes == BRICKS + 1);
	}
}
```

```text output
ok bricks.a_brick_that_is_hit_falls_and_sounds
ok bricks.a_ball_that_meets_the_side_of_a_brick_turns_sideways
ok bricks.a_ball_in_a_corner_leaves_the_way_it_came
ok bricks.a_lost_ball_is_heard_once
ok bricks.the_ball_leaves_an_end_of_the_paddle_to_the_side
ok bricks.a_player_who_follows_the_ball_clears_the_wall
ok bricks.every_brick_is_drawn
anti test: 7 tests in 1 modules, 0 modules failed
```

Build it with `antic bricks.anti` and start `./bricks`.

- `step` holds the rules. It draws nothing and plays nothing. What it did is its result, a `Heard`, and `play` turns that into sound. The rules can therefore be tested without a sound, and the sounds without a window.
- `row` is an `?int` of [chapter 7]({{% relref "07-optionals" %}}), since most steps hit no brick. `if let` takes the number out where there is one.
- `[true; BRICKS]` is an array of `BRICKS` times `true`, so every brick stands at the start.
- `sounds` makes all seven sounds before the loop. The loop only plays them.
- The place at which the ball meets the paddle decides its way, so the player aims. `bounce` turns that place into an angle.
- `step` breaks one brick at most, so a step has one sound of a brick.
- `before` is the place of the ball before the step. A ball that was beside the brick then met its side, and turns left or right. Any other hit turns it up or down.
- After a hit the ball goes back to `before`, so it never starts a step inside a brick. In a corner it breaks one brick in each of two steps and leaves the way it came.
- `launch` keeps a press of the space bar until a step took it, as [Keys and mouse]({{% relref "22-graphics#keys-and-mouse" %}}) describes.
- One test plays a whole game. It moves the paddle under the ball, step by step, until the wall is gone. This finds a brick that no ball can reach, which no single step shows.

Cost: seven sounds of 0.95 seconds together, 364,800 bytes on a device of 48,000 samples a second. The game itself is a struct without a heap block, and starting again is the store of a new one. A frame allocates nothing.

### What you can change

Each of these is a small step from here.

- Play a file in place of a tone, with `effect` of [Sounds](#sounds).
- Add music with `audio.music`, and lower its volume while the ball waits.
- Let `BALL_SPEED` grow with each wall, and build the next wall when one is gone.
- Let a brick burst into the sparks of [A frame]({{% relref "22-graphics#a-frame" %}}).
- Move the paddle with the mouse: `w.mouse().x - PADDLE.x / 2.0` is the place it should have.
