# anti.audio

The design of the module, by the rules `LIB-27` to `LIB-32` of
`docs/v2-spec.md`. Handles are designed in `docs/notes/handles.md`.

## Intent

A program plays sound with `import anti.audio;` and nothing else. The module
stays close to raylib: each function has the name of raylib's without the prefix.
A program that needs more of it imports `anti.raylib`.

- `audio.load(path)` is `LoadSound` and `audio.tone(hz, seconds)` makes a sound from
  a sine wave of full height at 44100 samples a second.
- `audio.music(path)` is `LoadMusicStream`. raylib reads WAV, OGG, MP3, QOA, XM and
  MOD, and begins the music again at its end.
- `audio.update()` is `UpdateMusicStream` for every `Music`. The loop of `frames()`
  calls it once per frame.
- `Sound` and `Music` are structs that hold a handle.

## The device

The first `tone`, `load` or `music` opens the device with `InitAudioDevice`. The
module holds a handle of its own on it, which is older than those of the sounds on
it. The runtime closes the newest handle first, so the end of the program closes the
device last. A device that the program opened through `anti.raylib` stays open.

Without a device `tone` gives a silent sound. `load` and `music` still read the file
and fail where it does not load. raylib writes a warning to its trace log for
the stream it cannot open then. The next sound tries the device again.

A silent sound never plays, so `playing()` is false and a loop that waits for its end
ends. The same holds after the program closed the device through `anti.raylib`.

## What raylib leaves to the module

- raylib reads through NULL for a sound file without an extension. `load` refuses it.
- raylib opens a WAV of 8 bits as music, never reads its samples and plays what the
  buffer held before. `music` fails for samples of other than 16, 24 or 32 bits.
- raylib turns the samples of a WAV of 24 bits into 16 and reports a stream of 16.
- raylib allocates at the first update of a stream that plays. `music` updates the
  stream once while it is paused, so `play()` and `update()` allocate nothing.
- raylib leaves a paused stream paused at a stop, and a later resume would start it.
  The module keeps its own mark for `pause`.
- raylib frees the decoder of every format but WAV. `unload` frees that one.
- raylib counts the bytes of a sound in 32 bits, so a tone lasts ten minutes at most.

## Threads

A program makes, plays and unloads sound on its main thread. K-1 lets no handle be
sent to a worker. A worker that ends the program closes the handles on its own
thread. The module then frees nothing, since the main thread may still play.

## Testing

Under `anti test` no device opens. `audio.recorded()` gives the plays of the test that
runs, each with its sound, volume, pitch and pan as raylib takes them. The runtime
numbers the tests in `anti_rt_test_is_running`, and a new number empties the record.
It has room for 65536 plays, and one past it is not kept. Music leaves no record.

No test of the suite makes a sound:

- `std_audio_recorder`, `std_audio_stale`, the tests of `sound.anti` and the matrix
  program of a library file run as under `anti test`. They refuse `dlopen` as well, so a
  mistake in that path would reach the null device and no speaker.
- `audio_bounce.anti` is the program of the specification and holds the first guard
  alone. It never plays in its test, since the ball is far from the edge.
- The others run on the null device of miniaudio, which plays nothing. miniaudio
  gets no library from its `dlopen`. It then finds no `CoreAudio` and falls back to the
  null device. The programs that play set the master volume to 0 as well, before the
  first play. raylib hands them the mix of every sound, which they measure. Each prints
  that its `dlopen` was called.
- `std_audio_no_device` refuses the thread of the null device too, so no device
  opens at all. An object of C, `tests/std/audio_no_device.c`, holds that
  `pthread_create`, since the runtime calls it and an `export fn` may not have its name.

The `dlopen` that refuses stands in an object of C as well, `tests/std/audio_no_library.c`.
Each of these programs calls `refused_libraries` of it, so none links without it. The
matrix gives the object to every program that imports `anti.audio` or `anti.graphics`.

A test that opens the device of the system is wrong.

`graphics_link_<target>` holds that a program calls every public function of both
modules. It compares names alone, so `play(` of `Sound` covers that of `Music`. Read by
hand, `audio_recorder.anti` calls each function of both types.

## Values

raylib mixes the volume it is given, so a volume that is no finite number would silence
every other sound. `set_volume`, `set_pitch` and `set_pan` leave the sound as it was for
one. The highest volume is 100.0. A tone whose `hz` is no finite number is silent.

raylib ignores a pitch that takes the sound past the highest rate of the device. The
record of `anti test` keeps such a pitch as the program set it.

`playing()` reads what raylib last mixed. Where the device goes away while a sound plays,
it may stay true for good. A loop that waits for the end of a sound needs a limit of its
own then.

## Cost

`Frames.next` of `anti.graphics` calls `update`. A release build of a
program that draws and plays nothing holds no stream code of raylib all the same, which
`graphics_link_<target>` checks.
