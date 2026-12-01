#include "pch.h"
#include "acklay_features.hpp"
#include "core/game_addrs.hpp"
#include "core/game_build.hpp"
#include "core/pbl_hash.hpp"
#include "core/resolve.hpp"
#include "core/x86_emit.hpp"
#include "entity/odf_gameext_props.hpp"
#include "util/install_log.hpp"

#include <detours.h>

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <unordered_map>

// See acklay_features.hpp for the mechanism.

namespace {

// ---------------------------------------------------------------------------
// Layout, per build. Read off the sites this file patches.
// ---------------------------------------------------------------------------

struct Layout {
   // EntitySoldier, from its base (the `this` of BuffOffense, ApplyPush and
   // UpdateAcklayFoleyFX).
   uint32_t soldierClass;        // EntitySoldierClass* mClass
   uint32_t soldierAcklayData;   // AcklayData* mAcklayData
   // The Controllable sub-object (soldier+0x240 on every build), the `this` of Update.
   uint32_t ctlClass;
   uint32_t ctlFlags;            // byte, bit 1 = grounded
   // EntitySoldierClass::m_bIsAcklay; the hero flag is the bit tested just before it.
   uint32_t classAcklayByte;
   // GameSound: release keeps an id and a flag (8 bytes); the debug build adds a
   // name pointer and a list node in front (0x14 bytes, id at +0xC).
   uint32_t gameSoundSize;
};

// Steam and GOG.
constexpr Layout kLayoutRelease = {0x440, 0x448, 0x200, 0x794, 0x6C8, 8};
// Modtools (BF2_modtools_NoDVD.exe): mClass/mAcklayData from the AcklayData
// allocation in the soldier ctor (0x00534856), the grounded byte from Update's
// tilt test (0x00545E55), the class bit from SetProperty's IsAcklay case
// (0x005418D4), the GameSound size from AcklayData::AcklayData's sound loop.
constexpr Layout kLayoutModtools = {0x458, 0x460, 0x218, 0x7A4, 0x8BC, 0x14};

const Layout* L = &kLayoutRelease;

constexpr uint8_t kFlagGrounded     = 0x02;
constexpr uint8_t kClass_AcklayMask = 0x20;

// The CollisionObject sub-object (soldier+0xC), the `this` of RecalculateAABB.
// The same on every build; only the class and AcklayData offsets move.
constexpr uint32_t kCo_Base       = 0x0C;
constexpr uint32_t kCo_StackPtr   = 0x04;   // TreeGridStack* mStackPtr
constexpr uint32_t kCo_StackIdx   = 0x08;   // int mStackIdx
constexpr uint32_t kCo_Center     = 0x0C;   // PblSphere mCollisionSphere xyz
constexpr uint32_t kCo_Radius     = 0x18;   // PblSphere mCollisionSphere.w
constexpr uint32_t kCo_Radius2d   = 0x1C;   // float m2dRadius
constexpr uint32_t kCo_Aabb       = 0x54;   // PblBox: min xyz, then max xyz at +0x60
constexpr uint32_t kCo_Matrix     = 0xE4;   // PblMatrix mMatrix; translation row at +0x114

// TreeGridStack::mSphere[], 16 bytes a sphere from +0x40: centre at
// +0x40 + i * 0x10, radius at +0x4C + i * 0x10 (RecalculateAABB, Steam 0x004E1231).
constexpr uint32_t kStack_Spheres = 0x40;
constexpr uint32_t kStack_Stride  = 0x10;

constexpr float kStockRadius = 3.0f;
constexpr int   kMaxFeet     = 6;   // UpdateAcklayFoleyFX's six-bone loop

template <class T>
T& at(uint8_t* base, uint32_t off)
{
   return *reinterpret_cast<T*>(base + off);
}
template <class T>
const T& at(const uint8_t* base, uint32_t off)
{
   return *reinterpret_cast<const T*>(base + off);
}

// ---------------------------------------------------------------------------
// The ODF properties, per class
// ---------------------------------------------------------------------------

enum : uint8_t {
   kOffBuff      = 1u << 0,
   kOffRoll      = 1u << 1,
   kOffPush      = 1u << 2,
   kOffTilt      = 1u << 3,
   kOffFootsteps = 1u << 4,
};

// Storage for one GameSound of either build (Layout::gameSoundSize bytes used):
// release keeps an id and a flag (SetID writes [this] and [this+4]); the debug
// build is 0x14 bytes. Only ever touched through the game's own ctor and SetID.
struct GameSound {
   alignas(4) uint8_t bytes[0x14];
};

struct Cfg {
   uint8_t  off = 0;

   bool     hasRadius = false;
   float    radius    = kStockRadius;
   bool     hasOffset = false;
   float    offset[3] = {};
   bool     hasStop   = false;
   float    stopSq    = 0.0f;   // AcklayStopDistance squared

   uint8_t  boneCount      = 0;   // 0 = stock bones
   bool     bonesInherited = false;
   uint32_t bones[kMaxFeet] = {};
   bool     hasFootHeight = false;
   float    footHeight    = 0.0f;
   bool     hasLift       = false;
   float    lift          = 0.0f;
   bool     hasSound[kMaxFeet]  = {};
   char     sound[kMaxFeet][64] = {};
   GameSound gs[kMaxFeet]       = {};
   bool     built[kMaxFeet]     = {};

