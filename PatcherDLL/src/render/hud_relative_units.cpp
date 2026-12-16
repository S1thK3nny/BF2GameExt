#include "pch.h"
#include "hud_relative_units.hpp"
#include "hud_relative_units_core.hpp"
#include "hud_number_math_core.hpp"   // hud_number_math::Data, the PblConfig::Data reader
#include "core/game_addrs.hpp"
#include "core/game_build.hpp"
#include "core/pbl_hash.hpp"
#include "core/resolve.hpp"
#include "util/install_log.hpp"

#include <detours.h>

#include <cmath>
#include <string.h>

// =============================================================================
// The pixel sizes are listed, with where each is read, in
// docs/RE/HUDRelativeUnits.md. Read on each build (names from the Phantom PDB):
//
//                                          modtools    Steam       GOG
//   ProceduralBarBitmap::PostReadSetup     0x006BA020  0x00566BC0  0x00567940
//   BorderedBox::SetupElements             0x0068D900  0x00544680  0x005453D0
//     its CALL to the nine-slice           0x0068DA4F  0x0054480C  0x0054555C
//     SetTexCoords                         0x00839A10  0x006F79E0  0x006F8AB0
//   ObjectiveList::SetupText               0x006B9790  0x00566480  0x00567200
//     GetOwner                             0x006B91D0  0x005666E0  0x00567460
//   ElementVehicleSeating::                0x006ABC70  0x0055CF50  0x0055DCD0
//     UpdateSeatingState
//   ElementVehicleSeating::PostReadSetup   0x006AC030  0x0055D6B0  0x0055E430
//   ElementGroupBase::GetWidthPixelsFloat  0x00699C80  0x0054E630  0x0054F380
//   ElementGroupBase::GetHeightPixelsFloat 0x00699CE0  0x0054E690  0x0054F3E0
//   RedTextElement::GetRect                0x008343E0  0x006D7E80  0x006D8F20
//   RedTextElement::SetTextScale           0x00832F60  0x006D8570  0x006D9610
//   the Text reader's font lookup          0x00465C60  0x0055ACE0  0x0055BA50
//   RedGlyphCacheElement::SetFont          0x00828260  0x006DBB60  0x006DCC00
//
// A unit is converted the way the element's own Rect size is: the group size
// getters convert ElementGroupBase's size (+0x100 wide, +0x104 high) by its
// mRelativeMode (+0x158, Rect's mode word; Phantom GetWidthPixelsFloat
// 0x005FC1D0) with the element's frame, its container's view and the screen. Each value is
// put there for the call and the element's own put back, so a unit means
// what it means for that element's Rect: TrueWidescreen's layout width
// included, through its own hooks on the view and the conversion. Every
// element these keys go on is a group (BorderedBox, ObjectiveList,
// VehicleSeating), so their sizes are in pixels when the getters return.
//
// ProceduralBarBitmap. ElementBitmapBase's PostReadSetup converts the
// rectangle BitmapRect gave by its mode (+0x118) and hands it to the bitmap's
// SetRect_; the glow's own size, though, its SetRect kept as BitmapRect's raw
// numbers (+0x378 wide, +0x37C high in the RedBitmapElement at +0x120), and
// OnRender draws that each frame, as pixels. After the setup, a glow whose
// BitmapRect is not in pixels is given the converted size: the rectangle's
// width and height (+0x78 left, +0x7C right, +0x80 top, +0x84 bottom).
//
// BorderedBox. Border(w, h) is read into +0x204 and +0x208, which SetupElements
// uses twice: as the drawn border, in pixels (the nine-slice rectangle at
// +0x210 runs from -w to the width plus w), and as texels, divided by the
// texture's size for the coordinates it hands SetTexCoords. With BorderSize the
// two are told apart: SetupElements runs with the drawn size in those two
// fields, the coordinates it works out are put back to Border's texels at its
// one CALL to SetTexCoords, and Border's numbers go back after it.
//
// ObjectiveList. SetupText hard-codes its numbers (the 8 px inset, the Rect
// less 16 each way, the 2 px gap) and Objective's constructor the font
// (gamefont_tiny). For a list with any of these lines, or in an AuthoredHeight
// file, the stock SetupText runs (colours, alignment, which objectives are the
// player's) and its layout is done again, the stock way but with the file's
// numbers (hud_relative_units_core.hpp, plan_objectives). The list's
// objectives: a list head at +0x200 (first node +0x204, end object +0x20C),
// nodes { +4 next, +8 previous, +0xC Objective* }, an Objective { +0 team, +4
// state (2 active, 3 completed), +0x10 its RedTextElement }; its owner's team
// at Character +0x134. A RedTextElement: font at +0x70, shown or hidden
// through its vtable +4 (Enable), its position row at +0x60 (all SetPosition
// writes: x, y, then 1 at +0x6C).
//
// VehicleSeating. UpdateSeatingState stacks seats with no backdrop model
// (+0x42B8) down by the font heights of the names (RedFont +0x0E) before
// each: seat markers at +0x1410 (0x270 apart), names at +0x2C70 (0x210 apart),
// each with its RedInterfaceElement at +0x100 and its font at +0x170; the
// states at +0x4110. Its Read reads Position, runs x through
// ConvertWideScreenX and calls PostReadSetup, which never applies the mode.
//
// Retail is LTCG-built: every caller of the hooked functions reloads what it
// uses after the call (checked at each), the getters return in XMM0, and the
// rest keep their thiscall and cdecl contracts.
// =============================================================================

