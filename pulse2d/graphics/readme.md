# Physics Engine

Pulse2D uses [Mote](https://github.com/jahan-addison/mote), my tiny 2D physics engine for microcontrollers, derived from [box2d-lite](https://github.com/erincatto/box2d-lite). Its [README](https://github.com/jahan-addison/mote#readme) covers the world, joints, and the solver.

Most games only need the [Core API](https://github.com/jahan-addison/pulse2d/blob/master/api.md), which creates the world and steps it with `my_game.tick()`.

## Limits

The world's storage is allocated at compile time. Its limits are in `pulse2d/config.h`:

- `MAX_PHYSICS_BODIES` (64) - bodies per world
- `MAX_PHYSICS_JOINTS` (32) - joints per world
- `MAX_ARBITER_PAIRS` (64) - pairs of bodies in contact at once

---

## Bodies

A `pulse2d_body` is a solid rectangle, with the full width and height of the box in `width`:

```
width = { 1.0, 1.0 }      width = { 4.0, 0.5 }
+----------+               +------------------+
|          |               |                  |
|  1 x 1   |               |    4 x 0.5       |
|          |               +------------------+
+----------+
```

Create one with a `Body_Descriptor`:

```cpp
my_game
    .set_static_body("floor", {
        .position = { 0.0f, -4.0f },
        .width    = { 5.0f, 0.5f }
    })
    .set_dynamic_body("box", {
        .position = { 0.0f, 3.0f },
        .width    = { 1.0f, 1.0f },
        .mass     = 2.0f
    });
```

Here, the `floor` is immovable, and the `box` responds to gravity and collisions.

To change a body later, use its setters:

```cpp
pulse2d_body& box = my_game.get_body("box");

box.set_width({ 2.0f, 1.0f })
    .set_velocity({ 3.0f, 0.0f });
```

To push a body, use `add_force`. Forces are cleared at the end of each tick, so for a continuous push, like a thruster, call it every frame:

```cpp
box.add_force({ 5.0f, 0.0f });
```

---

## Sensors

A sensor is a non-solid body that detects overlaps. Other bodies pass through it freely:

```cpp
my_game.set_static_body("pickup_zone", {
    .position  = { 2.0f, 0.0f },
    .width     = { 1.0f, 1.0f },
    .is_sensor = true
});
```

Use `on_collision_with` to respond to an overlap:

```cpp
my_game.on_collision_with("pickup_zone", [&](pulse2d_body*) {
    if (!item_collected) {
        item_collected = true;
        score += 50;
    }
});
```

Sensors are useful anywhere you need a trigger with no physics effect:

- **Pickup zones** - coins, health packs, and powerups the player walks through
- **Damage zones** - lava floors, spike pits, and enemy auras
- **Level triggers** - an invisible boundary the player crosses
- **Detection** - the range where an enemy notices the player