   bool custom_footsteps() const
   {
      if (boneCount || hasFootHeight || hasLift) return true;
      for (bool s : hasSound)
         if (s) return true;
      return false;
   }
};

std::unordered_map<const void*, Cfg> s_cfg;

constexpr uint32_t kBuffImmune      = pbl_hash("AcklayBuffImmune");
constexpr uint32_t kNoRoll          = pbl_hash("AcklayNoRoll");
constexpr uint32_t kPushImmune      = pbl_hash("AcklayPushImmune");
constexpr uint32_t kTerrainTilt     = pbl_hash("AcklayTerrainTilt");
constexpr uint32_t kFootsteps       = pbl_hash("AcklayFootsteps");
constexpr uint32_t kCollisionRadius = pbl_hash("AcklayCollisionRadius");
constexpr uint32_t kCollisionOffset = pbl_hash("AcklayCollisionOffset");
constexpr uint32_t kStopDistance    = pbl_hash("AcklayStopDistance");
constexpr uint32_t kFootBone        = pbl_hash("AcklayFootBone");
constexpr uint32_t kFootHeight      = pbl_hash("AcklayFootHeight");
constexpr uint32_t kFootLiftHeight  = pbl_hash("AcklayFootLiftHeight");
constexpr uint32_t kFootstepSound[kMaxFeet] = {
   pbl_hash("AcklayFootstepSound0"), pbl_hash("AcklayFootstepSound1"),
   pbl_hash("AcklayFootstepSound2"), pbl_hash("AcklayFootstepSound3"),
   pbl_hash("AcklayFootstepSound4"), pbl_hash("AcklayFootstepSound5"),
};

uint8_t switch_bit(uint32_t hash)
{
   switch (hash) {
   case kBuffImmune:  return kOffBuff;
   case kNoRoll:      return kOffRoll;
   case kPushImmune:  return kOffPush;
   case kTerrainTilt: return kOffTilt;
   case kFootsteps:   return kOffFootsteps;
   default:           return 0;
   }
}

int sound_index(uint32_t hash)
{
   for (int i = 0; i < kMaxFeet; ++i)
      if (hash == kFootstepSound[i]) return i;
   return -1;
}

bool parse_float(const char* value, float* out)
{
   if (!value) return false;
   char* end = nullptr;
   const float f = std::strtof(value, &end);
   if (end == value || !std::isfinite(f)) return false;
   *out = f;
   return true;
}

bool on_property(void* cls, uint32_t hash, const char* value)
{
   const uint8_t bit = switch_bit(hash);
   const int     snd = bit ? -1 : sound_index(hash);
   if (!bit && snd < 0 && hash != kCollisionRadius && hash != kCollisionOffset && hash != kStopDistance &&
       hash != kFootBone && hash != kFootHeight && hash != kFootLiftHeight)
      return false;
   if (!cls) return true;

   Cfg& c = s_cfg[cls];
   if (bit) {
      if (value && std::atoi(value) == 0)
         c.off |= bit;
      else
         c.off &= (uint8_t)~bit;
   } else if (snd >= 0) {
      c.hasSound[snd] = value && *value;
      strncpy_s(c.sound[snd], value ? value : "", _TRUNCATE);
      c.built[snd] = false;
   } else if (hash == kCollisionRadius) {
      float r = 0.0f;
      c.hasRadius = parse_float(value, &r) && r > 0.0f;
      c.radius    = c.hasRadius ? r : kStockRadius;
   } else if (hash == kCollisionOffset) {
      float v[3] = {};
      const int n = value ? sscanf_s(value, "%f %f %f", &v[0], &v[1], &v[2]) : 0;
      c.hasOffset = n == 1 || n == 3;
      c.offset[0] = n == 3 ? v[0] : 0.0f;
      c.offset[1] = n == 3 ? v[1] : (n == 1 ? v[0] : 0.0f);
      c.offset[2] = n == 3 ? v[2] : 0.0f;
   } else if (hash == kStopDistance) {
      float d = 0.0f;
      c.hasStop = parse_float(value, &d) && d >= 0.0f;
      c.stopSq  = c.hasStop ? d * d : 0.0f;
   } else if (hash == kFootBone) {
      // The first line in this class's own ODF replaces the inherited list.
      if (c.bonesInherited) {
         c.boneCount      = 0;
         c.bonesInherited = false;
      }
      const uint32_t bone = pbl_temp_hash(value);
      if (bone && c.boneCount < kMaxFeet) c.bones[c.boneCount++] = bone;
   } else if (hash == kFootHeight) {
      c.hasFootHeight = parse_float(value, &c.footHeight);
   } else if (hash == kFootLiftHeight) {
      c.hasLift = parse_float(value, &c.lift);
   }
   return true;   // no stock SetProperty knows them
}

void on_derive(const void* parent, void* child)
{
   if (s_cfg.empty()) return;
   auto it = parent ? s_cfg.find(parent) : s_cfg.end();
   if (it == s_cfg.end()) {
      s_cfg.erase(child);
      return;
   }
   Cfg c = it->second;   // copied first: inserting may rehash
   c.bonesInherited = true;
   s_cfg[child] = c;
}

const Cfg* find_cfg(const void* cls)
{
   if (s_cfg.empty() || !cls) return nullptr;
   auto it = s_cfg.find(cls);
   return it == s_cfg.end() ? nullptr : &it->second;
}

bool is_off(const void* cls, uint8_t bit)
{
   const Cfg* c = find_cfg(cls);
   return c && (c->off & bit);
}

// ---------------------------------------------------------------------------
// Gates: each replaces a stock TEST/CMP whose Jcc reads ZF
// ---------------------------------------------------------------------------

// Which register each gate's shim hands over differs by build; what it points to
// does not.
enum : int {
   kGateBuff = 0,   // the class (EAX)
   kGateRoll = 1,   // the class (release EAX, modtools EDX)
   kGatePush = 2,   // the soldier (release ESI, modtools EDI)
   kGateTilt = 3,   // the Controllable sub-object (release EDI, modtools EBX)
};

// Nonzero where the stock test would have found an Acklay feature active.
int __cdecl gate_eval(int which, const uint8_t* p)
{
   if (!p) return 0;
   switch (which) {
   case kGateBuff:
   case kGateRoll:
      if (!(at<uint8_t>(p, L->classAcklayByte) & kClass_AcklayMask)) return 0;
      return !is_off(p, which == kGateBuff ? kOffBuff : kOffRoll);
   case kGatePush:
      if (!at<void*>(p, L->soldierAcklayData)) return 0;
      return !is_off(at<void*>(p, L->soldierClass), kOffPush);
   case kGateTilt:
      if (!(at<uint8_t>(p, L->ctlFlags) & kFlagGrounded)) return 0;
      return !is_off(at<void*>(p, L->ctlClass), kOffTilt);
   default:
      return 0;
   }
}

// Entered from a per-site shim with [esp] = gate id, [esp+4] = the register the
// stock test read, [esp+8] = the return into the site. Every register, EFLAGS
// aside, and XMM0-7 come back as they were (BuffOffense has its timer in XMM1);
// ZF = !active, so a JNZ is taken and a JZ falls through when the feature is on.
__declspec(naked) void gate_common()
{
   __asm {
      pushad
      sub    esp, 0x80
      movups [esp + 0x00], xmm0
      movups [esp + 0x10], xmm1
      movups [esp + 0x20], xmm2
      movups [esp + 0x30], xmm3
      movups [esp + 0x40], xmm4
      movups [esp + 0x50], xmm5
      movups [esp + 0x60], xmm6
      movups [esp + 0x70], xmm7
      push   dword ptr [esp + 0xA4]   // the register
      push   dword ptr [esp + 0xA4]   // the gate id (moved up by the first push)
      call   gate_eval
      add    esp, 8
      movups xmm0, [esp + 0x00]
      movups xmm1, [esp + 0x10]
      movups xmm2, [esp + 0x20]
      movups xmm3, [esp + 0x30]
      movups xmm4, [esp + 0x40]
      movups xmm5, [esp + 0x50]
      movups xmm6, [esp + 0x60]
      movups xmm7, [esp + 0x70]
      lea    esp, [esp + 0x80]        // LEA: leaves the flags alone
      test   eax, eax
      popad
      lea    esp, [esp + 8]           // drop the id and the register
      ret
   }
}

__declspec(naked) void shim_buff()
{
   __asm {
      push eax
      push 0   // kGateBuff
      jmp  gate_common
   }
}
__declspec(naked) void shim_roll()
{
   __asm {
      push eax
      push 1   // kGateRoll
      jmp  gate_common
   }
}
__declspec(naked) void shim_push()
{
   __asm {
      push esi
      push 2   // kGatePush
      jmp  gate_common
   }
}
__declspec(naked) void shim_tilt()
{
   __asm {
      push edi
      push 3   // kGateTilt
      jmp  gate_common
   }
}

// Modtools: the same gates on other registers.
__declspec(naked) void shim_roll_mt()
{
   __asm {
      push edx
      push 1   // kGateRoll
      jmp  gate_common
   }
}
__declspec(naked) void shim_push_mt()
{
   __asm {
      push edi
      push 2   // kGatePush
      jmp  gate_common
   }
}
__declspec(naked) void shim_tilt_mt()
{
   __asm {
      push ebx
      push 3   // kGateTilt
      jmp  gate_common
   }
}

// ---------------------------------------------------------------------------
// Check sphere: EntitySoldier::RecalculateAABB
// ---------------------------------------------------------------------------

using RecalculateFn = void(__fastcall*)(uint8_t* self, void* edx);
RecalculateFn s_recalculate = nullptr;

void __fastcall hooked_RecalculateAABB(uint8_t* co, void* edx)
{
   s_recalculate(co, edx);
   if (!at<void*>(co, L->soldierAcklayData - kCo_Base)) return;
   const Cfg* c = find_cfg(at<void*>(co, L->soldierClass - kCo_Base));
   if (!c || (!c->hasRadius && !c->hasOffset)) return;

   // The stock Acklay branch put the centre at the translation and the radius
   // at 3; both are replaced, with the box rebuilt as a cube about the centre.
   const float* m = &at<float>(co, kCo_Matrix);   // rows of 4: x, y, z, translation
   float center[3];
   for (int i = 0; i < 3; ++i)
      center[i] = m[12 + i] + m[0 + i] * c->offset[0] + m[4 + i] * c->offset[1] + m[8 + i] * c->offset[2];
   const float r = c->hasRadius ? c->radius : at<float>(co, kCo_Radius);

   float* sphere = &at<float>(co, kCo_Center);
   sphere[0] = center[0];
   sphere[1] = center[1];
   sphere[2] = center[2];
   at<float>(co, kCo_Radius)   = r;
   at<float>(co, kCo_Radius2d) = r;
   if (uint8_t* stack = at<uint8_t*>(co, kCo_StackPtr)) {
      float* s = &at<float>(stack, kStack_Spheres + (uint32_t)at<int>(co, kCo_StackIdx) * kStack_Stride);
      s[0] = center[0];
      s[1] = center[1];
      s[2] = center[2];
      s[3] = r;
   }
   float* box = &at<float>(co, kCo_Aabb);
   for (int i = 0; i < 3; ++i) {
      box[i]     = center[i] - r;
      box[i + 3] = center[i] + r;
   }
}

// ---------------------------------------------------------------------------
// Melee stop: AttackPatterns::DoMelee, Acklay branch
// ---------------------------------------------------------------------------

constexpr float    kStockMeleeFactor = 2.25f;   // (1.5 x radius) squared, per radius squared
constexpr uint32_t kVt_GetEntity     = 0x1C;    // GameObject vtable: Entity* GetEntity(), thiscall

using GetEntityFn = uint8_t*(__fastcall*)(void* self, void* edx);

// The squared distance within which an Acklay AI holds instead of closing in;
// it replaces the stock `radius * 2.25 * radius`.
float __cdecl melee_stop_sq(void* gameObject, float radius)
{
   const float stock = radius * kStockMeleeFactor * radius;
   if (!gameObject || s_cfg.empty()) return stock;
   const auto get_entity = (*static_cast<GetEntityFn* const*>(gameObject))[kVt_GetEntity / 4];
   uint8_t* soldier = get_entity(gameObject, nullptr);
   if (!soldier) return stock;
   const Cfg* c = find_cfg(at<void*>(soldier, L->soldierClass));
   return c && c->hasStop ? c->stopSq : stock;
}

// Modtools, x87: called in place of `FLD ST0 / FMUL ST1 / FMUL [2.25]`, which
// leaves radius * radius * 2.25 on top of the radius. The FPU comes in holding
// only the radius (DoMelee stored the squared distance just before) and must
// leave with the stop distance squared on top of it. The radius is popped
// around the call so C code sees an empty x87 stack. EDI is the game object.
__declspec(naked) void shim_melee_mt()
{
   __asm {
      pushad
      sub    esp, 0x80
      movups [esp + 0x00], xmm0
      movups [esp + 0x10], xmm1
      movups [esp + 0x20], xmm2
      movups [esp + 0x30], xmm3
      movups [esp + 0x40], xmm4
      movups [esp + 0x50], xmm5
      movups [esp + 0x60], xmm6
      movups [esp + 0x70], xmm7
      sub    esp, 4
      fstp   dword ptr [esp]          // the radius, off the FPU
      push   dword ptr [esp]          // radius
      push   edi                      // GetMe()->GetGameObject()
      call   melee_stop_sq            // ST0 = stop distance squared
      add    esp, 8
      fld    dword ptr [esp]          // ST0 = radius, ST1 = stop
      fxch   st(1)                    // ST0 = stop, ST1 = radius
      add    esp, 4
      movups xmm0, [esp + 0x00]
      movups xmm1, [esp + 0x10]
      movups xmm2, [esp + 0x20]
      movups xmm3, [esp + 0x30]
      movups xmm4, [esp + 0x40]
      movups xmm5, [esp + 0x50]
      movups xmm6, [esp + 0x60]
      movups xmm7, [esp + 0x70]
      add    esp, 0x80
      popad
      ret
   }
}

// Called in place of `MOVSS XMM1,[EBP-0x10] / MULSS XMM1,[2.25]`; the second
// `MULSS XMM1,[EBP-0x10]` is NOPed, so XMM1 must come back as the whole squared
// distance. EBP is DoMelee's frame ([EBP-0x10] the radius), ESI the game object.
// Every register and XMM0/XMM2-7 come back as they were (XMM0 and XMM2 hold the
// distance terms); the x87 stack is empty at the site and is left empty.
__declspec(naked) void shim_melee()
{
   __asm {
      pushad
      sub    esp, 0x80
      movups [esp + 0x00], xmm0
      movups [esp + 0x10], xmm1
      movups [esp + 0x20], xmm2
      movups [esp + 0x30], xmm3
      movups [esp + 0x40], xmm4
      movups [esp + 0x50], xmm5
      movups [esp + 0x60], xmm6
      movups [esp + 0x70], xmm7
      push   dword ptr [ebp - 0x10]   // radius
      push   esi                      // GetMe()->GetGameObject()
      call   melee_stop_sq
      add    esp, 8
      fstp   dword ptr [esp + 0x10]   // into the saved XMM1's low lane
      movups xmm0, [esp + 0x00]
      movups xmm1, [esp + 0x10]
      movups xmm2, [esp + 0x20]
      movups xmm3, [esp + 0x30]
      movups xmm4, [esp + 0x40]
      movups xmm5, [esp + 0x50]
      movups xmm6, [esp + 0x60]
      movups xmm7, [esp + 0x70]
      add    esp, 0x80
      popad
      ret
   }
}

// ---------------------------------------------------------------------------
// Footsteps: EntitySoldier::UpdateAcklayFoleyFX, driven by data
// ---------------------------------------------------------------------------

// The values UpdateAcklayFoleyFX now reads in place of its own.
uint32_t s_bones[kMaxFeet];
float    s_footHeight;
float    s_liftHeight;

// Stock values, read from the exe before its operands are redirected.
uint32_t s_stockBones[kMaxFeet];
float    s_stockFootHeight;
float    s_stockLiftHeight;

// Step rate. Stock arms a foot when it rises, and plays it when it falls, more
// than 0.01 since the last call. There is one call per rendered frame, so a foot
// had to move 0.3 m/s at 30 fps but 1.44 m/s at 144 fps, and slow plants went
// quiet at high frame rates (the walker footstep bug, see walker_footstep_fix).
// Both compares read s_stepRate instead, the stock 0.01 scaled by the frame
// time, so the speed a foot needs is the 30 fps one at any frame rate.
constexpr float kStockStepFps = 30.0f;
float           s_stockStepRate;
float           s_stepRate;
const float*    s_frameTime = nullptr;   // GameLoop::sClientDeltaTime

void update_step_rate()
{
   if (!s_frameTime) return;
   const float dt = *s_frameTime;
   // Zero while paused, when the pose does not move either: keep the last rate.
   if (dt > 0.0f) s_stepRate = s_stockStepRate * kStockStepFps * dt;
}

// The two loop-count immediates (`CMP ESI,0x18` over bones * 4 while looking the
// bones up, `CMP ESI,6` over the feet) and what they hold now.
uint8_t* s_lookupCountImm = nullptr;
uint8_t* s_footCountImm   = nullptr;
int      s_count          = kMaxFeet;

// During one call: the class's config (null on the stock path) and, for each
// foot the stock loop walks, the configured slot it came from.
const Cfg* s_cur = nullptr;
uint8_t    s_slot[kMaxFeet];

using FoleyFn = void(__fastcall*)(uint8_t* self, void* edx, const void* pose, const void* world);
FoleyFn s_foley = nullptr;

// The pose lookup the stock function calls: cdecl(pose + 4, 0x100, joint hash).
using PoseFindFn = const void*(__cdecl*)(const void* poseData, int arg, uint32_t hash);
PoseFindFn s_poseFind = nullptr;

using SetIdFn = void(__fastcall*)(GameSound* self, void* edx, const char* name, int a, int b);
SetIdFn s_setId = nullptr;

// Modtools only: GameSound::GameSound(bool link), thiscall, RET 4. With false it
// fills the 0x14 bytes without joining the engine's global sound list, which
// this file's sounds stay out of: they live in s_cfg and can be freed.
using GameSoundCtorFn = GameSound*(__fastcall*)(GameSound* self, void* edx, int link);
GameSoundCtorFn s_gsCtor = nullptr;

// Modtools only: the GameSound::Play the foley loop calls, reached through
// shim_play_mt (below) once ECX holds this file's pick.
void* s_play = nullptr;

void set_count(int n)
{
   if (n == s_count) return;
   const uint8_t lookup = (uint8_t)(n * 4);
   const uint8_t feet   = (uint8_t)n;
   protected_write(s_lookupCountImm, &lookup, 1);
   protected_write(s_footCountImm, &feet, 1);
   s_count = n;
}

void use_stock()
{
   std::memcpy(s_bones, s_stockBones, sizeof(s_bones));
   s_footHeight = s_stockFootHeight;
   s_liftHeight = s_stockLiftHeight;
   for (int i = 0; i < kMaxFeet; ++i) s_slot[i] = (uint8_t)i;
   set_count(kMaxFeet);
   s_cur = nullptr;
}

void __fastcall hooked_foley(uint8_t* self, void* edx, const void* pose, const void* world)
{
   const Cfg* c = find_cfg(at<void*>(self, L->soldierClass));
   if (c && (c->off & kOffFootsteps)) return;
   update_step_rate();
   if (!c || !c->custom_footsteps() || !pose) {
      use_stock();
      s_foley(self, edx, pose, world);
      return;
   }

   // Stock dereferences every bone it looks up past the first, so only bones
   // this pose has are handed to it; each keeps its configured slot for its sound.
   const uint32_t* bones = c->boneCount ? c->bones : s_stockBones;
   const int       n     = c->boneCount ? c->boneCount : kMaxFeet;
   const void*     data  = static_cast<const uint8_t*>(pose) + 4;
   int m = 0;
   for (int i = 0; i < n; ++i) {
      if (!s_poseFind(data, 0x100, bones[i])) continue;
      s_bones[m] = bones[i];
      s_slot[m]  = (uint8_t)i;
      ++m;
   }
   if (m == 0) return;
   for (int i = m; i < kMaxFeet; ++i) s_bones[i] = s_bones[0];

   s_footHeight = c->hasFootHeight ? c->footHeight : s_stockFootHeight;
   s_liftHeight = c->hasLift ? c->lift : s_stockLiftHeight;
   set_count(m);
   s_cur = c;
   s_foley(self, edx, pose, world);
   s_cur = nullptr;
}

// The sound for foot i, in place of `&mAcklayData->mFootSound[i & 1]`.
GameSound* __cdecl pick_sound(uint8_t* soldier, int i)
{
   uint8_t* stock = at<uint8_t*>(soldier, L->soldierAcklayData);
   const int slot = (i >= 0 && i < kMaxFeet) ? s_slot[i] : i;
   if (s_cur && slot >= 0 && slot < kMaxFeet && s_cur->hasSound[slot]) {
      Cfg* c = const_cast<Cfg*>(s_cur);
      if (!c->built[slot]) {
         if (s_gsCtor) s_gsCtor(&c->gs[slot], nullptr, 0);
         s_setId(&c->gs[slot], nullptr, c->sound[slot], 0, 0);
         c->built[slot] = true;
      }
      return &c->gs[slot];
   }
   return reinterpret_cast<GameSound*>(stock + (slot & 1) * L->gameSoundSize);
}

// Replaces `MOV EAX,[EDI+0x448] / MOV ECX,ESI / AND ECX,1 / LEA ECX,[EAX+ECX*8]`
// (EDI the soldier, ESI the foot) just before GameSound::Play: ECX = the sound.
// EAX and EDX are dead there, and Play's call clobbers XMM anyway.
__declspec(naked) void shim_pick_sound()
{
   __asm {
      push esi
      push edi
      call pick_sound
      add  esp, 8
      mov  ecx, eax
      ret
   }
}

// Modtools: the pick there is spread over unrelated instructions, so the CALL to
// GameSound::Play is taken instead. Entered with Play's arguments pushed, EBX
// the soldier and ESI the foot, and the FPU empty; ECX becomes the sound and
// Play runs with the foley loop's own return address.
__declspec(naked) void shim_play_mt()
{
   __asm {
      push eax
      push edx
      push esi
      push ebx
      call pick_sound
      add  esp, 8
      mov  ecx, eax
      pop  edx
      pop  eax
      jmp  dword ptr [s_play]
   }
}

// ---------------------------------------------------------------------------
// Install
// ---------------------------------------------------------------------------

bool match(const uint8_t* code, const char* bytes, const char* mask)
{
   for (size_t i = 0; mask[i]; ++i)
      if (mask[i] == 'x' && code[i] != static_cast<uint8_t>(bytes[i])) return false;
   return true;
}

bool guard(const uint8_t* code, uintptr_t va, const char* what, const char* bytes, const char* mask)
{
   if (match(code, bytes, mask)) return true;
   install_log("[AcklayFeatures] skipped %s: unexpected code at 0x%08X", what, (unsigned)va);
   return false;
}

const uint8_t* call_target(const uint8_t* call)
{
   int32_t rel;
   std::memcpy(&rel, call + 1, 4);
   return call + 5 + rel;
}

// Modtools is linked incrementally: most calls land on a `JMP rel32` thunk.
// Follows those to the function body; release code returns unchanged.
const uint8_t* follow_thunks(const uint8_t* p)
{
   for (int i = 0; i < 4 && *p == 0xE9; ++i) p = call_target(p);
   return p;
}

bool is_modtools()
{
   return g_build == GameBuild::Modtools;
}

// Every byte this file changes, for uninstall.
struct Patch {
   uint8_t* at;
   uint8_t  orig[16];
   uint8_t  len;
};
constexpr int kMaxPatches = 24;
Patch s_patches[kMaxPatches];
int   s_numPatches = 0;

void remember(uint8_t* p, size_t len)
{
   if (s_numPatches == kMaxPatches) return;
   Patch& r = s_patches[s_numPatches++];
   r.at  = p;
   r.len = (uint8_t)len;
   std::memcpy(r.orig, p, len);
}

template <class T>
void patch_call(uint8_t* p, T* target, size_t len)
{
   remember(p, len);
   x86::write_branch(p, x86::kCall, target, len);
}

void patch_disp(uint8_t* p, const void* target)
{
   remember(p, 4);
   const uint32_t v = (uint32_t)(uintptr_t)target;
   std::memcpy(p, &v, 4);
}

int install_gates(uintptr_t base, const GameAddrs* a)
{
   struct Site {
      uintptr_t   va;
      const char* what;
      const char* bytes;   // the stock test and its Jcc opcode
      const char* mask;
      void      (*shim)();
      size_t      len;     // bytes of the test the CALL replaces
   };
   int done = 0;
   auto patch = [&](const Site* sites, size_t n) {
      for (size_t i = 0; i < n; ++i) {
         const Site& s = sites[i];
         if (!s.va) continue;
         uint8_t* p = static_cast<uint8_t*>(resolve(base, s.va));
         if (!guard(p, s.va, s.what, s.bytes, s.mask)) continue;
         patch_call(p, s.shim, s.len);
         ++done;
      }
   };

   if (is_modtools()) {
      static const char kClassTest[] = "\xF6\x80\xBC\x08\x00\x00\x20\x75";   // TEST [EAX+0x8BC],0x20 / JNZ
      const Site sites[] = {
         {a->acklay_gate_buff_offense, "BuffOffense", kClassTest, "xxxxxxxx", shim_buff, 7},
         {a->acklay_gate_buff_defense, "BuffDefense", kClassTest, "xxxxxxxx", shim_buff, 7},
         {a->acklay_gate_buff_health, "BuffHealth", kClassTest, "xxxxxxxx", shim_buff, 7},
         {a->acklay_gate_debuff_damage, "DebuffDamage", kClassTest, "xxxxxxxx", shim_buff, 7},
         {a->acklay_gate_buff_timers, "UpdateBuffTimers", kClassTest, "xxxxxxxx", shim_buff, 7},
         // TEST [EDX+0x8BC],0x20 / JNZ
         {a->acklay_gate_roll, "UpdateIndirect roll", "\xF6\x82\xBC\x08\x00\x00\x20\x75", "xxxxxxxx",
          shim_roll_mt, 7},
         // MOV EAX,[EDI+0x460] / TEST EAX,EAX / JNZ rel32 (EAX is dead after it)
         {a->acklay_gate_push, "ApplyPush", "\x8B\x87\x60\x04\x00\x00\x85\xC0\x0F\x85", "xxxxxxxxxx",
          shim_push_mt, 8},
         // TEST BYTE [EBX+0x7A4],2 / JZ rel32
         {a->acklay_gate_tilt, "Update terrain tilt", "\xF6\x83\xA4\x07\x00\x00\x02\x0F\x84", "xxxxxxxxx",
          shim_tilt_mt, 7},
      };
      patch(sites, sizeof(sites) / sizeof(sites[0]));
   } else {
      static const char kClassTest[] = "\xF6\x80\xC8\x06\x00\x00\x20\x75";   // TEST [EAX+0x6C8],0x20 / JNZ
      const Site sites[] = {
         {a->acklay_gate_buff_offense, "BuffOffense", kClassTest, "xxxxxxxx", shim_buff, 7},
         {a->acklay_gate_buff_defense, "BuffDefense", kClassTest, "xxxxxxxx", shim_buff, 7},
         {a->acklay_gate_buff_health, "BuffHealth", kClassTest, "xxxxxxxx", shim_buff, 7},
         {a->acklay_gate_debuff_damage, "DebuffDamage", kClassTest, "xxxxxxxx", shim_buff, 7},
         {a->acklay_gate_buff_timers, "UpdateBuffTimers", kClassTest, "xxxxxxxx", shim_buff, 7},
         {a->acklay_gate_roll, "UpdateIndirect roll", kClassTest, "xxxxxxxx", shim_roll, 7},
         // CMP [ESI+0x448],0 / JNZ rel32
         {a->acklay_gate_push, "ApplyPush", "\x83\xBE\x48\x04\x00\x00\x00\x0F\x85", "xxxxxxxxx", shim_push, 7},
         // TEST BYTE [EDI+0x794],2 / JZ rel32
         {a->acklay_gate_tilt, "Update terrain tilt", "\xF6\x87\x94\x07\x00\x00\x02\x0F\x84", "xxxxxxxxx",
          shim_tilt, 7},
      };
      patch(sites, sizeof(sites) / sizeof(sites[0]));
   }
   return done;
}

bool install_bounds(uintptr_t base, const GameAddrs* a)
{
   if (!a->soldier_recalculate_aabb) return false;
   // The prologue up to the mAcklayData test, which also pins the sub-object
   // layout the offsets above assume. Release: PUSH EBP / MOV EBP,ESP /
   // SUB ESP,0x18 / PUSH ESI / MOV ESI,ECX / PUSH EDI / CMP [ESI+0x43C],0.
   // Modtools: SUB ESP,0x24 / PUSH ESI / MOV ESI,ECX / MOV EAX,[ESI+0x454] /
   // TEST EAX,EAX / JZ rel32.
   const auto* code = static_cast<const uint8_t*>(resolve(base, a->soldier_recalculate_aabb));
   const bool ok = is_modtools()
                      ? guard(code, a->soldier_recalculate_aabb, "RecalculateAABB",
                              "\x83\xEC\x24\x56\x8B\xF1\x8B\x86\x54\x04\x00\x00\x85\xC0\x0F\x84",
                              "xxxxxxxxxxxxxxxx")
                      : guard(code, a->soldier_recalculate_aabb, "RecalculateAABB",
                              "\x55\x8B\xEC\x83\xEC\x18\x56\x8B\xF1\x57\x83\xBE\x3C\x04\x00\x00\x00",
                              "xxxxxxxxxxxxxxxxx");
   if (!ok) return false;

   s_recalculate = reinterpret_cast<RecalculateFn>(resolve(base, a->soldier_recalculate_aabb));
   DetourTransactionBegin();
   DetourUpdateThread(GetCurrentThread());
   const LONG r = DetourAttach(&(PVOID&)s_recalculate, hooked_RecalculateAABB);
   if (r != NO_ERROR || DetourTransactionCommit() != NO_ERROR) {
      if (r != NO_ERROR) DetourTransactionAbort();
      s_recalculate = nullptr;
      install_log("[AcklayFeatures] skipped RecalculateAABB: detouring failed (%ld)", (long)r);
      return false;
   }
   return true;
}

// UpdateAcklayFoleyFX, per build: each operand this file redirects, as an
// offset to the instruction plus where in it the operand sits.
struct Operand {
   uint32_t    off;
   uint8_t     at;      // operand (disp32 or imm8) offset within the instruction
   const char* bytes;   // the instruction's opcode bytes, checked
   const char* mask;
};
struct FoleyMap {
   const char*    prologue;
   const char*    prologueMask;
   Operand        boneTable;     // the stock bone table's address
   Operand        poseFind;      // CALL pose lookup
   Operand        lookupCount;   // CMP ESI,0x18
   const Operand* heights;       // every read of the 2.5 foot height
   int            numHeights;
   Operand        lift;          // the 0.1 lift threshold
   const Operand* rates;         // every read of the 0.01 step rate
   int            numRates;
   Operand        footCount;     // CMP ESI,6
   // Release: the 14-byte pick, replaced. Modtools: the pick is spread over
   // unrelated instructions, so the CALL to Play after it is taken instead.
   Operand        pick;
   bool           pickIsPlayCall;
   // AcklayData::AcklayData: its prologue, CALL GameSound::SetID and (modtools)
   // CALL GameSound::GameSound.
   const char*    ctorPrologue;
   const char*    ctorPrologueMask;
   uint32_t       ctorSetId;
   uint32_t       ctorGsCtor;    // 0 = none
};

// Steam 0x004E8540 (GOG the same).
const Operand kReleaseHeights[] = {
   {0xB9, 4, "\xF3\x0F\x5C\x05", "xxxx"},    // SUBSS XMM0,[2.5]   elevation
   {0x15B, 4, "\xF3\x0F\x10\x1D", "xxxx"},   // MOVSS XMM3,[2.5]   water test point
   {0x222, 4, "\xF3\x0F\x5C\x05", "xxxx"},   // SUBSS XMM0,[2.5]   water depth
};
// Loaded once into XMM2, which both the rise and the fall compare.
const Operand kReleaseRates[] = {
   {0x25E, 4, "\xF3\x0F\x10\x15", "xxxx"},   // MOVSS XMM2,[0.01]
};
const FoleyMap kFoleyRelease = {
   "\x55\x8B\xEC\x83\xE4\xF0\x81\xEC\xF8\x00\x00\x00\x56\x57\x8B\xF9", "xxxxxxxxxxxxxxxx",
   {0x40, 2, "\xFF\xB6", "xx"},              // PUSH [ESI+table]
   {0x4C, 1, "\xE8", "x"},
   {0x5B, 2, "\x83\xFE\x18", "xxx"},
   kReleaseHeights, 3,
   {0x283, 3, "\x0F\x2F\x05", "xxx"},        // COMISS XMM0,[0.1]
   kReleaseRates, 1,
   {0x3C9, 2, "\x83\xFE\x06", "xxx"},
   // MOV EAX,[EDI+0x448] / MOV ECX,ESI / AND ECX,1 / LEA ECX,[EAX+ECX*8]
   {0x2F8, 0, "\x8B\x87\x48\x04\x00\x00\x8B\xCE\x83\xE1\x01\x8D\x0C\xC8", "xxxxxxxxxxxxxx"},
   false,
   "\x55\x8B\xEC\x6A\xFF\x68", "xxxxxx", 0xC8, 0,
};

// Modtools 0x0052DDB0, x87. Its water test point scales a vector by 2.5 one
// component at a time, so the height is read five times.
const Operand kModtoolsHeights[] = {
   {0xB8, 2, "\xD8\x25", "xx"},    // FSUB [2.5]   elevation
   {0x1A4, 2, "\xD8\x0D", "xx"},   // FMUL [2.5]   water test point x
   {0x1CA, 2, "\xD8\x0D", "xx"},   //              y
   {0x1E0, 2, "\xD8\x0D", "xx"},   //              z
   {0x26A, 2, "\xD8\x25", "xx"},   // FSUB [2.5]   water depth
};
const Operand kModtoolsRates[] = {
   {0x2AD, 2, "\xD8\x1D", "xx"},   // FCOMP [0.01]   rise
   {0x30D, 2, "\xD8\x1D", "xx"},   // FCOMP [0.01]   fall
};
const FoleyMap kFoleyModtools = {
   "\x55\x8B\xEC\x83\xE4\xF0\x81\xEC\x74\x01\x00\x00\x53\x8B\xD9", "xxxxxxxxxxxxxxx",
   {0x40, 2, "\x8B\x86", "xx"},              // MOV EAX,[ESI+table]
   {0x4D, 1, "\xE8", "x"},
   {0x5F, 2, "\x83\xFE\x18", "xxx"},
   kModtoolsHeights, 5,
   {0x2C0, 2, "\xD8\x1D", "xx"},             // FCOMP [0.1]
   kModtoolsRates, 2,
   {0x431, 2, "\x83\xFE\x06", "xxx"},
   // MOV ECX,[EBX+0x460] ... LEA ECX,[ECX+EAX*4] / CALL GameSound::Play; the
   // first and last of the pick are checked with the CALL.
   {0x362, 0, "\xE8", "x"},
   true,
   "\x53\x56\x8B\xF1\x57", "xxxxx", 0x96, 0x14,
};

bool install_footsteps(uintptr_t base, const GameAddrs* a)
{
   if (!a->acklay_foley_fx || !a->acklay_foley_fx_call || !a->acklay_data_ctor) return false;
   uint8_t* fn   = static_cast<uint8_t*>(resolve(base, a->acklay_foley_fx));
   uint8_t* call = static_cast<uint8_t*>(resolve(base, a->acklay_foley_fx_call));
   uint8_t* ctor = static_cast<uint8_t*>(resolve(base, a->acklay_data_ctor));
   const uintptr_t va = a->acklay_foley_fx;
   const FoleyMap& f  = is_modtools() ? kFoleyModtools : kFoleyRelease;

   auto check = [&](const Operand& o) {
      return guard(fn + o.off, va + o.off, "UpdateAcklayFoleyFX", o.bytes, o.mask);
   };
   if (!guard(fn, va, "UpdateAcklayFoleyFX", f.prologue, f.prologueMask) || !check(f.boneTable) ||
       !check(f.poseFind) || !check(f.lookupCount) || !check(f.lift) || !check(f.footCount) || !check(f.pick))
      return false;
   for (int i = 0; i < f.numHeights; ++i)
      if (!check(f.heights[i])) return false;
   for (int i = 0; i < f.numRates; ++i)
      if (!check(f.rates[i])) return false;
   if (f.pickIsPlayCall &&
       (!guard(fn + 0x342, va + 0x342, "UpdateAcklayFoleyFX pick", "\x8B\x8B\x60\x04\x00\x00", "xxxxxx") ||
        !guard(fn + 0x35F, va + 0x35F, "UpdateAcklayFoleyFX pick", "\x8D\x0C\x81", "xxx")))
      return false;
   // Every 2.5 read must name one constant, or they are not what this file thinks.
   uint32_t h0;
   std::memcpy(&h0, fn + f.heights[0].off + f.heights[0].at, 4);
   for (int i = 1; i < f.numHeights; ++i) {
      uint32_t h;
      std::memcpy(&h, fn + f.heights[i].off + f.heights[i].at, 4);
      if (h != h0) {
         install_log("[AcklayFeatures] skipped footsteps: UpdateAcklayFoleyFX height reads differ");
         return false;
      }
   }
   // Likewise the 0.01 step rate.
   uint32_t r0;
   std::memcpy(&r0, fn + f.rates[0].off + f.rates[0].at, 4);
   for (int i = 1; i < f.numRates; ++i) {
      uint32_t r;
      std::memcpy(&r, fn + f.rates[i].off + f.rates[i].at, 4);
      if (r != r0) {
         install_log("[AcklayFeatures] skipped footsteps: UpdateAcklayFoleyFX step rate reads differ");
         return false;
      }
   }
   if (!guard(call, a->acklay_foley_fx_call, "UpdateAcklayFoleyFX call", "\xE8", "x") ||
       follow_thunks(call_target(call)) != fn) {
      install_log("[AcklayFeatures] skipped footsteps: 0x%08X does not call UpdateAcklayFoleyFX",
                  (unsigned)a->acklay_foley_fx_call);
      return false;
   }
   if (!guard(ctor, a->acklay_data_ctor, "AcklayData ctor", f.ctorPrologue, f.ctorPrologueMask) ||
       !guard(ctor + f.ctorSetId, a->acklay_data_ctor + f.ctorSetId, "AcklayData ctor SetID", "\xE8", "x") ||
       (f.ctorGsCtor &&
        !guard(ctor + f.ctorGsCtor, a->acklay_data_ctor + f.ctorGsCtor, "AcklayData ctor GameSound", "\xE8", "x")))
      return false;

   // Called through, so taken from the code: right on any build that passes the checks.
   auto callee = [](const uint8_t* c) { return const_cast<uint8_t*>(follow_thunks(call_target(c))); };
   s_poseFind = reinterpret_cast<PoseFindFn>(callee(fn + f.poseFind.off));
   s_setId    = reinterpret_cast<SetIdFn>(callee(ctor + f.ctorSetId));
   s_gsCtor   = f.ctorGsCtor ? reinterpret_cast<GameSoundCtorFn>(callee(ctor + f.ctorGsCtor)) : nullptr;
   s_play     = f.pickIsPlayCall ? callee(fn + f.pick.off) : nullptr;

   // Stock values, through the operands about to be redirected.
   uint32_t table, lift;
   std::memcpy(&table, fn + f.boneTable.off + f.boneTable.at, 4);
   std::memcpy(&lift, fn + f.lift.off + f.lift.at, 4);
   std::memcpy(s_stockBones, reinterpret_cast<const void*>((uintptr_t)table), sizeof(s_stockBones));
   s_stockFootHeight = *reinterpret_cast<const float*>((uintptr_t)h0);
   s_stockLiftHeight = *reinterpret_cast<const float*>((uintptr_t)lift);
   s_stockStepRate   = *reinterpret_cast<const float*>((uintptr_t)r0);
   s_stepRate        = s_stockStepRate;
   use_stock();

   patch_disp(fn + f.boneTable.off + f.boneTable.at, s_bones);
   for (int i = 0; i < f.numHeights; ++i) patch_disp(fn + f.heights[i].off + f.heights[i].at, &s_footHeight);
   patch_disp(fn + f.lift.off + f.lift.at, &s_liftHeight);
   // Without the frame time the rate stays the stock 0.01 and nothing else changes.
   if (a->game_client_delta_time) {
      s_frameTime = static_cast<const float*>(resolve(base, a->game_client_delta_time));
      for (int i = 0; i < f.numRates; ++i) patch_disp(fn + f.rates[i].off + f.rates[i].at, &s_stepRate);
   } else {
      install_log("[AcklayFeatures] footsteps: no frame time on this build, step rate left stock");
   }
   if (f.pickIsPlayCall)
      patch_call(fn + f.pick.off, shim_play_mt, 5);
   else
      patch_call(fn + f.pick.off, shim_pick_sound, 14);
   s_lookupCountImm = fn + f.lookupCount.off + f.lookupCount.at;
   s_footCountImm   = fn + f.footCount.off + f.footCount.at;
   remember(s_lookupCountImm, 1);
   remember(s_footCountImm, 1);

   s_foley = reinterpret_cast<FoleyFn>(fn);
   patch_call(call, hooked_foley, 5);
   return true;
}

// Modtools: the stop test is x87, `FLD ST0 / FMUL ST1 / FMUL [2.25]` then
// `FLD [ESP+0xC] / FCOMPP` against the squared distance. The first three become
// a call to shim_melee_mt.
bool install_melee_modtools(uintptr_t base, const GameAddrs* a)
{
   if (!a->acklay_melee_branch || !a->acklay_melee_site) return false;
   const auto* branch = static_cast<const uint8_t*>(resolve(base, a->acklay_melee_branch));
   uint8_t*    site   = static_cast<uint8_t*>(resolve(base, a->acklay_melee_site));

   // MOV ECX,[EAX+0x460] / TEST ECX,ECX / JZ rel32: the mAcklayData test that opens the branch.
   if (!guard(branch, a->acklay_melee_branch, "DoMelee Acklay branch", "\x8B\x88\x60\x04\x00\x00\x85\xC9\x0F\x84",
              "xxxxxxxxxx") ||
       // FLD ST0 / FMUL ST1 / FMUL [abs] / FLD [ESP+0xC] / FCOMPP
       !guard(site, a->acklay_melee_site, "DoMelee melee stop",
              "\xD9\xC0\xD8\xC9\xD8\x0D\x00\x00\x00\x00\xD9\x44\x24\x0C\xDE\xD9", "xxxxxx????xxxxxx"))
      return false;
   uint32_t k;
   std::memcpy(&k, site + 6, 4);
   if (*reinterpret_cast<const float*>((uintptr_t)k) != kStockMeleeFactor) {
      install_log("[AcklayFeatures] skipped melee stop: 0x%08X does not read 2.25", (unsigned)a->acklay_melee_site);
      return false;
   }
   patch_call(site, shim_melee_mt, 10);
   return true;
}

bool install_melee(uintptr_t base, const GameAddrs* a)
{
   if (is_modtools()) return install_melee_modtools(base, a);
   if (!a->acklay_melee_branch || !a->acklay_melee_site || !a->acklay_melee_mul) return false;
   const auto* branch = static_cast<const uint8_t*>(resolve(base, a->acklay_melee_branch));
   uint8_t*    site   = static_cast<uint8_t*>(resolve(base, a->acklay_melee_site));
   uint8_t*    mul    = static_cast<uint8_t*>(resolve(base, a->acklay_melee_mul));

   // CMP [EAX+0x448],0 / JZ rel32: the mAcklayData test that opens the branch.
   if (!guard(branch, a->acklay_melee_branch, "DoMelee Acklay branch", "\x83\xB8\x48\x04\x00\x00\x00\x0F\x84",
              "xxxxxxxxx") ||
       // MOVSS XMM1,[EBP-0x10] / MULSS XMM1,[abs]: the constant's address is not checked
       // (data may sit elsewhere on GOG), its value is.
       !guard(site, a->acklay_melee_site, "DoMelee melee stop", "\xF3\x0F\x10\x4D\xF0\xF3\x0F\x59\x0D",
              "xxxxxxxxx") ||
       // MULSS XMM1,[EBP-0x10] / ADDSS XMM2,XMM0
       !guard(mul, a->acklay_melee_mul, "DoMelee melee stop", "\xF3\x0F\x59\x4D\xF0\xF3\x0F\x58\xD0",
              "xxxxxxxxx"))
      return false;
   uint32_t k;
   std::memcpy(&k, site + 9, 4);
   if (*reinterpret_cast<const float*>((uintptr_t)k) != kStockMeleeFactor) {
      install_log("[AcklayFeatures] skipped melee stop: 0x%08X does not read 2.25", (unsigned)a->acklay_melee_site);
      return false;
   }

   patch_call(site, shim_melee, 13);
   remember(mul, 5);
   std::memset(mul, x86::kNop, 5);
   return true;
}

bool s_installed = false;

} // namespace

