# Pythagoras tree

A tree of squares that sways in the wind, drawn with `anti.graphics`. Each square carries
two smaller squares on its top edge. Each of those carries two again, level after level.

```bash
anti run      # open the window
anti test     # run the tests, without a window
```

Press F for a window that fills the screen, and Escape to stop.

| File | Contents |
|---|---|
| `src/tree/main.anti` | Opens the window and runs the loop |
| `src/tree/geometry.anti` | Calculates the squares, their movement and their colours |
| `src/tree/scene.anti` | Draws one frame |
| `src/tree/tuning.anti` | Every number you can change: the levels, the angles, the colours |