namespace {

using namespace hud_relative_units;
using Data = hud_number_math::Data;

constexpr uint32_t kBorderSize = pbl_hash("BorderSize");
constexpr uint32_t kMargin     = pbl_hash("Margin");
constexpr uint32_t kSpacing    = pbl_hash("Spacing");
constexpr uint32_t kTextFont   = pbl_hash("TextFont");
constexpr uint32_t kTextScale  = pbl_hash("TextScale");
constexpr uint32_t kPosition   = pbl_hash("Position");

constexpr uint32_t kRed         = 0xB0;    // HUD::Element: the RedInterfaceElement it draws with
constexpr uint32_t kMode        = 0x158;   // HUD::Element: its RelativeMode
constexpr uint32_t kGroupWidth  = 0x100;   // ElementGroupBase: its size, as written
constexpr uint32_t kGroupHeight = 0x104;
constexpr uint32_t kRedLocal    = 0x30;    // RedInterfaceElement: local matrix
constexpr uint32_t kRedX        = 0x60;    //   its position row
constexpr uint32_t kRedY        = 0x64;
constexpr uint32_t kRedZ        = 0x68;
constexpr uint32_t kRedW        = 0x6C;
constexpr uint32_t kVt_Enable   = 0x04;

constexpr uint32_t kGlowRed        = 0x120;
constexpr uint32_t kBitmapRectMode = 0x118;
constexpr uint32_t kRectLeft       = 0x78;
constexpr uint32_t kRectRight      = 0x7C;
constexpr uint32_t kRectTop        = 0x80;
constexpr uint32_t kRectBottom     = 0x84;
constexpr uint32_t kGlowWidth      = 0x378;
constexpr uint32_t kGlowHeight     = 0x37C;

constexpr uint32_t kBorderWidth  = 0x204;
constexpr uint32_t kBorderHeight = 0x208;
constexpr uint32_t kBorderBitmap = 0x210;
constexpr float    kNoBorder     = 1e-3f;   // a drawn size too small to see, still a texel ratio

constexpr uint32_t kListFirst      = 0x204;
constexpr uint32_t kListEnd        = 0x20C;
constexpr uint32_t kNodeNext       = 0x4;
constexpr uint32_t kNodeObject     = 0xC;
constexpr uint32_t kObjectiveTeam  = 0x0;
constexpr uint32_t kObjectiveState = 0x4;
constexpr uint32_t kObjectiveText  = 0x10;
constexpr uint32_t kCharacterTeam  = 0x134;
constexpr int      kStateActive    = 2;
constexpr int      kStateCompleted = 3;
constexpr uint32_t kTextFontPtr    = 0x70;
constexpr uint32_t kTextBoxHeight  = 1000;   // stock: unbounded
constexpr float    kStockMargin    = 8.0f;
constexpr float    kStockGap       = 2.0f;
constexpr int      kMaxObjectives  = 64;

constexpr uint32_t kSeatStates   = 0x4110;
constexpr uint32_t kSeatMarkers  = 0x1410;
constexpr uint32_t kMarkerStride = 0x270;
constexpr uint32_t kSeatNames    = 0x2C70;
constexpr uint32_t kNameStride   = 0x210;
constexpr uint32_t kSeatRed      = 0x100;   // a marker's or a name's RedInterfaceElement
constexpr uint32_t kNameFont     = 0x170;
constexpr uint32_t kSeatModel    = 0x42B8;
constexpr uint32_t kFontHeight   = 0x0E;
constexpr uint32_t kMaxSeats     = 10;      // the seat loops' bound

constexpr int kMaxBoxes    = 128;
constexpr int kMaxLists    = 16;
constexpr int kMaxSeatings = 16;

using PostReadFn   = void(__fastcall*)(uint8_t* self, void* edx);
using SetupFn      = void(__fastcall*)(uint8_t* self, void* edx);
using SetUV9Fn     = void(__fastcall*)(void* self, void* edx, float u0, float v0, float u1, float v1, float du,
                                       float dv, uint32_t rotate);
using SeatingFn    = void(__fastcall*)(uint8_t* self, void* edx, uint32_t seat, int state, const wchar_t* name);
using PixelsFn     = float(__fastcall*)(const void* self, void* edx);   // modtools: ST0
using OwnerFn      = const uint8_t*(__fastcall*)(const void* self, void* edx);
using GetRectFn    = void(__fastcall*)(void* self, void* edx, float* l, float* t, float* r, float* b);
using SetBoxFn     = void(__fastcall*)(void* self, void* edx, uint32_t w, uint32_t h);
using SetScaleFn   = void(__fastcall*)(void* self, void* edx, float sx, float sy);
using FindFontFn   = void*(__cdecl*)(const char* name);
using SetFontFn    = void(__fastcall*)(void* self, void* edx, void* font);
using EnableFn     = void(__fastcall*)(void* self, void* edx, uint32_t on);
using IndentFn     = void(__fastcall*)(void* file, void* edx, int count);
using FormatFn     = void(__cdecl*)(void* file, const char* format, ...);

PostReadFn s_glowPostRead    = nullptr;
SetupFn    s_boxSetup        = nullptr;
SetUV9Fn   s_setUV9          = nullptr;
SetupFn    s_setupText       = nullptr;
SeatingFn  s_updateSeating   = nullptr;
PostReadFn s_seatingPostRead = nullptr;
const void* s_widthPixels    = nullptr;
const void* s_heightPixels   = nullptr;
OwnerFn    s_owner           = nullptr;
GetRectFn  s_getRect         = nullptr;
SetBoxFn   s_setTextBox      = nullptr;
SetScaleFn s_setTextScale    = nullptr;
FindFontFn s_findFont        = nullptr;
SetFontFn  s_setFont         = nullptr;
IndentFn   s_indent          = nullptr;
FormatFn   s_format          = nullptr;
bool       s_retail          = false;
bool       s_ready           = false;   // every hook in: lines are read from then on
uint32_t   s_boxVtable       = 0;
uint32_t   s_listVtable      = 0;
uint32_t   s_seatingVtable   = 0;

// Each element's lines, kept by the element and its vtable: a HUD unloads
// between missions and its memory is used again.
struct Box {
   const uint8_t* element;
   uint32_t       vtable;
   float          w, h;
   Mode           mode;
};

struct List {
   const uint8_t* element;
   uint32_t       vtable;
   bool           margin, spacing, font, scale;
   float          mx, my;
   Mode           marginMode;
   float          gap;
   Mode           gapMode;
   void*          fontPtr;
   char           fontName[32];
   float          sx, sy;
   float          textScale;   // its file's AuthoredHeight, 1 for none
};

struct Seating {
   const uint8_t* element;
   uint32_t       vtable;
   bool           position;
   float          x, y, z;
   Mode           mode;
   float          textScale;
};

Box     s_boxes[kMaxBoxes];
int     s_boxCount = 0;
List    s_lists[kMaxLists];
int     s_listCount = 0;
Seating s_seatings[kMaxSeatings];
int     s_seatingCount = 0;

bool s_warnedUnit   = false;
bool s_warnedArgs   = false;
bool s_warnedFont   = false;
bool s_warnedFull   = false;

uint32_t vtable_of(const void* element)
{
   return *static_cast<const uint32_t*>(element);
}

template <class Entry, int Max>
Entry* entry_for(Entry (&entries)[Max], int& count, const uint8_t* element, bool add)
{
   const uint32_t vtable = vtable_of(element);
   for (int i = 0; i < count; ++i) {
      if (entries[i].element != element) continue;
      if (entries[i].vtable == vtable) return &entries[i];
      if (!add) return nullptr;
      entries[i] = Entry{};   // a new element where a freed one was
      entries[i].element = element;
      entries[i].vtable = vtable;
      return &entries[i];
   }
   if (!add) return nullptr;
   if (count == Max) {
      if (!s_warnedFull) install_log("[HudRelativeUnits] over %d elements of one kind with these lines; the rest "
                                     "keep their stock sizes", Max);
      s_warnedFull = true;
      return nullptr;
   }
   Entry& e = entries[count++];
   e = Entry{};
   e.element = element;
   e.vtable = vtable;
   return &e;
}

// Retail's group size getters return in XMM0.
__declspec(naked) float __fastcall xmm0_getter(const void* self, const void* fn)
{
   __asm {
      call edx
      sub  esp, 4
      movss dword ptr [esp], xmm0
      fld  dword ptr [esp]
      add  esp, 4
      ret
   }
}

float group_size(const void* element, bool vertical)
{
   const void* fn = vertical ? s_heightPixels : s_widthPixels;
   if (s_retail) return xmm0_getter(element, fn);
   return reinterpret_cast<PixelsFn>(const_cast<void*>(fn))(element, nullptr);
}

// `value` in `mode`, in pixels, as the element's Rect would be.
float to_pixels(uint8_t* element, float value, Mode mode, bool vertical)
{
   if (mode == kPixels) return value;
   float& size = *reinterpret_cast<float*>(element + (vertical ? kGroupHeight : kGroupWidth));
   uint8_t& own = element[kMode];
   const float keptSize = size;
   const uint8_t keptMode = own;
   size = value;
   own = mode;
   const float pixels = group_size(element, vertical);
   size = keptSize;
   own = keptMode;
   return pixels;
}

// A unit word, quoted or not (ConfigMunge hashes an unquoted word like a
// name); none is Pixels.
bool read_mode(const Data* data, unsigned index, Mode& mode)
{
   mode = kPixels;
   if (index >= data->arguments()) return true;
   if (const char* word = data->string(index)) {
      if (mode_named(word, mode)) return true;
   } else {
      for (Mode m : { kPixels, kScreen, kViewport, kFrame }) {
         if (data->args[index] == pbl_hash(mode_name(m))) {
            mode = m;
            return true;
         }
      }
   }
   if (!s_warnedUnit)
      install_log("[HudRelativeUnits] a unit is \"Pixels\", \"Screen\", \"Viewport\" or \"Frame\"; a line with "
                  "another is ignored");
   s_warnedUnit = true;
   return false;
}

bool read_numbers(const Data* data, unsigned count, float* out, unsigned most)
{
   const unsigned n = data->arguments();
   if (n < count || n > most) return false;
   for (unsigned i = 0; i < count; ++i)
      if (!data->number(i, out[i])) return false;
   return true;
}

void warn_args(const char* line)
{
   if (!s_warnedArgs) install_log("[HudRelativeUnits] %s; that line is ignored", line);
   s_warnedArgs = true;
}

bool read_box_line(const uint8_t* element, const Data* data)
{
   float v[2];
   Mode mode;
   if (!read_numbers(data, 2, v, 3) || v[0] < 0.0f || v[1] < 0.0f) {
      warn_args("BorderSize takes a width and a height, 0 or more, and a unit: BorderSize(0.004, 0.006, \"Viewport\")");
      return true;
   }
   if (!read_mode(data, 2, mode)) return true;
   if (Box* box = entry_for(s_boxes, s_boxCount, element, true)) {
      box->w = v[0];
      box->h = v[1];
      box->mode = mode;
   }
   return true;
}

bool read_list_line(const uint8_t* element, const Data* data)
{
   List* list = entry_for(s_lists, s_listCount, element, true);
   if (!list) return true;
   float v[2];
   Mode mode;
   if (data->id == kMargin) {
      if (!read_numbers(data, 2, v, 3) || v[0] < 0.0f || v[1] < 0.0f) {
         warn_args("Margin takes an inset across and down, 0 or more, and a unit: Margin(0.01, 0.01, \"Viewport\")");
      } else if (read_mode(data, 2, mode)) {
         list->margin = true;
         list->mx = v[0];
         list->my = v[1];
         list->marginMode = mode;
      }
   } else if (data->id == kSpacing) {
      if (!read_numbers(data, 1, v, 2) || v[0] < 0.0f) {
         warn_args("Spacing takes a gap, 0 or more, and a unit: Spacing(0.004, \"Viewport\")");
      } else if (read_mode(data, 1, mode)) {
         list->spacing = true;
         list->gap = v[0];
         list->gapMode = mode;
      }
   } else if (data->id == kTextScale) {
      if (!read_numbers(data, 2, v, 2) || !(v[0] > 0.0f) || !(v[1] > 0.0f)) {
         warn_args("TextScale takes two scales above 0: TextScale(1.5, 1.5)");
      } else {
         list->scale = true;
         list->sx = v[0];
         list->sy = v[1];
      }
   } else {   // TextFont
      const char* name = data->arguments() == 1 ? data->string(0) : nullptr;
      void* font = name ? s_findFont(name) : nullptr;
      if (!font) {
         if (!s_warnedFont)
            install_log("[HudRelativeUnits] an ObjectiveList's TextFont(\"%s\") is not a loaded font; its "
                        "objectives keep theirs", name ? name : "");
         s_warnedFont = true;
      } else {
         list->font = true;
         list->fontPtr = font;
         strncpy_s(list->fontName, name, _TRUNCATE);
      }
   }
   return true;
}

// Read as Element::ReadData reads it, mode and all, so the unit is the game's.
void note_seating_position(const uint8_t* element, const Data* data)
{
   float v[3];
   if (data->arguments() < 3 || !read_numbers(data, 3, v, data->arguments())) return;
   const Mode mode = data->arguments() == 4 ? position_mode(data->string(3), data->args[3]) : kPixels;
   if (Seating* seating = entry_for(s_seatings, s_seatingCount, element, true)) {
      seating->position = true;
      seating->x = v[0];
      seating->y = v[1];
      seating->z = v[2];
      seating->mode = mode;
   }
}

// ---- ProceduralBarBitmap ---------------------------------------------------

void __fastcall hooked_GlowPostRead(uint8_t* bar, void* edx)
{
   s_glowPostRead(bar, edx);
   __try {
      if (bar[kBitmapRectMode] == kPixels) return;
      uint8_t* red = bar + kGlowRed;
      const auto at = [red](uint32_t offset) -> float& { return *reinterpret_cast<float*>(red + offset); };
      at(kGlowWidth) = at(kRectRight) - at(kRectLeft);
      at(kGlowHeight) = at(kRectBottom) - at(kRectTop);
   } __except (EXCEPTION_EXECUTE_HANDLER) {
   }
}

// ---- BorderedBox -----------------------------------------------------------

const uint8_t* s_drawingBox = nullptr;   // a box in SetupElements with its drawn size swapped in
float          s_texelX = 1.0f;
float          s_texelY = 1.0f;

void __fastcall hooked_BoxSetup(uint8_t* box, void* edx)
{
   const Box* line = nullptr;
   float drawnW = 0.0f, drawnH = 0.0f;
   float& w = *reinterpret_cast<float*>(box + kBorderWidth);
   float& h = *reinterpret_cast<float*>(box + kBorderHeight);
   const float texelsW = w, texelsH = h;
   __try {
      line = entry_for(s_boxes, s_boxCount, box, false);
      if (line) {
         drawnW = to_pixels(box, line->w, line->mode, false);
         drawnH = to_pixels(box, line->h, line->mode, true);
         if (!(drawnW >= 0.0f) || !(drawnH >= 0.0f)) line = nullptr;
      }
   } __except (EXCEPTION_EXECUTE_HANDLER) {
      line = nullptr;
   }
   if (!line || s_drawingBox) return s_boxSetup(box, edx);
   if (texelsW > 0.0f && drawnW < kNoBorder) drawnW = kNoBorder;
   if (texelsH > 0.0f && drawnH < kNoBorder) drawnH = kNoBorder;
   w = drawnW;
   h = drawnH;
   s_texelX = texel_factor(texelsW, drawnW);
   s_texelY = texel_factor(texelsH, drawnH);
   s_drawingBox = box;
   s_boxSetup(box, edx);
   s_drawingBox = nullptr;
   w = texelsW;
   h = texelsH;
}

// Stands in for SetupElements' CALL to the nine-slice SetTexCoords, thiscall
// RET 0x1C on every build; both callers reload what they use after it.
void __fastcall hooked_BoxUV(void* bitmap, void* edx, float u0, float v0, float u1, float v1, float du, float dv,
                             uint32_t rotate)
{
   if (s_drawingBox && bitmap == s_drawingBox + kBorderBitmap) {
      du *= s_texelX;
      dv *= s_texelY;
   }
   s_setUV9(bitmap, edx, u0, v0, u1, v1, du, dv, rotate);
}

// ---- ObjectiveList ---------------------------------------------------------

void style_text(uint8_t* text, const List& list, float s)
{
   if (list.font && *reinterpret_cast<void**>(text + kTextFontPtr) != list.fontPtr)
      s_setFont(text, nullptr, list.fontPtr);
   if (list.scale) s_setTextScale(text, nullptr, list.sx, list.sy);
   if (s != 1.0f) {
      float* local = reinterpret_cast<float*>(text + kRedLocal);
      for (int axis = 0; axis < 3; ++axis)
         for (int i = 0; i < 3; ++i) local[axis * 4 + i] = axis == i ? s : 0.0f;
   }
}

void lay_out(uint8_t* listElement, const List& list)
{
   const float s = list.textScale > 0.0f ? list.textScale : 1.0f;
   const float width  = group_size(listElement, false);
   const float height = group_size(listElement, true);
   const float mx  = list.margin ? to_pixels(listElement, list.mx, list.marginMode, false) : kStockMargin;
   const float my  = list.margin ? to_pixels(listElement, list.my, list.marginMode, true) : kStockMargin;
   const float gap = list.spacing ? to_pixels(listElement, list.gap, list.gapMode, true) : kStockGap;
   const float wrap = width - 2.0f * mx > 0.0f ? width - 2.0f * mx : 0.0f;
   const float budget = height - 2.0f * my > 0.0f ? height - 2.0f * my : 0.0f;
   const uint8_t* owner = s_owner(listElement, nullptr);
   const int team = owner ? *reinterpret_cast<const int*>(owner + kCharacterTeam) : 0;

   uint8_t*  texts[kMaxObjectives];
   Objective lines[kMaxObjectives];
   bool      shown[kMaxObjectives];
   float     y[kMaxObjectives];
   int n = 0;
   const uintptr_t end = *reinterpret_cast<const uintptr_t*>(listElement + kListEnd);
   for (uintptr_t node = *reinterpret_cast<const uintptr_t*>(listElement + kListFirst);
        node && n < kMaxObjectives && *reinterpret_cast<const uintptr_t*>(node + kNodeObject) != end;
        node = *reinterpret_cast<const uintptr_t*>(node + kNodeNext)) {
      uint8_t* objective = *reinterpret_cast<uint8_t**>(node + kNodeObject);
      uint8_t* text = objective + kObjectiveText;
      const int state = *reinterpret_cast<const int*>(objective + kObjectiveState);
      lines[n] = { owner && *reinterpret_cast<const int*>(objective + kObjectiveTeam) == team &&
                   (state == kStateActive || state == kStateCompleted), 0.0f };
      if (lines[n].eligible) {
         style_text(text, list, s);
         s_setTextBox(text, nullptr, static_cast<uint32_t>(wrap / s), kTextBoxHeight);
         float l, t, r, b;
         s_getRect(text, nullptr, &l, &t, &r, &b);
         lines[n].height = b - t;
      }
      texts[n++] = text;
   }
   plan_objectives(lines, n, s, budget, gap, my, shown, y);
   for (int i = 0; i < n; ++i) {
      if (!lines[i].eligible) continue;   // the stock layout has hidden it
      uint8_t* text = texts[i];
      reinterpret_cast<EnableFn>((*reinterpret_cast<void***>(text))[kVt_Enable / 4])(text, nullptr, shown[i]);
      if (!shown[i]) continue;
      *reinterpret_cast<float*>(text + kRedX) = mx;
      *reinterpret_cast<float*>(text + kRedY) = y[i];
      *reinterpret_cast<float*>(text + kRedW) = 1.0f;
   }
}

void __fastcall hooked_SetupText(uint8_t* list, void* edx)
{
   s_setupText(list, edx);
   __try {
      if (const List* style = entry_for(s_lists, s_listCount, list, false)) lay_out(list, *style);
   } __except (EXCEPTION_EXECUTE_HANDLER) {
   }
}

// ---- VehicleSeating --------------------------------------------------------

void __fastcall hooked_UpdateSeating(uint8_t* seating, void* edx, uint32_t seat, int state, const wchar_t* name)
{
   bool changes = false;
   __try {
      changes = seat < kMaxSeats && *reinterpret_cast<const int*>(seating + kSeatStates + seat * 4) != state;
   } __except (EXCEPTION_EXECUTE_HANDLER) {
   }
   s_updateSeating(seating, edx, seat, state, name);
   if (!changes || state == 0) return;
   __try {
      const Seating* line = entry_for(s_seatings, s_seatingCount, seating, false);
      if (!line || std::fabs(line->textScale - 1.0f) < 1e-4f) return;
      if (*reinterpret_cast<void* const*>(seating + kSeatModel)) return;   // placed on the model's hardpoints
      uint8_t heights[kMaxSeats] = {};
      for (uint32_t i = 0; i <= seat; ++i) {
         const uint8_t* font = *reinterpret_cast<const uint8_t* const*>(seating + kSeatNames + i * kNameStride + kNameFont);
         heights[i] = font ? font[kFontHeight] : 0;
      }
      float marker, label;
      seat_offsets(heights, seat, line->textScale, marker, label);
      *reinterpret_cast<float*>(seating + kSeatMarkers + seat * kMarkerStride + kSeatRed + kRedY) += marker;
      *reinterpret_cast<float*>(seating + kSeatNames + seat * kNameStride + kSeatRed + kRedY) += label;
   } __except (EXCEPTION_EXECUTE_HANDLER) {
   }
}

void __fastcall hooked_SeatingPostRead(uint8_t* seating, void* edx)
{
   s_seatingPostRead(seating, edx);
   __try {
      const Seating* line = entry_for(s_seatings, s_seatingCount, seating, false);
      if (!line || !line->position || line->mode == kPixels) return;
      uint8_t* red = *reinterpret_cast<uint8_t**>(seating + kRed);
      if (!red) return;
      *reinterpret_cast<float*>(red + kRedX) = to_pixels(seating, line->x, line->mode, false);
      *reinterpret_cast<float*>(red + kRedY) = to_pixels(seating, line->y, line->mode, true);
      *reinterpret_cast<float*>(red + kRedZ) = line->z;
   } __except (EXCEPTION_EXECUTE_HANDLER) {
   }
}

// ---- install ---------------------------------------------------------------

bool guard(uintptr_t base, uintptr_t va, const char* what, const char* bytes, const char* mask)
{
   bool same = true;
   __try {
      const auto* code = static_cast<const unsigned char*>(resolve(base, va));
      for (size_t i = 0; mask[i]; ++i)
         if (mask[i] == 'x' && code[i] != static_cast<unsigned char>(bytes[i])) same = false;
   } __except (EXCEPTION_EXECUTE_HANDLER) {
      same = false;
   }
   if (!same) install_log("[HudRelativeUnits] NOT installed: unexpected code at %s 0x%08X", what, (unsigned)va);
   return same;
}

bool call_to(uintptr_t base, uintptr_t site, uintptr_t target)
{
   const auto* call = static_cast<const uint8_t*>(resolve(base, site));
   int32_t rel;
   memcpy(&rel, call + 1, sizeof(rel));
   if (call[0] == 0xE8 && (uintptr_t)(call + 5) + rel == (uintptr_t)resolve(base, target)) return true;
   install_log("[HudRelativeUnits] NOT installed: no CALL to SetTexCoords at 0x%08X", (unsigned)site);
   return false;
}

bool code_matches(uintptr_t base, bool modtools)
{
   const auto& a = *g_addr;
   if (modtools)
      return guard(base, a.hud_glow_post_read, "ProceduralBarBitmap::PostReadSetup",
                   "\x56\x8B\xF1\xE8\x00\x00\x00\x00\x8B\x86\xAC\x00\x00\x00\x89\x86\xAC\x04\x00\x00", "xxxx????xxxxxxxxxxxx") &&
             guard(base, a.hud_bordered_box_setup, "BorderedBox::SetupElements",
                   "\x83\xEC\x0C\x56\x8B\xF1\x8B\x86\x0C\x02\x00\x00", "xxxxxxxxxxxx") &&
             guard(base, a.red_nine_slice_set_tex_coords, "the nine-slice SetTexCoords",
                   "\x83\xEC\x10\xD9\x44\x24\x14\x8B\x44\x24\x18", "xxxxxxxxxxx") &&
             guard(base, a.hud_objective_list_setup_text, "ObjectiveList::SetupText",
                   "\x83\xEC\x30\x53\x56\x57\x8B\xD9\xC7\x44\x24\x1C\x00\x00\x00\x41", "xxxxxxxxxxxxxxxx") &&
             guard(base, a.hud_objective_list_owner, "ObjectiveList::GetOwner",
                   "\xA1\x00\x00\x00\x00\x85\xC0\x74\x10\x8B\x81\x18\x02\x00\x00", "x????xxxxxxxxxx") &&
             guard(base, a.hud_group_width_pixels, "GetWidthPixelsFloat",
                   "\x51\xA1\x08\xB5\xE5\x00\xDB\x05\x08\xB5\xE5\x00\x85\xC0\x56\x8B\xF1", "xxxxxxxxxxxxxxxxx") &&
             guard(base, a.hud_group_height_pixels, "GetHeightPixelsFloat",
                   "\x51\xA1\x0C\xB5\xE5\x00\xDB\x05\x0C\xB5\xE5\x00\x85\xC0\x56\x8B\xF1", "xxxxxxxxxxxxxxxxx") &&
             guard(base, a.red_text_get_rect, "RedTextElement::GetRect",
                   "\x53\x55\x56\x8B\xF1\xF6\x86\xAF\x00\x00\x00\x01\x57\x75\x24", "xxxxxxxxxxxxxxx") &&
             guard(base, a.red_text_set_text_scale, "RedTextElement::SetTextScale",
                   "\x8B\x44\x24\x04\x8B\x54\x24\x08\x80\x89\xAF\x00\x00\x00\x01\x89\x81\x98\x00\x00\x00",
                   "xxxxxxxxxxxxxxxxxxxxx") &&
             guard(base, a.hud_red_text_set_text_box, "RedTextElement::SetTextBox",
                   "\x66\x8B\x44\x24\x04\x66\x8B\x54\x24\x08\x80\x89\xAF\x00\x00\x00\x01\x66\x89\x81\x92\x00\x00\x00",
                   "xxxxxxxxxxxxxxxxxxxxxxxx") &&
             guard(base, a.red_font_find, "the Text reader's font lookup",
                   "\x51\x8B\x44\x24\x08\x50\x8D\x4C\x24\x04\xE8", "xxxxxxxxxxx") &&
             guard(base, a.red_glyph_set_font, "RedGlyphCacheElement::SetFont",
                   "\x53\x56\x57\x8B\xF9\xE8\x00\x00\x00\x00\x8B\x4F\x70\x85\xC9", "xxxxxx????xxxxx") &&
             guard(base, a.hud_seating_update_state, "ElementVehicleSeating::UpdateSeatingState",
                   "\x55\x8B\xEC\x83\xE4\xF0\x83\xEC\x74\x8B\x45\x08\x53\x56\x8B\xF1\x8B\x4D\x0C\x39\x8C\x86\x10\x41\x00\x00",
                   "xxxxxxxxxxxxxxxxxxxxxxxxxx") &&
             guard(base, a.hud_seating_post_read, "ElementVehicleSeating::PostReadSetup",
                   "\x81\xEC\x00\x01\x00\x00\x53\x55\x56\x8B\xD9\x57", "xxxxxxxxxxxx");
   return guard(base, a.hud_glow_post_read, "ProceduralBarBitmap::PostReadSetup",
                "\x56\x8B\xF1\xE8\x00\x00\x00\x00\x8B\x86\xAC\x00\x00\x00\x89\x86\xAC\x04\x00\x00", "xxxx????xxxxxxxxxxxx") &&
          guard(base, a.hud_bordered_box_setup, "BorderedBox::SetupElements",
                "\x55\x8B\xEC\x83\xEC\x0C\x56\x8B\xF1\x83\xBE\x0C\x02\x00\x00\x00", "xxxxxxxxxxxxxxxx") &&
          guard(base, a.red_nine_slice_set_tex_coords, "the nine-slice SetTexCoords",
                "\x55\x8B\xEC\x83\xEC\x14\xA1\x00\x00\x00\x00\x33\xC5\x89\x45\xFC\xF3\x0F\x10\x45\x0C",
                "xxxxxxx????xxxxxxxxxx") &&
          guard(base, a.hud_objective_list_setup_text, "ObjectiveList::SetupText",
                "\x55\x8B\xEC\x83\xEC\x34\xF3\x0F\x10\x05\x00\x00\x00\x00\x53\x56\x57\x8B\xF9",
                "xxxxxxxxxx????xxxxx") &&
          guard(base, a.hud_objective_list_owner, "ObjectiveList::GetOwner",
                "\x83\x3D\x00\x00\x00\x00\x00\x74\x0F\xFF\xB1\x18\x02\x00\x00\xE8", "xx????xxxxxxxxxx") &&
          guard(base, a.hud_group_width_pixels, "GetWidthPixelsFloat",
                "\x55\x8B\xEC\x51\xA1\x00\x00\x00\x00\x56\x51\x8B\xF1\x66\x0F\x6E\xC0", "xxxxx????xxxxxxxx") &&
          guard(base, a.hud_group_height_pixels, "GetHeightPixelsFloat",
                "\x55\x8B\xEC\x51\xA1\x00\x00\x00\x00\x56\x51\x8B\xF1\x66\x0F\x6E\xC0", "xxxxx????xxxxxxxx") &&
          guard(base, a.red_text_get_rect, "RedTextElement::GetRect",
                "\x55\x8B\xEC\x56\x8B\xF1\x57\xF6\x86\xAF\x00\x00\x00\x01\x75\x24", "xxxxxxxxxxxxxxxx") &&
          guard(base, a.red_text_set_text_scale, "RedTextElement::SetTextScale",
                "\x55\x8B\xEC\xF3\x0F\x10\x45\x08\xB8\x00\x01\x00\x00\x66\x09\x81\xAE\x00\x00\x00\xF3\x0F\x11\x81\x98\x00\x00\x00",
                "xxxxxxxxxxxxxxxxxxxxxxxxxxxx") &&
          guard(base, a.hud_red_text_set_text_box, "RedTextElement::SetTextBox",
                "\x55\x8B\xEC\xB8\x00\x01\x00\x00\x66\x09\x81\xAE\x00\x00\x00\x66\x8B\x45\x08\x66\x89\x81\x92\x00\x00\x00",
                "xxxxxxxxxxxxxxxxxxxxxxxxxx") &&
          guard(base, a.red_font_find, "the Text reader's font lookup",
                "\x55\x8B\xEC\x83\xEC\x0C\x8D\x4D\xFC\x56\xFF\x75\x08\xE8", "xxxxxxxxxxxxxx") &&
          guard(base, a.red_glyph_set_font, "RedGlyphCacheElement::SetFont",
                "\x55\x8B\xEC\x53\x56\x57\x8B\xF9\xE8\x00\x00\x00\x00\x8B\x4F\x70\x85\xC9", "xxxxxxxxx????xxxxx") &&
          guard(base, a.hud_seating_update_state, "ElementVehicleSeating::UpdateSeatingState",
                "\x53\x8B\xDC\x83\xEC\x08\x83\xE4\xF0\x83\xC4\x04\x55\x8B\x6B\x04\x89\x6C\x24\x04\x8B\xEC\x81\xEC",
                "xxxxxxxxxxxxxxxxxxxxxxxx") &&
          guard(base, a.hud_seating_post_read, "ElementVehicleSeating::PostReadSetup",
                "\x55\x8B\xEC\x81\xEC\x04\x01\x00\x00\x53\x56\x57\x8B\xF9", "xxxxxxxxxxxxxx");
}

} // namespace

