---
title: "Audio"
description: "How to make sound with anti.audio: tones, sounds from files, volume, pitch and pan, long music, tests without a sound device, and a complete game."
summary: "How to add sound to a program with `anti.audio`. You learn to play a tone or a sound file, to change its volume, pitch and direction, and to play long music while the program runs. You also learn to test which sounds a program plays. The chapter ends with one complete game with sound."
date: 2026-12-23T12:00:00+01:00
lastmod: 2026-12-27T12:00:00+01:00
draft: true
weight: 230
tags: [compilers, programming-languages]
keywords: [audio, sound, music, tone, raylib, game, streaming]
---

In this chapter you learn to add sound to a program. The only thing you need is the line `import anti.audio;`. You can use the module together with `anti.graphics` from [chapter 22]({{% relref "22-graphics" %}}), but each of them also works without the other.

The module does its work with raylib, a C library for games, which is part of the Anti package for all six targets. The linker treats a program with sound in the same way as a program with a window. The linker is the tool that joins the parts of a program into one executable. On Linux, a program with sound therefore needs the OpenGL and X11 libraries of the system, even if it opens no window.

Each section opens with "In short", which tells what the feature is for, shows a small program and says what it costs. If you are learning, read those parts first. The parts after them contain every rule, how the library works and the exact cost.

