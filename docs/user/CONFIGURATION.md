<!-- GENERATED FILE. Do not edit by hand.
     Produced by generate_ini.py from ini_registry.hpp,
     controller_support.cpp and version.h. Re-run:  python generate_ini.py -->

# Configuration

Every option BF2GameExt v1.1.0 reads from `BF2GameExt.ini`, which sits next to the DLL in `GameData`. The INI is only consulted by the DInput8 proxy install, and it is optional: with no file present every key falls back to the default listed below.

Values are `1` for on and `0` for off unless a range is given. Lines starting with `;` are comments.

## General

Read by `dinput8.dll` before the extension is loaded, so these two cannot be changed at runtime.

| Key | Default | Description |
|-----|---------|-------------|
| `Enabled` | `1` | Master enable/disable switch for BF2GameExt |
| `DLLPath` | `BF2GameExt.dll` | Path to the main extension DLL (relative to proxy) |

## Features

Optional behaviour that changes the game rather than fixing it. Some need assets that ship alongside the DLL.

| Key | Default | Description |
|-----|---------|-------------|
| `Prone` | `1` | Enable prone stance. Requires data\_lvl_pc\prone.lvl, which is loaded automatically alongside every ingame.lvl read; prone stays off for any mission where that file is missing |
| `GameLogging` | `0` | Enable the engine's BFront2.log file logging on retail builds |
| `SpawnVehicleList` | `1` | On the spawn screen, list the vehicles that spawn at the highlighted command post, the way SWBF1 did. Stock BF2 leaves that line blank. Set 0 for stock |
| `TargetBarLatchSeconds` | `0.5` | Seconds to retain the last naturally selected HUD target after selection is lost; no hit required. Fade time belongs to the .hud file (0.25 matches the reference). 0 never times out |
| `HudSubPixel` | `1` | Draw the HUD and menus at their exact positions instead of rounding each element to a whole pixel. Anything that moves across the screen, such as floating markers and health bars, glides instead of stepping a pixel at a time. Text and icons that come to rest between two pixels look slightly softer. Set 0 for stock |
| `HudTeamTextureAlways` | `1` | Send the HUD's team icon events, player1.team1.texture and player1.team2.texture, in every mode. Stock BF2 sends them only in 1-flag and 2-flag CTF, so in conquest and hunt the HUD never shows the icon under each side's score. Space Assault still sends none. Set 0 for stock |
| `EnableSoundWarnings` | `0` | Log 'Unable to find sound property' warnings for missing sounds (modtools only) |
| `DisableAwardBuffs` | `0` | Remove the permanent combat-award buffs. Buffs from officer buff weapons and buff pickups are untouched. The technician's award weapon goes with its passive |
| `DisableAwardWeapons` | `0` | Remove the combat-award weapons. Set alongside DisableAwardBuffs to disable all nine awards |
| `MPSpawnDelay` | `15` | Seconds a player waits to respawn in multiplayer. The game hardcodes 15 there and throws away whatever the mission script asked for, so no map and no host could change it. Anything from 0.1 to 300, decimals allowed. Only the host sets this, everyone else follows. |
| `DisableDeadBodyShooting` | `1` | Stop AI from shooting dead bodies entirely (overrides DeadBodyShootingAllFactions) |
| `DeadBodyShootingAllFactions` | `0` | Let all factions shoot dead bodies, not just Alliance (ignored if DisableDeadBodyShooting=1) |

## Particles

Particle effects. `ParticleFixes` repairs how the engine batches and draws them and should stay on; `ParticleDensity` decides how many it is allowed to show, and is the only setting here with a frame-time cost.

| Key | Default | Description |
|-----|---------|-------------|
| `ParticleFixes` | `1` | Effects stop dropping out when many are on screen at once, and particles stop switching off for the rest of the session after one bad frame. Turn off only to compare against stock |
| `ParticleDensity` | `0` | How many particles effects are allowed to show. 0 = stock, 1 = balanced (full density near and mid-range, stock thinning far away, and effects that ask for more than 128 particles get them), 2 = maximum (no thinning with distance at all). Higher costs frame time |

## Lightsaber

Rendering and lighting for lightsaber blades. On by default. Radius and intensity are independent: radius changes how far the light reaches, intensity changes how bright it is, and changing one does not affect the other.