void acklay_features_install(uintptr_t base)
{
   switch (g_build) {
   case GameBuild::Steam:
   case GameBuild::GOG:      L = &kLayoutRelease; break;
   case GameBuild::Modtools: L = &kLayoutModtools; break;
   default:                  return;
   }
   const auto* a = g_addr;

   if (!odf_add_property_handler(on_property) || !odf_add_derive_handler(on_derive)) {
      install_log("[AcklayFeatures] NOT installed: no ODF listener slot left");
      return;
   }

   const int  gates     = install_gates(base, a);
   const bool bounds    = install_bounds(base, a);
   const bool footsteps = install_footsteps(base, a);
   const bool melee     = install_melee(base, a);
   s_installed          = gates || bounds || footsteps || melee;
   install_log("[AcklayFeatures] installed: %d of 8 switch sites, check sphere %s, footsteps %s, melee stop %s",
               gates, bounds ? "on" : "off", footsteps ? "on" : "off", melee ? "on" : "off");
}

void acklay_features_uninstall()
{
   if (!s_installed) return;
   if (s_recalculate) {
      DetourTransactionBegin();
      DetourUpdateThread(GetCurrentThread());
      DetourDetach(&(PVOID&)s_recalculate, hooked_RecalculateAABB);
      DetourTransactionCommit();
      s_recalculate = nullptr;
   }
   while (s_numPatches) {
      const Patch& p = s_patches[--s_numPatches];
      protected_write(p.at, p.orig, p.len);
   }
   s_foley     = nullptr;
   s_frameTime = nullptr;
   s_play      = nullptr;
   s_gsCtor    = nullptr;
   s_cur       = nullptr;
   s_count     = kMaxFeet;
   s_installed = false;
   s_cfg.clear();
}