| You want to | Section |
|---|---|
| hear a tone, or play a file | [Sounds](#sounds) |
| play a long piece of music while the program runs | [Music](#music) |
| check what a program plays, without hearing it | [Testing what you play](#testing-what-you-play) |
| read a whole game with sound | [A complete game with sound](#a-complete-game-with-sound) |

Three rules apply in the whole chapter.

- A function that plays a sound returns immediately. The sound continues while your program does other things.
- If a computer has no sound device, that is not an error. The program runs as usual, but you hear nothing.
- Only the main thread may create and play sounds. The main thread is the one that runs `main`. The compiler and the library do not check this. A sound from another thread is a data race, which is a mistake where two threads change the same memory at the same time.

## Sounds

### In short

A `Sound` is for a short effect, such as a step, a shot or a click. The whole sound is stored in memory, so it can start immediately. `audio.tone(hz, seconds)` makes a sound without a file. It calculates a sine wave, which you hear as a plain beep. `hz` is the frequency, the number of waves per second. A higher frequency gives a higher tone. The next program plays the note A for one second.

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

`set_volume(0.3)` makes the tone softer. A volume of 1.0 plays the sound as it is, and that is loud for a tone. Then `play` starts the sound and returns immediately.

When a program ends, all its sounds stop. This program therefore waits in a loop until `a.playing()` returns `false`. The last moment of the sound can still be missing, because `playing()` returns `false` slightly before you have heard the end.

You do not have to delete a sound. Its memory is freed when the program ends. Call `unload()` if you want to free it earlier.

For a piece that lasts minutes, use [music](#music) instead, because it needs less memory.

Cost: a sound needs 384,000 bytes for each second, if the device uses 48,000 samples per second. A sample is one number of the sound, as [How it works](#how-it-works) explains. `play` reserves no memory.

### Compared with Java, C and C++

The standard library of C has no functions for sound. With a library, a C program opens a device, chooses a format, and fills buffers in a function that the library calls. Java has `javax.sound.sampled`. Its `Clip` plays a file that was read into memory before.

### All the rules

These functions make a sound.

| Function | What it returns |
|---|---|
| `audio.tone(hz, seconds)` | a sine wave that is as loud as possible. It lasts at most ten minutes. A tone of zero seconds is silent |
| `audio.load(path)` | the sound in a WAV, OGG, MP3 or QOA file. It can fail |

These are the functions of a sound.

| Function | What it does |
|---|---|
| `play()` | plays the sound from its start |
| `stop()` | stops the sound |
| `playing()` | returns whether the sound is playing. It returns `false` as soon as the last samples were given to the system, which is a moment before you hear them |
| `set_volume(v)` | sets the volume. 1.0 is the sound as it is, 0.0 is silence, and 100.0 is the maximum |
| `set_pitch(p)` | sets how high the sound is. 1.0 is the sound as it is. 2.0 is an octave higher, and the sound then takes half the time |
| `set_pan(p)` | sets the direction, from -1.0 for the left speaker to 1.0 for the right speaker |
| `unload()` | frees the memory of the sound |

The volume, the pitch and the pan stay as you set them until you set them again. If the sound is playing at that moment, you hear the change immediately. If you pass infinity or "not a number", nothing changes. The same is true for a pitch of 0.0 or less.

The next module plays a tune. The notes of the tune are counted in half tones. A half tone is the distance from one key of a piano to the next one, and twelve half tones double the frequency. The note 0 is the A of 440 Hz.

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

`hz_of` calculates the frequency of a note. `play_tune` makes a tone for each note, plays it, waits until it is over and frees it. The second test prints three frequencies. The last one belongs to a note of twelve half tones, and it is twice the first one.

Under `anti test` every sound is silent and is over immediately, so the test takes no time. The first test uses `audio.recorded()` to see how many sounds were played. [Testing what you play](#testing-what-you-play) describes that function.

A sound file can be missing, so `load` can fail. A game does not have to stop when one effect is missing. The next function prints a message in that case, and returns a tone of zero seconds instead. Such a sound can be used like any other, but you never hear it.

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

A relative path starts at the directory from which the program was started. [Images]({{% relref "22-graphics#images" %}}) in chapter 22 shows how to find a file that is next to the executable.

If your program has a window, you play sounds in the loop over the frames. In the next program, a ball moves between two sides and makes a short sound each time it bounces.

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

The sound is created once, before the loop. In the loop, the program only calls `ping.play()`.

Here the ball moves by `frame_time`, because it does not matter where exactly it turns. A game with rules should use [fixed steps]({{% relref "22-graphics#movement-at-the-same-speed-on-every-computer" %}}), as the game at the end of this chapter does.

### One effect that overlaps itself

If you call `play` on a sound that is still playing, it starts again from the beginning. You do not hear the rest of the first play. That is a problem for a game in which the player fires three shots in a second, because you want to hear all three.

The solution is to make the same sound more than once, and to use the copies in turn. The next module makes four. The expression `[Sound { }; VOICES]` makes an array of `VOICES` empty sounds, and the loop in `shot` then replaces them with real ones.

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

`next` is the index of the sound that the next `play` will use. After the last sound it goes back to 0. The test plays five times and checks that the fifth play uses the first sound again.

Four sounds from one file need four times the memory. Make as many as you want to hear at the same time.

### How it works

A sound is stored as a list of numbers, which are called samples. Each sample says how far the membrane of the speaker is pushed out or pulled in at one moment. A device uses 44,100 or 48,000 samples per second for each ear. The first sound or music of a program opens the device. When the program ends, the device is closed.

`load` reads the whole file and converts it to the format of the device: one 32-bit `f32` per sample for each ear. `tone` calculates the sine for 44,100 samples per second, and converts them in the same way.

When the device is open, the library runs a thread of its own next to your program. This thread is called the mixer. It finds the sounds that are playing, adds their samples and gives the sum to the system. `play` only sets the sound to its start and marks it as playing. That is why it returns immediately.

The three settings change what the mixer does.

- The volume is a number by which each sample is multiplied.
- The pitch decides how fast the thread goes through the samples.
- The pan changes the volume for each ear. At 0.0, the samples for each ear are multiplied by 0.69. At 1.0, the right ear gets its samples unchanged and the left ear gets nothing. So a stereo file loses the sound of its left half there.

The sum of all sounds cannot be larger than 1.0. Everything above that is cut off, which sounds harsh. For example, two tones with volume 1.0 and pan 0.0 together reach 1.38. So give each sound a lower volume, such as 0.3, so that other sounds can play at the same time.

A `Sound` is a handle, a number that refers to an entry in a table of the runtime. If you copy it, both copies refer to the same sound. When you change a setting through one copy, it also changes for the other. If you use a sound that was unloaded, the program stops. The message starts with `stale handle in`, followed by the name of the function. This happens in dev builds and in release builds. When the program ends, all other sounds are unloaded.

On a computer without a sound device, every sound is silent and `playing()` returns `false`. A loop that waits for the end of a sound therefore stops immediately. `load` still reads the file, and still fails if the file cannot be loaded.

`anti.raylib` gives you all functions for sound that raylib has. One of them sets the volume of all sounds at once, as the next function does. Call it only after you made the first sound or music, because the device must be open.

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

| What | Cost |
|---|---|
| The samples of a sound | 8 bytes per sample of the device, whatever the format of the file is. At 48,000 samples per second, a ping of 0.08 seconds is 30,720 bytes and a minute is 23 million bytes |
| A `Sound` | 16 bytes, because it is a handle |
| `load`, `tone` | need extra memory for the file or the first samples. They free it before they return |
| `play`, `stop`, `playing`, the settings | no memory is reserved on the heap. Each uses two locks: one for the table of handles and one for the mixer |
| A sound that is not playing | only its memory. The mixer skips it with one comparison |
| The executable | the sound part of raylib. `note` is 253,152 bytes in a release build for macos-arm64, measured with antic 0.3.0 |

A lock makes sure that only one thread at a time uses something. The mixer keeps its lock while it adds the sounds for one round. If you call `play` at that moment, it has to wait until the mixer is finished.

Which one to use: a `Sound` for something short, or something that must start immediately. Music for something long. A `tone` for a first version and for signals, because you do not have to ship a file with your program.

### What to watch out for

- If you call `play` on a sound that is playing, it starts again. If you want to hear the effect twice at the same time, you need two sounds.
- Create sounds before the loop. If you call `audio.tone` or `audio.load` inside the loop, you make a new sound in every frame. None of them is freed before the program ends.
- A tone stops when its time is over, even in the middle of a wave. You then hear a click. There is no click if `hz` times `seconds` is a whole number, such as 440.0 times 1.0, because the last wave is then complete.
- `load` recognizes the format from the ending of the file name, which must be all small letters or all capitals. A file without an ending does not load, and a file that ends in `.Wav` does not load either. FLAC is not supported.
- If the user pulls out the sound device, a loop that waits for `playing()` can run forever. Limit the time that such a loop waits.
- A higher pitch also makes a sound shorter. If you play a tune with one sound at different pitches, the notes have different lengths.

## Music

### In short

A long file would need a lot of memory if you loaded it as a `Sound`. `audio.music(path)` opens such a file and reads it in small parts while it plays. This is called streaming. When the music reaches its end, it starts again, until the program calls `stop`. The next program plays a file while a window is open. When you press the space bar, the music becomes silent in two seconds.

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

The loop over `frames()` also reads the next parts of the music, so the program does not have to do that. When the program ends, the music and its file are closed. Call `unload()` to close them earlier.

The function `faded` only calculates the volume. It uses no file and no window, so the test can call it directly. The output shows how the volume goes from 0.60 to 0.00 in two seconds.

Cost: the memory for the buffers of the stream. It does not depend on the length of the file. An MP3 of ten minutes needs as much memory as one of ten seconds.

### Compared with Java, C and C++

In Java, a `Clip` keeps the whole file in memory. For streaming you use a `SourceDataLine` and fill it yourself. SDL_mixer in C has two types, `Mix_Chunk` for short sounds and `Mix_Music` for long ones. `anti.audio` also has two.

### All the rules

`audio.music(path)` opens a WAV, OGG, MP3, QOA, XM or MOD file. It fails if the file cannot be loaded. It also fails for a WAV file whose samples are not 16, 24 or 32 bits. Samples of 24 bits are converted to 16 bits.

| Function of music | What it does |
|---|---|
| `play()` | plays the music, and starts again at its end |
| `stop()` | stops the music and goes back to its start |
| `pause()`, `resume()` | stops the music where it is, and continues from there |
| `set_volume(v)` | sets the volume. 1.0 is the music as it is, 0.0 is silence, and 100.0 is the maximum. Infinity and "not a number" change nothing |
| `playing()` | returns whether the music is playing. It returns `false` for paused music |
| `unload()` | closes the file and frees the memory |

You cannot set the pitch or the pan of music. More than one piece can play at the same time. You need that, for example, to let one piece become softer while the next one becomes louder.

The loop over `frames()` reads the next parts of the music for you. If your program has no window, you must call `audio.update()` yourself. Call it many times per second, at least every twentieth of a second.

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

A stream has a buffer, a block of memory in which the next samples wait. The buffer has two halves. The mixer plays one half while the other half waits. `update` checks each piece of music that is playing. If a half has been played, `update` reads the next part of the file, unpacks it and writes it into that half. This work is done on the thread of your program.

If your program calls `update` too late, the mixer comes to a half that was not filled. The music is then silent. At the next `update` it continues from the place where it stopped.

`music` fills the buffer once before it returns. In doing so, it already reserves all memory that later updates need. That is why `play` and `update` reserve no memory. Some MP3 files do not say how long they are. `music` then reads the whole file once to count the samples. This can take time, so open music before the loop.

### What it costs

| What | Cost |
|---|---|
| The buffer of a stream | two halves of 12,800 samples each, on a device with 48,000 samples per second. In stereo this is 102,400 bytes for an OGG, a MOD or a WAV of 16 bits. It is 204,800 bytes for an MP3, a QOA, an XM and a WAV of 32 bits, because their samples are 32-bit floats |
| The file | is read in parts. An XM or a MOD contains notes and short samples, and is read completely |
| Unpacking | a buffer of one half, which all music shares, and the memory that the decoder needs. The decoder is the code that unpacks one format |
| `audio.update()` | goes through all loaded music, and locks the mixer once for each piece that was started. No memory is reserved on the heap |
| A frame in which a half was played | reads and unpacks the next part on the main thread. During this time it keeps the lock of the mixer. So a slow disk can interrupt all sounds, including those that are not music |
| `Music` | 16 bytes, because it is a handle |

Which one to use: music for everything that is longer than a few seconds. Use a sound if it must start many times, because a sound does not have to be read again.

### What to watch out for

- If the music stutters, `update` is called too late. One possible cause is a frame that loads a file.
- `break` leaves the loop over the frames. After that, nothing reads the next parts of the music. Call `stop`, or continue to call `audio.update()`.
- When the user minimizes the window, the music becomes silent, because the loop over `frames()` waits during that time. It continues when the window is back.
- `resume` after `stop` does nothing. Use `play` to start the music again.

## Testing what you play

### In short

You can test which sounds a program plays, without hearing them. Under `anti test` no sound device is opened. `audio.recorded()` returns a list of the sounds that the test played. Each entry contains the sound and its volume, pitch and pan. The next module plays the sound of a step from the side of the window where somebody walks.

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

`step_at` converts a position to a pan. The position `x` is 0.5 in the middle of the window, which gives the pan 0.0. At the right edge `x` is 1.0, which gives the pan 1.0. The test plays a step at both places and checks the two values in the list.

Cost: in a program outside `anti test`, each `play` asks the runtime once whether a test is running.

### Compared with Java, C and C++

In most languages, a test of sound needs a sound device. Otherwise you have to write a replacement for the sound library, which the program then uses in the test. In Anti the library contains that replacement.

### All the rules

`audio.recorded()` returns a `[]audio.Play`, in the order in which the sounds were played. The list is empty at the start of each test.

| Field of a `Play` | What it contains |
|---|---|
| `sound` | the sound. With `==` you can check whether two of them are the same sound |
| `volume`, `pitch`, `pan` | the settings of the sound at the moment when it was played |

- A silent sound never plays. In a test, `playing()` therefore returns `false`, and a loop that waits for it ends immediately.
- `load` and `music` still read their file, so a test fails if a file is missing. This is different from `Texture.load` in chapter 22, which reads no file in a test.
- Music does not appear in the list. If you want to test a rule about music, put it in a function, such as `faded` above, and test that function.

### How it works

`anti test` tells the runtime which test is running. `tone` and `load` ask the runtime about this, and during a test they make a sound without samples. `play` then writes one entry into an array.

### What it costs

| What | Cost |
|---|---|
| A `Play` | 32 bytes |
| The list | one array with room for 65,536 plays. It is reserved when the test run makes its first sound or music |
| A play when the array is full | is not stored |

### What to watch out for

- An entry contains the settings at the moment of `play`. If you call `set_volume` after that, the entry does not change.
- You can compare a volume that you set as `0.3` with the literal `0.3`. A calculated number can differ from the expected one in its last bit. So check whether it is within a range, as the test of `bricks` below does for the pan.

## A complete game with sound

### In short

The game is called Bricks. A ball breaks the bricks of a wall. The player moves a paddle at the bottom with the arrow keys, and the paddle sends the ball back up.

- The space bar starts the ball.
- Each row of bricks has its own note. You hear a brick from the side where it was in the wall.
- The game ends when all bricks are gone, or when the player has lost three balls.
- Enter starts a new game.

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

- `step` contains the rules of the game. It draws nothing and plays nothing. It returns a `Heard`, which says what happened in the step, and `play` turns that into sound. You can therefore test the rules without sound, and the sounds without a window.
- `row` in `Heard` is an `?int`, an optional value from [chapter 7]({{% relref "07-optionals" %}}). In most steps the ball hits no brick, and then `row` is `none`. In `play`, `if let` only runs its block when there is a row.
- `[true; BRICKS]` makes an array of `BRICKS` elements that are all `true`. So at the start every brick is still in the wall.
- `sounds` makes all seven sounds before the loop. The loop only plays them.
- The direction of the ball depends on the place where it hits the paddle, so the player can aim. `bounce` calculates an angle from that place.
- `step` breaks at most one brick, so there is at most one brick sound per step.
- `before` is the position of the ball before the step. If the ball was beside the brick at that moment, it hit the side of the brick, and it turns left or right. In every other case it turns up or down.
- After a hit, the ball goes back to `before`. It therefore never starts a step inside a brick. In a corner between bricks, it breaks one brick in each of two steps and leaves the way it came.
- `launch` remembers that the space bar was pressed until a step has used it. [Keys and mouse]({{% relref "22-graphics#keys-and-mouse" %}}) explains why this is needed.
- One test plays a whole game. It moves the paddle under the ball, step by step, until all bricks are gone. If the ball could not reach some brick, this test would find it, and a test of a single step would not.

Cost: the seven sounds last 0.95 seconds together. That is 364,800 bytes on a device with 48,000 samples per second. The game itself is a struct and reserves no memory on the heap. A new game is stored in the same variable. A frame reserves no memory.

### What you can change

You can try these changes yourself. Each of them is small.

- Play a file instead of a tone, with the function `effect` from [Sounds](#sounds).
- Add music with `audio.music`, and lower its volume while the ball waits.
- Build a new wall when all bricks are gone, and make `BALL_SPEED` larger with each wall.
- When a brick breaks, show the sparks from [A frame]({{% relref "22-graphics#a-frame" %}}).
- Move the paddle with the mouse. The position of the paddle is then `w.mouse().x - PADDLE.x / 2.0`.