| Key | Default | Description |
|-----|---------|-------------|
| `ExtendedBladeBase` | `1` | Extend the visible blade 8% behind its base instead of 4%, matching Classic Collection. Combat reach is unchanged. Set 0 for stock |
| `LightsaberIllumination` | `1` | Ignited lightsaber blades give off real light in their own blade colour. Objects can only take 4 dynamic lights at once, so a nearby saber can replace one of a room's own lights. Set 0 for stock |
| `LightsaberLightRadius` | `4.0` | How far the lightsaber light reaches, in metres at full blade extension (it grows as the blade ignites). Brightness is unaffected by this, so it only changes reach - but a larger radius evicts more of the map's own lights |
| `LightsaberLightIntensity` | `1.0` | Multiplier on the lightsaber light colour. 1.0 uses the blade colour as authored |

## AI

Removes hardcoded biases that make BF2's AI single out the human player. SWBF1 has no player term anywhere in its target selection, which is why its AI is remembered as fairer. Three of the four are on by default; set any of them to 0 for stock behaviour. `PlayerThreatFairness` is the exception and is **off** by default, because it is the one that stops the AI reacting to being aimed at, which makes them feel unresponsive rather than fair. AI will still turn on you the moment you damage them, because that path force-sets the attacker as the target and re-broadcasts to nearby squadmates; it is deliberate and is left alone.

| Key | Default | Description |
|-----|---------|-------------|
| `AIDecisionRate` | `1.0` | How often AI away from a player make a new decision, as a multiple of stock. Distant AI look like they are standing around because stock BF2 only lets them think every two to four seconds. 2.0 makes them think twice as often; below 1.0 slows them down to buy frame time back. AI next to you are unaffected. Range 0.25 to 4.0 |
| `AIUpdateBudget` | `0` | How many AI may make a new decision each turn. 0 keeps the stock 10. A unit that misses its turn keeps walking and shooting but never picks a new goal, which is what standing around looks like. Raising this costs frame time and only helps if the budget is what is actually holding them back, so check with AIUpdateDiag before changing it. Range 10 to 127 |
| `PlayerVisionFairness` | `1` | AI spot you at the same range they spot a bot. Stock BF2 doubles its view range for human players. Set 0 for stock |
| `PlayerPriorityFairness` | `1` | AI rank you the same as a bot at equal distance. Stock BF2 ranks you as if you were half as far away. Set 0 for stock |
| `PlayerThreatFairness` | `0` | AI stop treating you as extra dangerous while you are aiming at them. OFF by default: it is the one fairness option that makes AI feel unresponsive, since they no longer react to being aimed at. Set 1 to enable |
| `PlayerAwarenessFairness` | `1` | AI keep looking for other enemies while fighting you. In stock BF2 an AI tracking you cannot notice anyone else at all. Set 0 for stock |

## Controller

Gamepad support. Pad buttons are rebound on the game's own controls screen and kept per profile; see [CONTROLLER.md](CONTROLLER.md).

| Key | Default | Description |
|-----|---------|-------------|
| `Enabled` | `1` | Enable gamepad / controller support |
| `Rumble` | `1` | Enable controller rumble / vibration |

## AimAssist

Xbox-style aim assist for gamepad players, singleplayer only. **Off by default** - set `Enabled=1` to turn it on, since it changes how aiming feels. It only runs while you are on the pad: moving the mouse switches it off, and a pad button or stick switches it back on. The tuning values are set to match the console release, so enabling it alone gives you the Xbox feel; they are exposed for anyone who wants it stronger or weaker.

| Key | Default | Description |
|-----|---------|-------------|
| `Enabled` | `0` | Enable controller aim assist |
| `ConeAngle` | `30` | The angle in degrees that TrackingDeadZone scales, for weapons whose ODF has no AutoAimSize. Larger = weaker pull. It does not widen what you can lock onto |
| `TrackingDeadZone` | `0.5` | Size of the zone around a locked target where the pull stops, as a fraction of the weapon's AutoAimSize (or ConeAngle). Lower = the pull keeps working closer to the target. 0 = no zone |
| `FrictionStrength` | `3.0` | How freely the stick moves when you aim away from a locked target. Lower = stickier: at 1 it slows as soon as you leave the target, at 3 only in the outer third. Near 0 you cannot aim away |
| `PullStrength` | `5.0` | How fast the pull toward a locked target builds up (5 = full pull in 0.2 s). Higher = quicker, not stronger, since the most it pulls is fixed. Only pulls on a stick axis you are not pushing |
| `LockBreakTime` | `0.1` | Seconds you have to keep pushing away from a locked target before the lock lets go. Higher = harder to shake off. 0 = never lets go this way |
| `AutoLockOnHit` | `1` | Lock onto what you damage when nothing is locked yet. The pull, the friction and LockBreakTime only work on a locked target, so with this off they rarely do anything |
| `SnapStrength` | `1.0` | When a lock starts, jump the aim toward the target for one frame, as a fraction of the full pull. 0 = no jump, only the gradual pull |
| `ProximityFriction` | `1` | Slow the stick while the crosshair is near any enemy, locked or not |
| `ProximityFrictionRadius` | `0.5` | How far from an enemy the slowdown starts, where the screen is 2.0 across (0.5 = a quarter of the screen). Higher = starts further out |
| `ProximityFrictionScale` | `0.4` | Stick speed left with the crosshair right on an enemy, back to full at the edge of the radius. Lower = stronger: 0.4 = 40%, 0 = the stick stops |