bool hud_relative_units_read(void* self, const Data* data)
{
   if (!s_ready || !data) return false;
   const uint32_t id = data->id;
   if (id != kBorderSize && id != kMargin && id != kSpacing && id != kTextFont && id != kTextScale &&
       id != kPosition)
      return false;
   __try {
      const uint8_t* element = static_cast<const uint8_t*>(self);
      const uint32_t vtable = vtable_of(element);
      if (id == kPosition) {
         if (vtable == s_seatingVtable) note_seating_position(element, data);
         return false;   // the game reads it too
      }
      if (id == kBorderSize) return vtable == s_boxVtable && read_box_line(element, data);
      return vtable == s_listVtable && read_list_line(element, data);
   } __except (EXCEPTION_EXECUTE_HANDLER) {
      return false;
   }
}

void hud_relative_units_write(const void* self, void* file, int indent)
{
   if (!s_indent || !s_format) return;
   const uint8_t* element = static_cast<const uint8_t*>(self);
   if (const Box* box = entry_for(s_boxes, s_boxCount, element, false)) {
      s_indent(file, nullptr, indent);
      s_format(file, "BorderSize(%g, %g, \"%s\")\n", box->w, box->h, mode_name(box->mode));
   }
   if (const List* list = entry_for(s_lists, s_listCount, element, false)) {
      if (list->margin) {
         s_indent(file, nullptr, indent);
         s_format(file, "Margin(%g, %g, \"%s\")\n", list->mx, list->my, mode_name(list->marginMode));
      }
      if (list->spacing) {
         s_indent(file, nullptr, indent);
         s_format(file, "Spacing(%g, \"%s\")\n", list->gap, mode_name(list->gapMode));
      }
      if (list->font) {
         s_indent(file, nullptr, indent);
         s_format(file, "TextFont(\"%s\")\n", list->fontName);
      }
      if (list->scale) {
         s_indent(file, nullptr, indent);
         s_format(file, "TextScale(%g, %g)\n", list->sx, list->sy);
      }
   }
}

