---
title: "Audio"
description: "Tones, sounds from files, volume, pitch and pan, and music that streams, with anti.audio."
summary: "`anti.audio`: a tone from a sine wave, sounds from files, volume, pitch and pan, music that streams from its file, and tests of what a program plays."
date: 2026-12-23T12:00:00+01:00
lastmod: 2026-12-23T12:00:00+01:00
draft: true
weight: 230
tags: [compilers, programming-languages]
keywords: [audio, sound, music, tone, raylib]
---

`import anti.audio;` is all a program needs to make a sound, as `anti.graphics` of [chapter 22]({{% relref "22-graphics" %}}) is for a drawing. The two work together and each works alone.

## Sounds

### What you know

C has no sound in its library, and a program opens a device, chooses a format and fills buffers in a callback. Java has `javax.sound.sampled`, whose `Clip` plays a file that was read before.

### The feature

This program plays the note A for a second.

```anti built
//! name: note
import anti.audio;
import anti.time;

fn main() -> int
{
	let a = audio.tone(440.0, 1.0);
	a.play();
	while a.playing() do {
		time.sleep(time.Duration.milliseconds(10));
	}
	return 0;
}
```

`audio.tone(hz, seconds)` makes a sound from a sine wave, with no file. `play` starts it and returns at once, so the program waits for its end. A program that ends stops every sound.

`audio.load(path)` reads a sound from a WAV, OGG, MP3 or QOA file. It may fail, as every function that reads a file.

| Function of a sound | Does |
|---|---|
| `play()` | plays it from its start |
| `stop()` | stops it |
| `playing()` | gives whether it plays |
| `set_volume(v)` | 1.0 is the sound as it is, and 0.0 is silence |
| `set_pitch(p)` | 2.0 is an octave higher, in half the time |
| `set_pan(p)` | from -1.0 at the left to 1.0 at the right |
| `unload()` | gives its memory back |

Under `anti test` every sound is silent and no device opens. `audio.recorded()` gives the plays of the running test, each with its sound, volume, pitch and pan. The next module plays a step sound from the side on which something moves.

```anti tested
//! name: steps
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
ok steps.a_step_at_the_right_edge_is_heard_at_the_right
anti test: 1 tests in 1 modules, 0 modules failed
```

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

## Music

### The feature

`audio.music(path)` opens a long file and reads it in parts while it plays. It takes the formats of a sound, and XM and MOD as well. At its end it begins again, until the program calls `stop`. Music has `play`, `stop`, `set_volume`, `playing` and `unload` as a sound has, with `pause` and `resume`.

The loop over `frames()` keeps the music filled. A program without a window calls `audio.update()` many times a second.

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

## How it works

`anti.audio` is a module of Anti over the sound part of raylib. The device opens at the first sound or music, and a thread of the library mixes what plays. A `Sound` and a `Music` are handles: a copy names the same one, and a call on one that was unloaded ends the program.

A machine without a device is no failure. Every sound is silent there, and `playing()` gives `false`, so a loop that waits for the end of a sound ends.

## What it costs

| Cost | Count |
|---|---|
| A sound | its samples in memory, uncompressed. |
| Music | the buffers of the stream, whatever the length of the file |
| `play`, `update` | no heap allocation |

A short effect that plays often is a sound. A long piece that plays once at a time is music.

## Pitfalls

- `play` on a sound that plays starts it again. Two overlapping plays of one effect need two sounds.
- Music that stutters is music whose `update` comes too late. A frame that loads a file is one cause.
- Load a sound before the loop. `audio.tone` and `audio.load` in the loop make a new sound at every frame, and none of them is given back before the program ends.