## Diagnostic

Read-only instrumentation, all off by default. These only write to `BF2GameExt.log`; none of them change how the game behaves. Turn one on when you are chasing the specific problem it measures, then turn it back off - some of them log every frame.

| Key | Default | Description |
|-----|---------|-------------|
| `SoundDiagnostic` | `0` | Report how many sound voices this machine actually gets, how many sounds are being dropped for want of one, and watch the mixed output for bursts pinned at full scale |
| `BranchRegionDebug` | `0` | Log every step of EntityPath branch-region resolution, so a BranchRegion that will not resolve can be traced |
| `ContentCensus` | `0` | Print a budget of the content this map actually loaded, against the limits the engine imposes, every N seconds. 0 is off; 30 is a sensible value. Reports effect classes used out of 256 - a ceiling worth watching, because the engine neither warns nor clamps when it fills, it simply hangs. Counted two independent ways so a wrong reading shows up as a disagreement rather than as a confident wrong number. Also callable from a mission script as GameExtContentCensus() |
| `ContentCensusNames` | `0` | List every entity class the map loaded by ODF name and base class, once per level load rather than every tick. Turns the census from a count into an inventory, which is what answers "what did I actually put in this map". Needs ContentCensus to be on, and names are only stored on the modtools build |
| `AIUpdateDiag` | `0` | Report how many AI units are getting a decision each turn against how many want one, and the spread of units across LOD tiers. This is what says whether AIUpdateBudget is worth raising |
| `PoolGrowthDiag` | `0` | Log every memory pool growth with the pool name, the heap it was built on and the heap that is live. A captured heap that differs from the live one is the crash the pool heap fix repairs |
| `CarrierDiag` | `0` | Log the flight of every vehicle carrier: each state change, its position, tilt and turn rate, and the ground under it as the landing check sees it. For a carrier that spins, will not land or will not take off. Writes a line every half second per carrier, and every frame while one spins |

## Fixes

Bug fixes for engine defects. On by default. Each one is guarded by a byte check against the stock instruction bytes, so a patch that does not recognise your executable declines to apply rather than corrupting it.

