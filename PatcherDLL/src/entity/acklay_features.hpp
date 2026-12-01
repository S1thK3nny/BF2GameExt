#pragma once

#include <stdint.h>

// =============================================================================
// Acklay features: per-class switches and values for what IsAcklay = 1 does.
//
// What IsAcklay is. A soldier class with IsAcklay = 1 keeps the collision
// primitives of its own GeometryName model (EntityGeometryClass loads
// "<GeometryName>0", "1", ... into the class's collision model): every frame
// EntitySoldier::Update calls SetCollisionStance, which swaps a normal soldier to
// the hard-coded capsules and returns early on an Acklay. AcklayData's pose moves
// the bone-parented primitives with the animation. That body, and what depends
// on it (AcklayData, GetPose, rigid registration, every body acting as a foot,
// the fauna AI), stays tied to IsAcklay. The `geo_inf_acklay%d` lookup in
// PostReadSetup fills a per-stance model an Acklay never selects; it is left
// alone.
//
// Switches. Each one defaults to on and can only turn a behaviour off on an
// Acklay; set on any other class they do nothing.
//
//   AcklayBuffImmune = 0    offense, defense and health buffs and the damage
//                           debuff apply (hero immunity is separate and stays)
//   AcklayNoRoll = 0        roll input is honoured
//   AcklayPushImmune = 0    ApplyPush (explosion knockback, Force push) applies
//   AcklayTerrainTilt = 0   the unit stays upright instead of leaning into slopes;
//                           it does not take up soldier platform riding instead
//   AcklayFootsteps = 0     no foot-plant sounds or water splashes
//
// Values.
//
//   AcklayCollisionRadius = 3.0      check sphere radius; the check box is a cube
//                                    of the same size
//   AcklayCollisionOffset = "0 0 0"  its centre in the unit's own frame; a single
//                                    number is a height along the unit's up axis
//   AcklayStopDistance               how close, origin to origin, an Acklay AI
//                                    closes in during melee before it holds;
//                                    stock 1.5 x radius, 0 = it never holds. The
//                                    swing itself is still gated by the weapon's
//                                    MaxRange.
//   AcklayFootBone = "bone"          repeatable, at most 6; the first in a class
//                                    replaces the inherited list. Stock is
//                                    bone_l_finger1..3, bone_r_finger1..3.
//   AcklayFootstepSound0..5          the sound for that foot. Stock is
//                                    acklaystepleft / acklaystepright alternating
//                                    by foot index, not by side.
//   AcklayFootHeight = 2.5           model-space height of a foot bone that counts
//                                    as on the ground (also the stock water-test
//                                    distances, which use the same constant)
//   AcklayFootLiftHeight = 0.1       how far above that a foot must rise before
//                                    the next plant counts
//
// All are inherited through ClassParent.
//
// How the switches work. Each stock test is a TEST/CMP followed by a Jcc: the
// class bit `TEST BYTE [EAX+0x6C8],0x20` in BuffOffense, BuffDefense,
// BuffHealth, DebuffDamage, UpdateBuffTimers and the roll in UpdateIndirect;
// `CMP [ESI+0x448],0` (mAcklayData) at the top of ApplyPush; and the grounded
// test `TEST BYTE [EDI+0x794],2` that opens the tilt block in Update's Acklay
// branch. The 7-byte TEST/CMP becomes `CALL shim` + NOPs. The shim saves every
// register and XMM0-7, asks the class, and leaves ZF = !active, so the original
// Jcc is untouched and decides as before.
//
// Check sphere. RecalculateAABB is detoured. After the stock call, for a soldier
// with AcklayData whose class sets a radius or offset, the centre, radius, 2D
// radius, the TreeGrid stack copy and the cube box are rewritten.
//
// Melee stop. AttackPatterns::DoMelee holds an Acklay AI once
// `radius * 2.25 * radius >= distSq`. The `MOVSS XMM1,[EBP-0x10] / MULSS XMM1,[2.25]`
// that starts that product becomes a call returning the class's squared stop
// distance (or the stock product) in XMM1, and the second MULSS is NOPed. The 2.25
// constant itself is shared with other code and left alone.
//
// Footsteps. UpdateAcklayFoleyFX is left as stock code but driven by data:
// - its bone table operand, the two loop counts and the 2.5 and 0.1 constants it
//   reads are pointed at this file's own values, which are set before each call;
// - its pick of mAcklayData->mFootSound[i & 1] becomes a call that returns the
//   class's sound for that foot.
// Its one call, in Render, goes through a wrapper that sets those values, drops
// configured bones the pose does not have (stock dereferences every bone it
// looks up), and skips the call when AcklayFootsteps = 0. A class with no
// footstep values runs with the stock bones, counts and constants.
//
// Step rate, every IsAcklay unit. A foot arms when it rises, and plays when it
// falls, more than 0.01 since the last call: per rendered frame, so the speed a
// foot needed grew with the frame rate and slow plants went quiet. Both compares
// are pointed at 0.01 * 30 * GameLoop::sClientDeltaTime (the time the soldier
// animator advances by), set by the wrapper before each call: the 30 fps speed
// at any frame rate, as walker_footstep_fix does for walkers.
//
// Multiplayer: nothing new goes on the wire. Buffs, push and damage are decided
// by the host; footsteps are local only. Both sides should load the same ODF.
//
// No INI key: the ODF properties are the switch.
//
// Modtools. The same sites, read off BF2_modtools_NoDVD.exe, with its debug
// layout (mClass +0x458, mAcklayData +0x460, the class bit at +0x8BC, 0x14-byte
// GameSounds) and its own code shapes:
// - the roll, push and tilt tests read EDX, EDI and EBX, so they have their
//   own shims; the push test is `MOV EAX,[EDI+0x460] / TEST EAX,EAX`, 8 bytes;
// - the melee stop is x87: `FLD ST0 / FMUL ST1 / FMUL [2.25]` becomes a call
//   that leaves the stop distance squared on top of the radius;
// - UpdateAcklayFoleyFX reads the 2.5 five times and the 0.01 twice (release
//   loads it once into XMM2), and its sound pick is spread
//   over unrelated instructions, so the CALL to GameSound::Play after it is
//   taken instead and ECX set there. Configured sounds are built with
//   GameSound(false), which keeps them out of the engine's global sound list.
// - calls go through incremental-link thunks, which the checks follow.
//
//                                         modtools    Steam       GOG
//   EntitySoldier::RecalculateAABB        0x0052BAB0  0x004E1210  0x004E1210
//   EntitySoldier::UpdateAcklayFoleyFX    0x0052DDB0  0x004E8540  0x004E8540
//   AttackPatterns::DoMelee               0x005C0BA0  0x00660AC0  0x00661B60
//   (gate and melee sites: see game_addrs.hpp)
//
// GOG is assumed at Steam's addresses for the soldier code and at Steam + 0x10A0
// for DoMelee, the shifts of the code around them; every site is byte-checked
// and skipped if it differs.
// =============================================================================

void acklay_features_install(uintptr_t exe_base);
void acklay_features_uninstall();
