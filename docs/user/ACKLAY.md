# Acklay Creatures

`IsAcklay = 1` is the stock switch for a creature: a unit whose body is its own model rather than the human soldier's capsules. Along with that body it brings a set of fixed behaviours built for the Geonosis Acklay. BF2GameExt adds soldier ODF properties that turn those behaviours off one at a time and replace the Acklay's fixed numbers, so a new creature can use its own size, feet and sounds.

Every property on this page applies only to a class with `IsAcklay = 1` and is inherited through `ClassParent`. Without the extension they are ignored and the unit behaves as a stock `IsAcklay` unit.

## Properties

| Property | Value | Description | Since |
|----------|-------|-------------|-------|
| `AcklayBuffImmune` | `0` | The unit takes offense, defense and health buffs and the damage-over-time debuff. Stock (`1`) ignores them. A hero stays immune either way. | 1.2.0 |
| `AcklayNoRoll` | `0` | The unit can roll, given the animation. Stock (`1`) ignores roll input. | 1.2.0 |
| `AcklayPushImmune` | `0` | The unit is pushed by explosions and other knockback. Stock (`1`) ignores all pushes. | 1.2.0 |
| `AcklayTerrainTilt` | `0` | The unit stays upright on slopes. Stock (`1`) leans the unit to follow the ground under it. | 1.2.0 |
| `AcklayFootsteps` | `0` | The unit makes no foot-plant sounds or water splashes. | 1.2.0 |
| `AcklayCollisionRadius` | number | Radius of the check sphere; stock is 3 m. See [The check sphere](#the-check-sphere). | 1.2.0 |
| `AcklayCollisionOffset` | `x y z` | Moves the centre of that sphere, in the unit's own frame (x right, y up, z forward), from its stock place at the unit's feet. A single number is a height. | 1.2.0 |
| `AcklayStopDistance` | float (m) | How close an AI unit walks in to its target in melee before it holds. Stock is 1.5 times the check-sphere radius. See [Melee approach](#melee-approach). | 1.2.0 |
| `AcklayFootBone` | bone name | A bone whose plants play a footstep. Repeat it for up to 6 feet; the first one in a class replaces the parent's list. See [Footsteps](#footsteps). | 1.2.0 |
| `AcklayFootstepSound0` to `5` | sound name | The sound for that foot, counted in `AcklayFootBone` order from 0. | 1.2.0 |
| `AcklayFootHeight` | number | How high a foot bone sits above the unit's origin when that foot is on the ground; stock is 2.5. | 1.2.0 |
| `AcklayFootLiftHeight` | number | How far above `AcklayFootHeight` a foot must rise before its next plant counts; stock is 0.1. | 1.2.0 |

## The body

An ordinary soldier collides with fixed capsules the engine builds for every human. An `IsAcklay` unit keeps the collision primitives of its own `GeometryName` model instead. These are the model's `p_` objects; the ones parented to bones move with the animation. That is the whole of the "mesh body": there is no separate collision file and nothing Acklay-specific to name. The usual body properties (`HitLocation`, `SoldierCollision`, `OrdnanceCollision`, `TerrainCollision`, `TargetableCollision`) apply to these primitives. The inherited 3× hit location from `com_inf_default` lands on primitive 0, so put the head first.

These parts of `IsAcklay` come with the body and can't be switched off:

- every body primitive can act as a foot on the ground;
- crouching or going prone never swaps it onto the human capsules;
- the AI treats it as fauna: it ignores grenades, never goes for pickups or follows walls, and never jump-attacks in melee.

Each live `IsAcklay` unit takes an entry in the `AcklayData` memory pool, so a mission with more than the default needs `SetMemoryPoolSize("AcklayData", n)`, as the stock Felucia script does.

## The check sphere

Before the game tests a unit's collision shapes, it checks a sphere and a box around the unit and skips anything outside them. A shape outside the sphere never collides, so a creature bigger than the Acklay, whose limbs reach past 3 m from its feet, can't be hit there.

`AcklayCollisionRadius` sets the radius and `AcklayCollisionOffset` moves the centre, for example up to the middle of a tall body. Neither changes the shapes themselves or how much damage a hit does. Pick the smallest sphere that covers the unit's shapes in every pose: every extra metre lets more nearby objects through to the slower per-shape tests.

```
IsAcklay              = 1
AcklayCollisionRadius = 6.0
AcklayCollisionOffset = 3.0     // 3 m up the unit's own up axis
```

Some gameplay code also reads the radius as "how big this unit is": mines trigger from further away, the unit can board vehicles from further away, and a few AI checks (holding fire past a friend, standing at a command post) treat it as wider. For a creature that really is this big that is usually what you want; it can't be turned off separately.

## Melee approach

An AI soldier in melee decides two things separately:

- **When to swing:** once its target is within the weapon's `MaxRange`, measured from its eye to the target. This is the same for every soldier.
- **How close to walk in:** a normal soldier keeps walking straight at its target. An `IsAcklay` unit stops once its target is within the stop distance, measured between the two units' positions.

`AcklayStopDistance` sets that distance directly, so a larger `AcklayCollisionRadius` no longer holds the unit further out. Keep it inside the swing: the target must still be within `MaxRange` of the eye, which on a tall creature is several metres up. If the AI stands and never swings, lower `AcklayStopDistance` or raise the weapon's `MaxRange`. `0` makes it walk right up to the target.

```
IsAcklay              = 1
AcklayCollisionRadius = 3.75   // would hold at 5.6 m on its own
AcklayStopDistance    = 3.0
```

## Footsteps

An `IsAcklay` unit plays a footstep each time one of its foot bones comes down: when the bone, in the model's own space, drops below `AcklayFootHeight` after rising more than `AcklayFootLiftHeight` above it. Walking through water adds the class's `WakeWaterSplashEffect`, with the depth that counts also taken from `AcklayFootHeight`.

The foot must also be moving when it crosses those heights: faster than 0.3 m/s up or down. A foot that eases to a stop just as it lands may plant without a sound. In stock BF2 that speed grew with the frame rate, so footsteps went quiet at high frame rates; with BF2GameExt it is the same at any frame rate, for every `IsAcklay` unit including the stock Acklay.

Each foot is tested against the one `AcklayFootHeight`, so the foot bones should sit at the same height when planted. A bone that rests higher on one side than the other never drops below the height and stays silent.

Footsteps are only tested while the unit is drawn at full detail, so a distant unit is silent, and never while the unit is seen in first person.

The stock feet are the Acklay's six claws, `bone_l_finger1` to `3` and `bone_r_finger1` to `3`.

```
IsAcklay             = 1
AcklayFootBone       = "bone_l_foot"
AcklayFootBone       = "bone_r_foot"
AcklayFootstepSound0 = "rcr_step_left"
AcklayFootstepSound1 = "rcr_step_right"
AcklayFootHeight     = 0.2
```

- A foot with no `AcklayFootstepSound` uses the stock sounds, alternating by position: even positions `acklaystepleft`, odd ones `acklaystepright`.
- A bone the model doesn't have is skipped. If none of them is found the unit is silent.

Footsteps are local to each machine; everything else is decided by the host. See [Multiplayer](MULTIPLAYER.md).
