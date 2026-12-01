# Changelog

What changed in each release of BF2GameExt. Version numbers follow the rules in
`version.h`: a major release can break existing scripts, ODFs or INI files, a minor
release only adds, and a patch release only fixes.

Scripts can check the running version through `GameExt.version` or
`GameExt.TestVersion`.

## 1.1.0

### Added

- **`GameExt.TestVersion(major, minor, patch)`** - True when the running
  BF2GameExt is that version or newer, so a script can check for a feature in one
  line instead of comparing `GameExt.version` strings. See the
  [Lua API](docs/user/LUA_API.md#detection).
- **`GameExt.IsPatchActive(section, key)`** - True when that `BF2GameExt.ini`
  setting is on and actually running, so a mod can load content that needs a raised
  limit only for players who have it. A setting that could not be installed on the
  player's game version answers false. See the
  [Lua API](docs/user/LUA_API.md#detection).
- **`GetMissionName()`** - Returns the mission-script name the match was launched
  from, such as `"cor1l_con"`. Stock Lua exposed the world file but never the
  script, so a mission could not tell which map or mode it was running as without
  the name being hardcoded. See the
  [Lua API](docs/user/LUA_API.md#match-info).
- **`SetInstanceProperty(name, property, value)`** - Changes a world object's
  instance properties after the map has loaded. Works on vehicle spawners, which no
  stock Lua function could reach, so a script can now change which vehicle a
  spawner produces or how quickly it respawns. See the
  [Lua API](docs/user/LUA_API.md#world-objects).
- **`SetWorldKillBounds(horizontal, bottom, top, fallSpeed)`** - Moves the invisible
  box that kills soldiers more than 2500 units from the map centre, below -1000 or
  above 1000, or falling faster than 60 units a second, so a map is no longer stuck
  in that box whatever its size. Flyers destroyed below -5000, hovers, walkers,
  detpacks, deployed turrets and powerups below -500, ordnance below -2000 and shots
  vanishing outside ±5000 follow the new values too. `GetWorldKillBounds()` reads it back. See the
  [Lua API](docs/user/LUA_API.md#world-bounds).
- **`@GameExt` ODF suffix** - A property written as `Name@GameExt` replaces the
  plain `Name` line only when BF2GameExt is installed, so one ODF serves both stock
  and extended players. See [ODF Properties](docs/user/ODF_PROPERTIES.md).
- **`HeldOrdnanceEffectBone`** - A cannon weapon can show its projectile trail at a
  soldier bone while preparing to fire, then carry it into flight. INI:
  `[Fixes] HeldOrdnanceEffect`.
- **`ExtendedBladeBase`** - The visible lightsaber blade extends 8% behind its base
  instead of 4%, matching the Classic Collection. Combat reach is unchanged. INI:
  `[Lightsaber] ExtendedBladeBase`.
- A `Since` column in the Lua API and ODF property references, naming the version
  each entry first appeared in.
- **Command post strip** - `player1.commandPostN.icon`, `.color`, `.capture`,
  `.captureColor` and `.disable` for slots 1 to 16, plus `player1.commandPosts.count`,
  so a `.hud` can show every command post's owner and capture progress in a row.
  Slots follow `HUDIndex`; neutral posts use team 0's `SetTeamIcon`. Works on
  multiplayer clients; inert unless a `.hud` binds it.
  See [HUD authoring](docs/user/HUD.md#command-post-strip).
- **`FillFrom` for HUD bars** - A `BarBitmap` can keep its right end and grow or
  shrink at its left (`"Right"`), or fill vertically from its bottom or top (`"Bottom"`,
  `"Top"`), showing the same part of its texture the full bar shows there, so an
  upright icon fills without being rotated. `"Right"` keeps the bar flash; the vertical
  modes have none. Inert unless a `.hud` uses it.
  See [HUD authoring](docs/user/HUD.md#fillfrom).
- **Weapon icon textures** - `player1.weapon1.iconTexture` and
  `player1.weapon2.iconTexture` carry the stock `IconTexture` of the weapon in each
  slot, following the same weapon as the stock weapon events, with Disable twins.
  Inert unless a `.hud` binds them.
  See [HUD authoring](docs/user/HUD.md#weapon-icons).
- **Class, stance and vehicle health icons** - HUD events carrying the health icon of
  what the local player controls, taken from the class's stock `HealthTexture`:
  `player1.unit.healthTexture` follows the stance through `<name>_crouch`,
  `<name>_prone` and `<name>_ball` (prone falls back to crouch, then standing),
  `player1.unit.stance` carries the stance itself, and `player1.vehicle.healthTexture`
  carries the entered vehicle or turret's icon. The texture events have Disable twins.
  Published from the HUD update, so they work on multiplayer clients; inert unless a
  `.hud` binds them. Modtools, Steam and GOG.
  See [HUD authoring](docs/user/HUD.md#class-stance-and-vehicle-icons).
- **`TransformNumberMath`** - A HUD transform that adds, subtracts, multiplies,
  divides or takes the minimum or maximum of two events or constants, optionally
  clamped, and publishes the result as a new event, for values the stock transforms
  cannot make, such as missing health or a ticket lead. Inert unless a `.hud`
  declares one. See [HUD authoring](docs/user/HUD.md#transformnumbermath).
- **`EnableStrafe`** - Flyer ODF property that makes the strafe controls slide the
  flyer sideways at `StrafeSpeed` instead of rolling it, leaning by `StrafeRollAngle`,
  and lets it come out of reverse as quickly as it brakes into it.
  Off by default.
  See [ODF properties](docs/user/ODF_PROPERTIES.md#vehicle-classes).
- **`DamageEffectRequiresPilot`** - Vehicle ODF property for a damage effect that
  should only play while somebody is driving, such as exhaust or thrust on a hover.
  Written in the effect's `DamageStartPercent` block, it holds that effect and its
  sound off while the driver seat is empty. Off by default and inherited through
  `ClassParent`.
  See [ODF properties](docs/user/ODF_PROPERTIES.md#vehicle-classes).
- **`DisableProne` / `DisableCrouch`** - Soldier ODF properties that take prone or
  crouch away from a unit, for the AI as well as the player. Off by default and
  inherited through `ClassParent`.
  See [ODF properties](docs/user/ODF_PROPERTIES.md#soldier-classes).
- **`UseDirectionalRolls`** - A soldier ODF property for side rolls, built like the
  stock `UseDirectionalJumps`: a roll to the side plays `diveleft` or `diveright`
  instead of a forward dive turned sideways, and follows the roll's real direction
  through turns as a forward roll does. The side is picked by the jumps' own rule
  (2 m/s, the larger of forward and sideways), and the dives are found like any
  soldier animation, through the bank's parent banks and the weapon's parent weapons
  (`human_rifle_diveleft_full`); a side without one keeps the stock roll. Works with
  `ComboAnimIncrease` on or off. Animation only, for every soldier you see, and
  inherited through `ClassParent`.
  See [ODF properties](docs/user/ODF_PROPERTIES.md#soldier-classes).
- **`UseDirectionalJets`** - A soldier ODF property for jets that lean with the
  move: a jetting soldier's legs blend from `jetpack_hover` toward
  `jetpack_hover_forward`, `_backward`, `_left` and `_right` by the way it moves
  and how fast, all the way at the unit's top jet speed, which comes from its own
  `MaxSpeed`, `MaxStrafeSpeed` and `ControlSpeed` jet values. A change of
  direction swings the legs over rather than snapping them. The animations are
  found like the side rolls' (`human_rifle_jetpack_hover_forward`) and a way
  without one keeps the hover. Works with `ComboAnimIncrease` on or off. Lower
  body only, for every soldier you see, and inherited through `ClassParent`.
  See [ODF properties](docs/user/ODF_PROPERTIES.md#soldier-classes).
- **Acklay feature switches** - Soldier ODF properties that turn off, one at a time, what `IsAcklay = 1` brings beyond its body:
  - `AcklayBuffImmune`: immunity to buffs and the damage debuff.
  - `AcklayNoRoll`: no rolling.
  - `AcklayPushImmune`: no knockback.
  - `AcklayTerrainTilt`: leaning into slopes.
  - `AcklayFootsteps`: the footsteps.

  `AcklayCollisionRadius` and `AcklayCollisionOffset` set the check sphere, otherwise a fixed 3 m round the feet, which stops a creature bigger than the Acklay being hit on its far limbs. Mine triggers, vehicle boarding reach and some AI checks read the same radius. `AcklayStopDistance` sets how close an AI creature walks in to melee, otherwise 1.5 times that radius. `AcklayFootBone`, `AcklayFootstepSound0` to `5`, `AcklayFootHeight` and `AcklayFootLiftHeight` replace the Acklay's fixed claws and step sounds, walker-style. The body itself is already the creature's own: an `IsAcklay` unit collides with the primitives of its `GeometryName` model. Inherited through `ClassParent`.
  See [Acklay Creatures](docs/user/ACKLAY.md).
- **`dualcannon` weapon class** - A `cannon` with a second gun in the soldier's other
  hand (`OffhandGeometryName`, `OffhandHardPoint`, `OffhandFirePointName`) that fires
  from each gun in turn, per trigger pull or within a salvo (`AlternateMode`). Each gun
  has its own muzzle flash and plays `shoot` or `shoot2`. Works in multiplayer. A game
  without BF2GameExt crashes loading a level that contains one.
  See [dualcannon](docs/user/classlabels/dualcannon.md).
- **`player1.reticule.horizonRotation`** - A camera-driven HUD rotation event for
  world-up reticules, including banked and inverted views. Bind `EventRotation`
  on an unscaled pivot with artwork sizing in a child group; position and native
  reticule events are unchanged. Holds the last reliable angle near vertical.
  Always available, independent of target bars, with no INI setting.
- **`player1.weaponN.target.position`** - A new HUD event carrying the current target's
  position on screen. Bind it with `EventPosition` on the group that holds the target
  health bar and the bar floats on the unit. The last target the game selected is held
  for 0.5 seconds after the selection is lost, instead of fading the moment the reticle
  slips off; a new selection replaces it at once. A vehicle and its exposed rider no
  longer flicker between each other: the bar stays on the one selected first until the
  other holds the selection for 0.3 seconds. It does nothing unless a `.hud` file binds
  the event, so stock HUDs are unchanged. Support is inherently on; only
  `[Features] TargetBarLatchSeconds` remains configurable. Placement projects one
  world-bounds top-centre point (no animated-bone wobble) and snaps it to framebuffer
  pixels. While selected, the anchor stays inside the screen's safe area, so a big
  vehicle up close keeps its bar; otherwise the bar leaves the screen with its target.
  Bar sizes, scales, labels and offsets stay in the `.hud`.
- **Foley regions** - A `foleyfx <group>` region now changes the footstep, landing
  and impact sounds on the ground inside it to that foley group. In stock BF2 these
  regions did nothing. See [Features](docs/user/FEATURES.md).
- **Foley sounds from several sound files** - Soldiers no longer lose their footstep
  and impact sounds when a mission script loads world sound files from more than one
  map. Missions that load a single one are unchanged.
- A [HUD properties](docs/user/HUD_PROPERTIES.md) reference listing every event,
  property and transform parameter BF2GameExt adds to `.hud` files, with the version
  each first appeared in.
- **PlayStation, Switch and other pads** - Gamepads are read through SDL 3
  (`SDL3.dll`, shipped next to `BF2GameExt.dll`), so Xbox, DualShock 4, DualSense,
  Switch Pro and most other pads share one layout by button position, and rumble
  works on all of them. The Guide, Share/mute/capture, back paddle and touchpad
  buttons can be bound too. Without `SDL3.dll` pads work as before. See
  [Controller](docs/user/CONTROLLER.md#supported-controllers).
- **Menu navigation with a pad** - The menus, Instant Action, the profile screen,
  the options screens, the spawn screen and Galactic Conquest can be driven with a
  gamepad. LB/RB and LT/RT switch the two tab rows, X and Y reset or confirm the
  options screens, left/right pick the command post on the spawn screen, and the stick picks
  planets in Galactic Conquest. See [Controller](docs/user/CONTROLLER.md#menus).
- **Soldier animation limits are logged when hit** - A level can hold 16 different
  soldier `AnimationName` banks and 30 animation maps, one per different pairing of a
  unit's `AnimationName` with a weapon's `AnimationBank` (64 and 90 with
  `ComboAnimIncrease`). Past either limit the game silently turned the next one away,
  and soldiers using it crashed the game when they spawned; a bank whose parent bank
  had not loaded yet did the same. The log now names what was turned away as an error
  and says how to fix it.
- **Bigger Galactic Conquest saves** - `ScriptCB_SaveMetagameState` can store up to
  16 KB instead of 512 bytes. A state that fits in 512 bytes is still saved as a
  stock `.gc` file that loads without BF2GameExt. Before, a state over 512 bytes was
  cut off and saved anyway, and loaded back wrong or crashed the game. Now a state
  too big to fit is not saved and the log says why. `GetMetagameSaveSize()` reports
  how much room a state takes. See [Features](docs/user/FEATURES.md) and the
  [Lua API](docs/user/LUA_API.md#galactic-conquest).

### Changed

- **Mod maps now launch from the command line, and `DLCMissionInitFix` is gone.** The
  1.0.0 fix was experimental and off by default. It now always loads the addon map
  list before a `/mission` launch, so `/mission ABCc_con` starts the mod map instead of
  failing with `Could not open MISSION\ABCc_con.lvl`. An old INI that still has the
  key keeps working; the key is ignored.
- **Pad bindings moved out of `BF2GameExt.ini`.** Pad buttons now have their own
  binding slot, so they no longer take a keyboard key, and they are rebound on the
  game's own Options -> Controls screen like any key. Each profile keeps them in
  `SaveGames\<profile>.padbinds`. The `[Controller.Unit]` to `[Controller.Turret]`
  sections are no longer read; copy any custom lines into the new file (same
  `Input=Action` format, sections named `[Unit]` to `[Turret]`). Older versions left
  pad buttons in the normal key slots, so press Restore Defaults once per mode to
  get the stock keys back. In the default layout Start only opens the pause menu and Back (View)
  opens the map.
- **`CreateEntity` only changes the new object when you pass a team.** 1.0.0 ran its
  vehicle fix on everything `CreateEntity` made, setting team 0 when no team was
  given. A three-argument call is now exactly stock; pass the team as the fourth
  argument to get a vehicle with working weapons.

- **`OnCharacterExitVehicle` now runs on the engine's own event manager.** The
  callback names, arguments and handles are unchanged, but registration, filtering,
  release and multiplayer behaviour are the engine's rather than a parallel
  implementation, so the event behaves exactly like the stock `On*` family. Lifts
  the old 64-callback ceiling and fixes callbacks surviving into the next mission.
  See [the RE notes](docs/RE/OnEventSystem.md).
- **Combo animation limits are now raised by default.** Combo animation names go
  from 30 to 90, animation banks from 16 to 64, bank/weapon maps from 30 to 90 and
  animation references from 256 to 768, and the extra animations actually play.
  `[LimitIncreases] ComboAnimIncrease` was previously off and marked unsafe.
- **The tentacle limit is now raised by default**, from 4 to 9, keeping the
  original offline and multiplayer timing. `[LimitIncreases] TentacleLimit` was
  previously off.
- Starting the game on the original 2006 executable now names that as the problem,
  instead of a generic failure. That executable is still not supported.
- A map that loads more than 256 different effects still freezes while loading,
  because the engine has no room for more, but the log now says why just before it
  happens. The same goes for a map at exactly 256 that later asks for an effect it
  never loaded, and the log also warns when a map fills the last slot.
- **Going prone is now a committed move.** It plays the weapon handling sound,
  and your input is held for the length of the getdown animation instead of
  letting you walk out of it halfway. On the modtools executable it also plays
  the first-person hands-down transition; the retail executables do not contain
  that animation path at all, so first person there is unchanged.
- **AI now uses the prone positions the levels already mark out.** Map layouts give
  every AI cover, patrol and sniper position a list of stances the AI may take there,
  prone among them, but the game only ever read stand and crouch out of that list.
  Positions marked prone are now used as marked, including in the stock maps. Needs
  prone enabled; with it off, those positions behave as before.

### Fixed

- Aim Assist slowed and pulled the aim of a mouse player whenever a game controller
  was connected, including wheels, pedals and other devices that are not a gamepad.
  It now runs only while the pad is the device in use: moving the mouse switches it
  off and lets go of its target lock, and a pad button or stick switches it back on.
- Lightsaber Illumination flickered above 50 fps, lighting the area around a blade
  with several stale copies of its light at once, and with four or more blades lit
  some blades stopped casting light. Each blade now keeps one steady light at any
  frame rate.
- AI could drop out of the sky over a CommandFlyer gunship that had taken off, because
  an AI that chose to spawn at it while it was landed still spawned there once it was
  in the air. They now board a free passenger or gunner seat, and spawn at another
  command post when every seat is taken. Players spawning at the gunship are unchanged.
- A destruction chunk whose `ChunkGeometryName` was not loaded, or was loaded without
  any collision, crashed the game while the map loaded, and so did chunk properties
  that came before their section's `ChunkGeometryName`. Steam and GOG logged nothing,
  and modtools only a missing model. That chunk is now left out with an error that
  names the geometry and section, and the same goes for an explosion's chunk. A
  `CHUNKSECTION` other than `CHUNK1` to `CHUNK9` is now logged instead of silently
  ignored.
- Primary and secondary fire could not be held together on an Xbox pad, because
  both triggers shared one axis and cancelled each other out. Each trigger now has
  its own, so the secondary fires the moment it is ready while you keep firing the
  primary, as on console.
- Pad vibration kept going while the game was paused or showed an objective, and
  if it was running when the battle ended it carried on through the menus until the
  next battle. It now stops as soon as the battle does.
- A pad that was unplugged and plugged back in was never picked up again until the
  game restarted. It now carries on where it left off.
- A weapon whose aimer is locked straight down (`AimerPitchLimits = "-90 -90"`) fired
  nothing visible on Steam and GOG, while the same ODF worked in modtools. It now fires
  on every build.
- A grenade or sticky ordnance with `AlignVertical = 0`, such as the Ewok spear,
  disappeared as soon as it stopped bouncing and stayed invisible until it went off.
  It now stays on the ground, lying the way it landed.
- AT-AT, AT-TE and spider walker footsteps went quiet at high frame rates, often
  after just the first step, and only came back while boosting. Walkers now play
  their footsteps at any frame rate, the way they do at 30 FPS.
- Acklay footsteps had the same problem: the faster the frame rate, the faster a
  foot had to move to be heard, so steps went missing. The Acklay and every other
  `IsAcklay` unit now play their footsteps at any frame rate, the way they do at
  30 FPS.
- With a pad connected, every map load reset part of your controls: second keys and
  pad buttons bound in Options -> Controls were replaced by the pad layout. Your
  keyboard bindings now stay as you set them.
- In a long session, the soldier animation bank limit could stop working and
  `Out of space for soldier animation banks (max 18)` come back, because each map
  load could take up one of 64 buffers and never return it. One buffer now serves
  every map, so the 128 file limit holds for the whole session.
- With the unofficial v1.3 patch installed, mod maps past the first 499 were still
  missing from the map list, because the patch's own addme kept its 500 mission
  cap after the DLC Mission Limit raised the game's to 4096. Its cap now follows
  the raised limit, and its "too many missions" warning only shows once you really
  pass 4096. Nothing changes without the v1.3 patch.
- **The `OnCharacterExitVehicle*` filter arguments were documented in the wrong
  order.** The 1.0.0 Lua API reference listed `OnCharacterExitVehicleName(name, fn)`;
  the functions have always taken `(fn, name)`, matching the stock `On*` events, and
  a script written from the old docs silently registered nothing.
- **`HttpGet` and `HttpGetAsync` failed on every `http://` URL.** They always tried a
  secure connection, which a plain HTTP server refuses, so `HttpGet` returned nil.
  Both now work with `http://` and `https://`.
- A server that never answered froze the game for about 30 seconds on every
  `HttpGet`, `HttpPut` or `HttpPost`. Requests now give up after 5 seconds and
  return nil.
- **`GetCharacterWeapon`, `GetWeaponAmmo` and `SetWeaponAmmo` returned the wrong
  weapon for channels above 1.** There are only two channels; any other channel now
  returns nil, and `SetWeaponAmmo` no longer writes to an unrelated weapon.
- `RemoveUnitClass` could crash the game when called before the teams were set up.
  It now logs the problem and does nothing.
- `SetFogEnable(true)` turned fog off. It now takes `true`/`false` as well as `1`/`0`.

- A map could die at the very end of loading, after the loading screen, with a
  stack overflow. The engine's world splitter recursed forever on objects it
  cannot tell apart: objects at exactly the same spot, objects stacked at one
  point, or an object with a broken position. The split now stops once it has
  gone deeper than any real map needs, and that group of objects is left as it
  is.
- An effect attached with `AttachEffect` stayed on screen after the object that
  carried it was deleted. The effect is now removed along with the object, and a
  light attached with `AttachOdf` now goes out with it.
- **`SetCharacterWeapon` did nothing on Steam and GOG.** It asked the game whether the
  new weapon had animations for that unit in a way those two builds do not answer, so
  every swap was refused as if the animations were missing. It now works on all three
  builds. The weapon name must be the full ODF name; shortened names are no longer
  accepted on any build.
- Tentacles beyond the fourth lost their pose whenever another unit was drawn.
- Above 60 FPS, the top of a cape detached from the body and jittered while the
  wearer moved. This was caused by BF2GameExt's own cloth collision fix.
- A crash shortly after a loading screen that loads its own sounds.
- Random crashes while writing to the log on the modtools executable, when a sound
  thread and the game logged at the same moment.
- With prone enabled, AI soldiers dropped prone at roughly half the cover positions
  they took, including positions meant to be used standing.
- Animated projected textures on `light` class objects showed the same frame for
  every step of the animation. Credit to Sleepy, who found and fixed this one.
- Droidekas turned on the spot to face whatever killed them while their death
  animation played.
- The game could crash on startup, most often with the modtools exe, and keep
  crashing until the PC was restarted. It now starts with a slightly smaller sound
  memory pool when the full one does not fit, and says so in the log. If sound
  cannot start at all, the game runs without sound instead of crashing.
- While looking through a scope, shots left the barrel instead of the centre of the
  scope, so they visibly angled in towards the target.
- With the Barrel Fire Origin Fix on, a weapon whose barrel poked through a wall
  fired from the other side of it. Shots now hit the wall instead, for players and
  AI alike, with no setup per weapon.
- A random crash in the menus, or when an in-game movie starts, when a movie could
  not be read. The movie is skipped and the reason is written to the log.
- A light attached to a building with `AttachOdf` kept shining after the building
  was destroyed. With `AttachRemoveOnDeath = 1` after its `AttachToHardPoint` line it
  now goes out with the building and comes back on when it respawns.
- Carriers (vehicle pads with `SetCarrierClass`):
  - A pad no longer stops spawning forever when its vehicle is destroyed while still being carried.
  - A carrier whose landing fails (slope, water) now drops its vehicle instead of flying off with it.
  - Every carrier after the first from the same pad now descends with its cargo bay closed.
  - Extra vehicles on multi-cargo carriers now get their team back when dropped.
  - Carriers no longer look skewed while climbing away.
  - Carrier turrets keep cooling down and reloading while searching for a target.
  - A carrier bringing a tall vehicle such as an AT-AT now lands and drops it instead of
    hovering over the pad.
  - Shooting down a carrier that is still carrying an AT-AT or another command walker no
    longer crashes the game.
  - Carriers no longer set their vehicle down short of the pad on maps with a low flight
    ceiling.
  - A carrier no longer hovers over its pad forever when the pad stands higher than the
    ground under it. It now lands and drops its vehicle.
  - Hosting a multiplayer match on a map with carriers no longer crashes the game.
  - A carrier shot down in the air now explodes on the spot instead of spinning all the
    way to the ground.
- Floating target bars keep their last screen position when a target dies or is
  removed, allowing the existing HUD fade to finish without dropping onto the
  corpse. Living targets still track normally; new targets reset the cached anchor.
- A map rotation no longer crashes when a map with `foleyfx` regions follows another
  map that has them.
- The game no longer crashes, usually on the first spawn, on a map whose terrain
  paints a foliage layer its props do not define when a map that did define that
  layer was played earlier in the session.
- A map whose terrain was munged with foliage but without its terrain info no longer
  crashes the game when it is restarted or left. Its foliage props stay off and the
  log names the map and says to use Clear Foliage in WorldEdit and munge again.
- A multiplayer client no longer crashes when a landed or crashed aircraft whose ODF
  has no `ExplosionDestruct` is removed.
- A multiplayer client on Steam or GOG no longer crashes when a grappling hook is
  fired from a weapon that is not a grappling hook weapon.
- After a match that ended in free camera, the pause menu's Free Camera button did
  nothing the first time it was pressed in the next match, and only its label
  changed. It now enters the free camera on the first press, in Modtools and with
  the v1.3 patch.

## 1.0.0

First release.
