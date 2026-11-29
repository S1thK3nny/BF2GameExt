# ODF Properties

Properties added by BF2GameExt, on top of the stock ones. The game ignores properties it does not recognise, so an ODF using these still loads and plays without the extension installed. The property simply does nothing.

For which builds each one works on, see the [compatibility table](../../README.md#compatibility).

## GameExt-Only Values

*New in 1.1.0.*

One ODF, two sets of values: the normal line is what a stock game sees, and a second line ending in `@GameExt` is what the extension uses instead. Nothing else changes, and the ODF still loads and plays normally without the extension installed.

```
WeaponName         = "all_weap_inf_rifle"
WeaponName@GameExt = "all_weap_inf_bowcaster"
```

A stock game gives the unit the rifle. With BF2GameExt installed it gets the bowcaster. This works for any property, stock or added by the extension, so a mod no longer needs a duplicate unit, a second side, or a Lua `SetClassProperty` call just to change one value.

**Put the `@GameExt` line directly under the line it replaces.** It has to be in the same ODF, within about a dozen properties of the plain version, and the plain version has to actually be there. Inheriting the plain value from a `ClassParent` is not enough: write it out in the child as well.

Anything the property references is packed into the level automatically, exactly as if you had written the plain line, so there is nothing extra to add to a `.req`.

Sections work the way you would expect, since the override lands wherever you wrote it:

```
WEAPONSECTION      = 1
WeaponName         = "all_weap_inf_rifle"
WeaponName@GameExt = "all_weap_inf_bowcaster"
WeaponAmmo         = 6
```

Only slot 1 changes. The other slots are untouched, and no extra weapon is added.

**What it cannot do.** `ClassLabel` is decided before any property is read, so `ClassLabel@GameExt` does nothing: a GameExt-only class still needs its own ODF. Pointing an `@GameExt` line at such an ODF does not keep it away from a stock game either: the ODF is packed into the level all the same, and a game without the extension crashes loading it (see [Class Labels](classlabels/README.md)). `[InstanceProperties]` and world layer overrides are also not covered.

## New Class Labels

Whole new `ClassLabel` values, each with its own properties, are listed in **[Class Labels](classlabels/README.md)**, one page per label.

| ClassLabel | Description | Since |
|------------|-------------|-------|
| [`dualcannon`](classlabels/dualcannon.md) | A `cannon` with a second gun in the other hand, firing from each in turn. | 1.1.0 |

## Soldier Classes

Set on the concrete soldier class.

| Property | Value | Description | Since |
|----------|-------|-------------|-------|
| `FirstPersonAnimationBank` | bank name | Gives the class its own first person animation bank instead of the one global set every soldier shares. Partial banks are fine: any animation the bank does not have falls back to the default (`humanfp` / `droidekafp`), so a bank holding only a reload is valid. | 1.0.0 |
| `OverrideTexture3` | texture name | A third runtime texture override slot, on top of the stock `OverrideTexture` and `OverrideTexture2`. | 1.0.0 |
| `OverrideTexture4` | texture name | Fourth slot. | 1.0.0 |
| `OverrideTexture5` | texture name | Fifth slot. | 1.0.0 |
| `DisableProne` | `1` | The unit can never go prone, for the AI as well as the player. A double-tap of crouch just stands the soldier up again, and AI sent to a prone spot crouches there instead. | 1.1.0 |
| `DisableCrouch` | `1` | The unit can never crouch, for the AI as well as the player. The crouch key goes straight to prone instead, and pressing it again stands back up. With `DisableProne` also set, the crouch key does nothing. | 1.1.0 |
| `UseDirectionalRolls` | `1` | A roll to the side plays `diveleft` or `diveright` instead of a forward dive turned sideways, and follows the roll's real direction through turns as a forward roll does. The side is picked the way the stock `UseDirectionalJumps` picks a side jump: moving faster than 2 m/s, with more of the move sideways than forward. A side whose dive the bank lacks rolls as stock. Inherited through `ClassParent`. Names in [Animation Naming Conventions](#animation-naming-conventions). | 1.2.0 |
| `UseDirectionalJets` | `1` | While jetting (a jet jump or a jet hover) the legs blend toward `jetpack_hover_forward`, `_backward`, `_left` and `_right` by the way the soldier moves, more the faster it goes: all the way at the unit's top jet speed that way, `MaxSpeed` (forward) or `MaxStrafeSpeed` (backward and sideways) times its `ControlSpeed = "jet ..."` thrust or strafe, or the run speed alone where that factor is 0. The legs swing to a new way over a fraction of a second rather than snapping. A way without its animation keeps `jetpack_hover`. Lower body only. Inherited through `ClassParent`. Names in [Animation Naming Conventions](#animation-naming-conventions). | 1.2.0 |
| `AcklayBuffImmune` | `0` | An `IsAcklay` unit takes offense, defense and health buffs and the damage-over-time debuff like any other soldier. Stock (`1`) ignores them. A hero stays immune either way. See [Notes on IsAcklay](#notes-on-isacklay). | 1.2.0 |
| `AcklayNoRoll` | `0` | An `IsAcklay` unit can roll. Stock (`1`) ignores roll input. | 1.2.0 |
| `AcklayPushImmune` | `0` | An `IsAcklay` unit is pushed by explosions and other knockback. Stock (`1`) ignores all pushes. | 1.2.0 |
| `AcklayTerrainTilt` | `0` | An `IsAcklay` unit stays upright on slopes. Stock (`1`) leans the unit to follow the ground under it. | 1.2.0 |
| `AcklayFootsteps` | `0` | An `IsAcklay` unit makes no foot-plant sounds or water splashes. | 1.2.0 |
| `AcklayCollisionRadius` | number | Radius of the sphere the engine checks around an `IsAcklay` unit before it tests the unit's collision shapes; stock is 3 m. A shape outside it never collides. See [Notes on IsAcklay](#the-check-sphere). | 1.2.0 |
| `AcklayCollisionOffset` | `x y z` | Moves the centre of that sphere, in the unit's own frame (x right, y up, z forward), from its stock place at the unit's feet. A single number is a height. | 1.2.0 |
| `AcklayMeleeRadius` | float (m) | How close an AI unit closes in on its target in melee before it stops and holds, measured between the two units' positions. Stock is 1.5 times the check-sphere radius. `0` = never stops, like a normal soldier. See [Melee approach](#melee-approach). | 1.2.0 |
| `AcklayFootBone` | bone name | A bone whose plants play a footstep. Repeat it for up to 6 feet; the first one in a class replaces the parent's list. Stock is `bone_l_finger1` to `3` and `bone_r_finger1` to `3`. See [Footsteps](#footsteps). | 1.2.0 |
| `AcklayFootstepSound0` to `5` | sound name | The sound for that foot, counted in `AcklayFootBone` order from 0. | 1.2.0 |
| `AcklayFootHeight` | number | How high a foot bone sits above the unit's origin when that foot is on the ground; stock is 2.5. | 1.2.0 |
| `AcklayFootLiftHeight` | number | How far above `AcklayFootHeight` a foot must rise before its next plant counts; stock is 0.1. | 1.2.0 |

**Notes on the override texture slots.** The model needs a material named `override_texture3`, `override_texture4` or `override_texture5` for the matching slot to do anything, following the same naming the stock two slots use. `OverrideTexture` must also be set or none of the extra slots apply. They are read off the concrete class only and are not inherited through `ClassParent`.

### Notes on IsAcklay

`IsAcklay = 1` is the stock switch for a creature: a unit whose body is its own model rather than the human soldier's capsules. Every `Acklay` property above applies only to a class with `IsAcklay = 1` and is ignored on any other class. All of them are inherited through `ClassParent`, and all are Steam and GOG only.

**The body.** An ordinary soldier collides with fixed capsules the engine builds for every human. An `IsAcklay` unit keeps the collision primitives of its own `GeometryName` model instead. These are the model's `p_` objects; the ones parented to bones move with the animation. That is the whole of the "mesh body": there is no separate collision file and nothing Acklay-specific to name. The usual body properties (`HitLocation`, `SoldierCollision`, `OrdnanceCollision`, `TerrainCollision`, `TargetableCollision`) apply to these primitives. The inherited 3× hit location from `com_inf_default` lands on primitive 0, so put the head first.

These parts of `IsAcklay` come with the body and can't be switched off:

- every body primitive can act as a foot on the ground;
- crouching or going prone never swaps it onto the human capsules;
- the AI treats it as fauna: it ignores grenades, never goes for pickups or follows walls, and in melee stops a set distance from its target instead of jump-attacking (see [Melee approach](#melee-approach)).

The `AcklayData` memory pool must hold one entry per live `IsAcklay` unit.

**What can be switched off.** Each switch defaults to the stock `IsAcklay` behaviour and only turns it off:

| Property | Stock `IsAcklay` | With `0` |
|----------|------------------|----------|
| `AcklayBuffImmune` | ignores buffs and the damage debuff | takes them (heroes stay immune) |
| `AcklayNoRoll` | can't roll | rolls, given the animation |
| `AcklayPushImmune` | never pushed | explosions and knockback push it |
| `AcklayTerrainTilt` | leans to follow slopes | stays upright |
| `AcklayFootsteps` | foot-plant sounds and splashes | silent |

#### The check sphere

Before the game tests a unit's actual collision shapes, it checks a sphere and a box around the unit and skips anything outside them. For an `IsAcklay` unit that sphere is fixed at 3 m round its feet, with a box the same size. A shape outside it never collides: a creature bigger than the Acklay, whose limbs pass 3 m from its feet, can't be hit there.

`AcklayCollisionRadius` sets the radius and `AcklayCollisionOffset` moves the centre, for example up to the middle of a tall body. Neither changes the shapes themselves or how much damage a hit does. Pick the smallest sphere that covers the unit's shapes in every pose: every extra metre lets more nearby objects through to the slower per-shape tests.

```
IsAcklay              = 1
AcklayCollisionRadius = 6.0
AcklayCollisionOffset = 3.0     // 3 m up the unit's own up axis
```

The radius is also what some gameplay code treats as "how big this unit is", so these grow with it:

| What | Effect of a larger radius |
|------|---------------------------|
| Melee AI | An `IsAcklay` AI stops closing in at 1.5 times the radius, unless `AcklayMeleeRadius` sets that distance. |
| Mines | Trigger (and are suppressed by a friendly unit) from further away: the reach is the mine's radius plus the unit's. |
| Boarding vehicles | The unit can get into a vehicle from further away: the search reaches the radius plus 0.5 m. |
| AI holding fire | AI won't shoot when a friend's sphere is in the way, so a larger friend blocks a wider area. |
| AI at a command post | For a post with no capture region, AI counts as "at the post" within 10 m or the two units' radii plus 5 m, whichever is larger. |

For a creature that really is this big these are usually what you want. Apart from the melee distance, they can't be turned off separately.

#### Melee approach

An AI soldier in melee decides two things separately:

- **When to swing:** once its target is within the weapon's `MaxRange`, measured from its eye to the target. This is the same for every soldier.
- **How close to walk in:** a normal soldier keeps walking straight at its target, with random jump attacks. An `IsAcklay` unit never jumps and stops once its target is within 1.5 times its check-sphere radius, measured between the two units' positions.

`AcklayMeleeRadius` sets that stop distance directly, so a larger `AcklayCollisionRadius` no longer holds the unit further out. Keep it inside the swing: the target must still be within `MaxRange` of the eye, which on a tall creature is several metres up. If the AI stands and never swings, lower `AcklayMeleeRadius` or raise the weapon's `MaxRange`. `0` makes it walk right up to the target.

```
IsAcklay              = 1
AcklayCollisionRadius = 3.75   // would hold at 5.6 m on its own
AcklayMeleeRadius     = 3.0
```

#### Footsteps

An `IsAcklay` unit plays a footstep each time one of its foot bones comes down. The stock feet are the Acklay's six claws, `bone_l_finger1` to `3` and `bone_r_finger1` to `3`, with `acklaystepleft` and `acklaystepright`.

A foot counts as down when its bone, measured in the model's own space, drops below `AcklayFootHeight` (stock 2.5) after rising more than `AcklayFootLiftHeight` (stock 0.1) above it. The step plays at the bone with the unit's velocity, while the unit is on the ground and not seen in first person. Walking through water adds the class's `WakeWaterSplashEffect`; the depth that counts and the splash point also use `AcklayFootHeight`.

```
IsAcklay             = 1
AcklayFootBone       = "bone_l_foot"
AcklayFootBone       = "bone_r_foot"
AcklayFootstepSound0 = "rcr_step_left"
AcklayFootstepSound1 = "rcr_step_right"
AcklayFootHeight     = 0.2
```

- Up to 6 `AcklayFootBone` lines, in order; `AcklayFootstepSound0` belongs to the first.
- A foot with no `AcklayFootstepSound` uses the stock sounds, alternating by position: even positions `acklaystepleft`, odd ones `acklaystepright` (that is how the stock Acklay pairs its claws too).
- A bone the model doesn't have is skipped. If none of them is found the unit is silent.
- A class with no footstep properties sounds exactly as stock.

Footsteps are local to each machine. In multiplayer, buffs, pushes and damage are decided by the host; nothing new is sent over the network, so every player should load the same ODF. See [Multiplayer](MULTIPLAYER.md).

## Weapon Classes

| Property | Class | Value | Description | Since |
|----------|-------|-------|-------------|-------|
| `DisguiseModel` | `WeaponDisguise` | model name | Swaps the soldier to a specific model while disguised, instead of cloning the first enemy soldier the game finds. The model has to be loaded in memory. Set it to a single space (`" "`) to keep the soldier's own model and suppress the swap entirely. Leave it out for stock behaviour. | 1.0.0 |
| `HeldOrdnanceEffectBone` | `WeaponCannon` | bone name | Holds the projectile's `TrailEffect` at an animated soldier bone until release, then transfers it to the projectile. Inherits through `ClassParent`; set to `""` on a child to disable it. On by default, controlled by `[Fixes] HeldOrdnanceEffect`. | 1.1.0 |
| `AnimTexture1` | `WeaponMelee` | texture name | Second frame of an animated lightsaber blade. Set under the blade's `WeaponMelee` section. | 1.0.0 |
| `AnimTexture2` | `WeaponMelee` | texture name | Third frame. | 1.0.0 |
| `AnimTexture3` | `WeaponMelee` | texture name | Fourth frame. | 1.0.0 |

The blade's existing texture is frame one, so the three properties complete a four frame cycle. Ported from the Xbox version, where PC blades only ever used a single static texture.

```
[WeaponMelee]
AnimTexture1 = "blade_red_2"
AnimTexture2 = "blade_red_3"
AnimTexture3 = "blade_red_4"
```

**Held effects.** Set `HeldOrdnanceEffectBone` in the cannon weapon's `[Properties]` section. The weapon's `OrdnanceName` must point to a projectile with a `TrailEffect`, and the soldier's animation must contain the named bone. Spelling and case must match.

```
[Properties]
HeldOrdnanceEffectBone = "hp_bubble"
```

Any animated bone works. Leave the property out, or use a bone or projectile with no matching effect, and the weapon fires normally without a held effect. Cancelling fire or putting the weapon away removes it. If one shot creates several projectiles, the first takes the held effect and the rest create their normal trails. Launcher and grappling-hook classes do not use this property.

## Ordnance Classes

| Property | Class | Value | Description | Since |
|----------|-------|-------|-------------|-------|
| `CableTexture` | `OrdnanceGrapplingHook` | texture name | Re-skins the grappling hook's cable. Defaults to `com_bldg_minigun`. Modtools only. | 1.0.0 |

**One texture for the whole mod.** The cable texture is shared by every grappling hook rather than set per weapon, so with more than one grapple ODF loaded the last one parsed wins. The texture also has to be one the map already loads.

The engine's own `SoldierAnimation` property on the same class is worth knowing about here, since nothing else in the game reaches it: give it an animation name and the soldier plays that clip for the whole pull. Leave it out and the soldier keeps their normal pose.

## Vehicle Classes

| Property | Value | Description | Since |
|----------|-------|-------------|-------|
| `DisableBallMode` | `1` | Removes the droideka's roll outright, for the AI as well as the player, turning the chassis into a plain walking unit. The spawn screen follows suit and previews the unit standing and idling instead of curled into a ball. Set on a `walkerdroid` class. Off by default, and inherits through `ClassParent` like a stock property, so `DisableBallMode = 0` on a child restores the roll. | 1.0.0 |
| `EnableStrafe` | `1` | The strafe controls (left stick sideways, A and D) slide the flyer sideways instead of rolling it. `StrafeSpeed` sets the sideways speed at full input, `Acceleration` how quickly it gets there and stops again, and `StrafeRollAngle` how far the flyer leans while doing it. Coming out of reverse also takes as long as going into it, where a stock flyer takes several times longer to recover from reverse than to brake into it. AI pilots strafe as well, so an AI flyer whose class also sets `StrafeSpeed` strafes rather than rolls, except on maps with flyer paths, where AI flyers follow those as before. Set on a `flyer` class. Off by default. | 1.1.0 |
| `DamageEffectRequiresPilot` | `1` | The damage effect it is written under plays only while the vehicle has a driver, and stops when the driver gets out. Write it in the effect's block, after its `DamageStartPercent` line; other damage effects on the vehicle are unchanged. The effect's `DamageEffectSound` follows it. Health still decides as before, so an effect that starts at 50% health needs both. A gunner or passenger alone does not count, and a vehicle that drives itself (`PilotType = "self"`) always counts as driven. Set on a hover, walker or flyer class. Off by default, and inherited through `ClassParent` together with the effect. | 1.1.0 |

**Exhaust and thrust on ground vehicles.** A damage effect that starts at 100% health is the usual way to give a hover or walker a permanent effect, and it plays on a parked, empty vehicle too. `DamageEffectRequiresPilot` keeps it off until somebody is driving:

```
DamageStartPercent        = 100.0
DamageStopPercent         = 0.0
DamageEffect              = "car_exhaust"
DamageAttachPoint         = "hp_exhaust"
DamageEffectRequiresPilot = 1
```

## Building Classes

| Property | Value | Description | Since |
|----------|-------|-------------|-------|
| `AttachRemoveOnDeath` | `1` | Switches the light attached with the `AttachOdf` lines above it off when the building is destroyed, and back on when it respawns. Without it the light keeps shining over the wreck, as in the stock game. Put it after `AttachToHardPoint`; one line covers every hardpoint that light is attached to. Works in multiplayer. | 1.1.0 |

```
AttachOdf           = "com_light_red"
AttachToHardPoint   = "hp_light"
AttachRemoveOnDeath = 1
```

## Animation Naming Conventions

Not properties, but ODF-adjacent: these are picked up by name out of an animation bank, with nothing to declare anywhere.

| Animation | Where | Description | Since |
|-----------|-------|-------------|-------|
| `<bank>_rifle_sprint` | first person soldier bank | Played while sprinting, in place of the run animation being sped up. Also `<bank>_bazooka_sprint` and `<bank>_tool_sprint`. Entirely optional: if the animation is not in the bank, nothing changes. | 1.0.0 |
| `<bank>_<weapon>_diveleft`, `<bank>_<weapon>_diveright` | soldier animation bank | The side rolls of a unit with `UseDirectionalRolls`, named like its `diveforward`: whole-body `human_rifle_diveleft_full`, or `_upper` and `_lower` halves. Found like any soldier animation: the unit's bank and then its parent banks, for its weapon and then the weapon's parents (a pistol uses the tool's and then the rifle's). A side without one keeps the stock roll. Make them at least three quarters of `human_rifle_diveforward`'s length, where every roll ends, or they hold their last frame until then. | 1.2.0 |
| `<bank>_<weapon>_jetpack_hover_forward`, `_backward`, `_left`, `_right` | soldier animation bank | The jet poses of a unit with `UseDirectionalJets`, each the pose while moving that way (`_left`: moving left, legs trailing to the right): `human_rifle_jetpack_hover_forward`, or with `_lower` or `_full`. Only the lower body is used (`bone_root`, `bone_pelvis` and the legs), blended over `jetpack_hover`. They play in step with it, at the same point of its cycle, so one of another length is stretched or squeezed to it; a one-frame pose works too. Found like the side dives. At most 32 joints. A way without one keeps the hover. | 1.2.0 |
| `boost` | flyer animation bank | Played automatically while boosting, blending in and out. Frame 0 should be the normal flying pose and the last frame the full boost pose. The length of the animation sets how long the blend takes, so add frames to slow it down and remove frames to speed it up. | 1.0.0 |
