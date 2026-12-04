# com.example.bodies

The functions and the constants of the body of a struct and of an enum.

## Vec2

```anti
pub struct Vec2
```

A vector of two floats.

- `x: f32`
  The horizontal part.
- `y: f32`
  The vertical part.

- `pub const MOST: f32 = 1.0e+02`
  The longest a vector may be.
- `pub fn length2(self) -> f32`
  The square of the length.
- `pub fn unit() -> Vec2`
  The vector of length one along `x`.

## Speed

```anti
pub enum Speed: c_int
```

A speed.

- `Slow = 0`
  Below the limit.
- `Fast = 1`
  At the limit.

- `pub const COUNT: int = 2`
  The number of speeds.
- `pub fn rank(self) -> int`
  The rank of the speed, 1 or 2.