| Key | Default | Description |
|-----|---------|-------------|
| `ChunkPushFix` | `1` | Let explosions push bodies that break into chunks, instead of dropping them where they stood |
| `PropGeneratorLoopFix` | `1` | Fix foliage-update crash at very high FOVs (PrismaticFlower's fix) |
| `SkyObjectLimit` | `1` | Raise the SkyObjectClass instance limit (PrismaticFlower's fix) |
| `SaberBlockFix` | `1` | Let lightsabers block other lightsabers from any direction. In stock BF2 a saber block only registers while you happen to be aiming at the centre of the map. Set 0 for stock |
| `BranchRegionFix` | `1` | Make EntityPath branch regions work; in stock BF2 they never trigger at all. Name the region "entitypathbranch <id>" and write BranchRegion("<id>") in the path node. Set 0 for stock |
| `ImpactSoundWaterFix` | `1` | Impact sounds play below world height 0. On a map with no water, anything happening under Y=0 was silent. Maps that do have water still go quiet under the surface. Set 0 for stock |
| `TerrainTextureFix` | `1` | Re-resolve terrain detail/white textures each map (fixes playlist crash; PrismaticFlower's fix) |
| `BarrelFireOriginFix` | `1` | Shots leave the barrel instead of the soldier's head, and land on the crosshair at every range. Stock BF2 drifts its own shots off the crosshair past about 65 units, wider the further you shoot. Set 0 for stock |
| `BlurDownsizeClamp` | `1` | Clamp blur effect downsize resolution to 512px at high resolutions (PrismaticFlower's fix) |
| `ScreenshotFix` | `1` | Replace the broken Print Screen handler on retail builds (PrismaticFlower's fix) |
| `ErrorDialogFix` | `1` | Restore fatal-error dialogs on retail builds via a template in BF2GameExt.dll (PrismaticFlower's fix) |
| `HeldOrdnanceEffect` | `1` | Cannon weapons can hold their projectile's TrailEffect at an animated soldier bone before firing. Set HeldOrdnanceEffectBone in the weapon ODF |
| `DroidekaDeathAnimation` | `1` | Let droidekas play their death animation (death01) instead of exploding instantly; banks without one are unaffected |
| `ReticleCorrection` | `-1` | HUD widescreen reticle vertical alignment: -1 auto (scales with aspect ratio), 0 to disable, or a manual strength 0..1 (full letterbox undo at 1) |
| `WeaponIconFix` | `1` | Two mods that each add HUD icons for their custom weapons used to cancel out when both were loaded, leaving a stray second icon beside the right one. Each mod's icons now work with the others present |

## LimitIncreases

Engine limit patches. Most only raise a ceiling and do not change behaviour below it, and those are on by default. The last few are off by default and each says why in its own description.

| Key | Default | Description |
|-----|---------|-------------|
| `HeapExtension` | `1` | Extend RedMemory heap size |
| `SoundLayerLimit` | `1` | Raise SoundParameterized layer limit |
| `DLCMissionLimit` | `1` | Raise DLC / addon mission limit |
| `SoundLimit` | `1` | Raise global sound limit |
| `ObjectLimitIncrease` | `1` | Raise entity / object pool limit |
| `HighResAnimLimit` | `1` | Raise high-resolution animation limit |
| `NetworkTimerIncrease` | `1` | Raise the tick that reads the keyboard, runs voice chat and takes in network packets from 30 Hz to 120 Hz (the simulation tick, send rate and packet count are untouched) |
| `MatrixPoolIncrease` | `1` | Extend matrix / item pool size |
| `StringPoolIncrease` | `1` | Increase string pool size |
| `AudioStreamLimit` | `1` | Raise how many sounds can stream at the same time from 6 to 12. Uses more memory |
| `LODLimitExtension` | `1` | Troops and props snap to their blurry low-detail models as soon as a fight gets crowded. Keeps roughly twenty times as many of them at full detail |
| `ExplosionVisibleRadius` | `1` | Explosions more than a short way off were not drawn at all, so distant fighting looked empty. Makes them visible across the map |
| `GCVisualLimits` | `1` | Raise Galactic Conquest galaxy-map pathway/particle draw limits (fixes missing pathways and icons with >13 planets) |
| `ReservationPoolSize` | `127` | How many jobs AI squads may hold at once. Vehicle seats, repair points, attack slots and formation positions all come from one pool, and once it fills units stop being given work and the log fills with "List pool is full". 127 is the ceiling and costs 1.6 KB. Set 60 for stock |
| `TentacleLimit` | `1` | Raise how many tentacles a unit can have from 4 to 9. Bones per tentacle stays capped at 5. Keeps the original offline and multiplayer timing, and fixes extra chains losing their pose when another unit is drawn |
| `ComboAnimIncrease` | `1` | Raise combo animation names from 30 to 90, distinct animation banks from 16 to 64, bank/weapon maps from 30 to 90 and references from 256 to 768. Includes the storage needed to play the extra animations |
| `SoldierHeightCeiling` | `0` | Soldiers stop dying the moment they go higher than 1000 units, so a map can be built taller. Flyers were never affected. The floor, the fall-speed kill and the horizontal walls are left alone. Costs: a soldier who genuinely escapes upward is never cleaned up. Set 1 to enable |
| `VoiceLimit` | `0` | How many sounds may be audible at once. 0 keeps the stock limit of 32, otherwise a count from 33 to 119. Under EAX (5.1/7.1, or any audio mode using hardware) the extra voices come from your sound device and it must have some spare; software mixing needs nothing extra but costs more CPU. Costs 1.4 KB per voice |

## Controller bindings

Pad buttons are not set in this file. Rebind them in the game's own **Options -> Controls** screen; each profile keeps its pad bindings in `SaveGames\<profile>.padbinds`. See [CONTROLLER.md](CONTROLLER.md) for that file, the input and action names and the default layout.

Not everything is configured here. Gameplay features also read `load.cfg` parameters, ODF properties and Lua functions; see [FEATURES.md](FEATURES.md).
