# Walker

A figure that walks past trees, clouds and hills with the arrow keys.

```bash
anti run      # open the window
anti test     # run the tests, without a window
```

The five pictures of the figure are in `walker.png`, next to each other. The file has a
palette, and index 0 is the transparent background. The outline has the same black as the
background, but another index, so it stays visible. The figure only looks to the right in
the file. The program mirrors it when it walks to the left.

The figure walks across the window. When it reaches a side and goes on, it stays there and
the scenery scrolls. When it turns around, the scenery stands still until the figure has
crossed the window. The function `step` does this.

The scenery is in `scenery.png`. It scrolls in layers. The clouds and the hills move
slowly, and the trees at the back move faster. The trees at the front move as fast as the
figure walks. This makes some things look far away. The pictures of each layer repeat, so the scenery never
ends.

Start the program in this directory, because it looks for the two image files there.