void hud_relative_units_made(const uint8_t* element, float textScale)
{
   if (!s_ready || !(textScale > 0.0f) || std::fabs(textScale - 1.0f) < 1e-4f) return;
   __try {
      const uint32_t vtable = vtable_of(element);
      if (vtable == s_listVtable) {
         if (List* list = entry_for(s_lists, s_listCount, element, true)) list->textScale = textScale;
      } else if (vtable == s_seatingVtable) {
         if (Seating* seating = entry_for(s_seatings, s_seatingCount, element, true)) seating->textScale = textScale;
      }
   } __except (EXCEPTION_EXECUTE_HANDLER) {
   }
}

void hud_relative_units_open()
{
   s_boxCount = 0;
   s_listCount = 0;
   s_seatingCount = 0;
}

void hud_relative_units_install(uintptr_t base)
{
   const bool modtools = g_build == GameBuild::Modtools;
   if (!modtools && g_build != GameBuild::Steam && g_build != GameBuild::GOG) return;
   const auto& a = *g_addr;
   if (!a.hud_glow_post_read || !a.hud_bordered_box_setup || !a.hud_bordered_box_uv_call ||
       !a.red_nine_slice_set_tex_coords || !a.hud_bordered_box_vtable || !a.hud_objective_list_setup_text ||
       !a.hud_objective_list_owner || !a.hud_objective_list_vtable || !a.hud_group_width_pixels ||
       !a.hud_group_height_pixels || !a.red_text_get_rect || !a.red_text_set_text_scale || !a.red_font_find ||
       !a.red_glyph_set_font || !a.hud_seating_update_state || !a.hud_seating_post_read || !a.hud_seating_vtable ||
       !a.hud_red_text_set_text_box) {
      install_log("[HudRelativeUnits] NOT installed: no address set for this build");
      return;
   }
   if (!code_matches(base, modtools) ||
       !call_to(base, a.hud_bordered_box_uv_call, a.red_nine_slice_set_tex_coords))
      return;

   s_retail        = !modtools;
   s_boxVtable     = (uint32_t)(uintptr_t)resolve(base, a.hud_bordered_box_vtable);
   s_listVtable    = (uint32_t)(uintptr_t)resolve(base, a.hud_objective_list_vtable);
   s_seatingVtable = (uint32_t)(uintptr_t)resolve(base, a.hud_seating_vtable);
   s_widthPixels   = resolve(base, a.hud_group_width_pixels);
   s_heightPixels  = resolve(base, a.hud_group_height_pixels);
   s_owner         = reinterpret_cast<OwnerFn>(resolve(base, a.hud_objective_list_owner));
   s_getRect       = reinterpret_cast<GetRectFn>(resolve(base, a.red_text_get_rect));
   s_setTextBox    = reinterpret_cast<SetBoxFn>(resolve(base, a.hud_red_text_set_text_box));
   s_setTextScale  = reinterpret_cast<SetScaleFn>(resolve(base, a.red_text_set_text_scale));
   s_findFont      = reinterpret_cast<FindFontFn>(resolve(base, a.red_font_find));
   s_setFont       = reinterpret_cast<SetFontFn>(resolve(base, a.red_glyph_set_font));
   s_setUV9        = reinterpret_cast<SetUV9Fn>(resolve(base, a.red_nine_slice_set_tex_coords));

   s_glowPostRead    = reinterpret_cast<PostReadFn>(resolve(base, a.hud_glow_post_read));
   s_boxSetup        = reinterpret_cast<SetupFn>(resolve(base, a.hud_bordered_box_setup));
   s_setupText       = reinterpret_cast<SetupFn>(resolve(base, a.hud_objective_list_setup_text));
   s_updateSeating   = reinterpret_cast<SeatingFn>(resolve(base, a.hud_seating_update_state));
   s_seatingPostRead = reinterpret_cast<PostReadFn>(resolve(base, a.hud_seating_post_read));

   DetourTransactionBegin();
   DetourUpdateThread(GetCurrentThread());
   LONG r = DetourAttach(&(PVOID&)s_glowPostRead, hooked_GlowPostRead);
   if (r == NO_ERROR) r = DetourAttach(&(PVOID&)s_boxSetup, hooked_BoxSetup);
   if (r == NO_ERROR) r = DetourAttach(&(PVOID&)s_setupText, hooked_SetupText);
   if (r == NO_ERROR) r = DetourAttach(&(PVOID&)s_updateSeating, hooked_UpdateSeating);
   if (r == NO_ERROR) r = DetourAttach(&(PVOID&)s_seatingPostRead, hooked_SeatingPostRead);
   if (r != NO_ERROR) {
      DetourTransactionAbort();
      install_log("[HudRelativeUnits] NOT installed: DetourAttach failed (%ld)", (long)r);
      return;
   }
   if (DetourTransactionCommit() != NO_ERROR) {
      install_log("[HudRelativeUnits] NOT installed: the detour transaction failed");
      return;
   }
   // SetupElements' CALL to SetTexCoords, 5 bytes, now to the stand-in.
   uint8_t* call = static_cast<uint8_t*>(resolve(base, a.hud_bordered_box_uv_call));
   const int32_t rel = (int32_t)((uintptr_t)hooked_BoxUV - (uintptr_t)(call + 5));
   memcpy(call + 1, &rel, sizeof(rel));
   if (modtools && a.hud_write_indent && a.hud_write_format) {
      s_indent = reinterpret_cast<IndentFn>(resolve(base, a.hud_write_indent));
      s_format = reinterpret_cast<FormatFn>(resolve(base, a.hud_write_format));
   }
   s_ready = true;
   install_log("[HudRelativeUnits] installed: BorderSize, an ObjectiveList's Margin, Spacing, TextFont and "
               "TextScale, and VehicleSeating's Position unit, for a .hud that uses them; a ProceduralBarBitmap's "
               "glow (the stock hero bar's) follows its BitmapRect's unit");
}
