#pragma once

#include <cstdint>
#include <initializer_list>

// =============================================================================
// Sizes the stock HUD fixes in pixels, given in a unit instead: the maths,
// engine-independent and shared with the standalone tests. See
// hud_relative_units.hpp for the keys.
// =============================================================================

namespace hud_relative_units {

// HUD::RelativeMode, the words Position, Rect and BitmapRect take, by the
// relative-to-pixels conversion's jump table (modtools 0x00691150): Pixels as
// written, Screen times the screen, Viewport times the viewport, Frame times
// the element's frame.
enum Mode : uint8_t { kPixels = 0, kScreen = 1, kViewport = 2, kFrame = 3 };

inline bool same_word(const char* a, const char* b)
{
   for (; *a && *b; ++a, ++b) {
      const char x = (*a >= 'A' && *a <= 'Z') ? char(*a + 32) : *a;
      const char y = (*b >= 'A' && *b <= 'Z') ? char(*b + 32) : *b;
      if (x != y) return false;
   }
   return *a == *b;
}

inline const char* mode_name(Mode mode)
{
   switch (mode) {
   case kScreen:   return "Screen";
   case kViewport: return "Viewport";
   case kFrame:    return "Frame";
   default:        return "Pixels";
   }
}

inline bool mode_named(const char* word, Mode& mode)
{
   for (Mode m : { kPixels, kScreen, kViewport, kFrame }) {
      if (same_word(word, mode_name(m))) {
         mode = m;
         return true;
      }
   }
   return false;
}

// Position's mode as the game reads it: a word goes through HUD::TranslateString
// (Phantom 0x00618150), the first of the four names it starts with, any case
// ("ViewportX" is Viewport), else Pixels; anything else is a bool (GetBoolArg's
// test against 0.0), Viewport when on. `word` null for a number, `bits` its bits.
inline Mode position_mode(const char* word, uint32_t bits)
{
   if (!word) return (bits & 0x7FFFFFFFu) ? kViewport : kPixels;
   for (Mode m : { kPixels, kScreen, kViewport, kFrame }) {
      const char* name = mode_name(m);
      const char* w = word;
      for (; *name; ++name, ++w) {
         const char x = (*w >= 'A' && *w <= 'Z') ? char(*w + 32) : *w;
         const char y = (*name >= 'A' && *name <= 'Z') ? char(*name + 32) : *name;
         if (x != y) break;
      }
      if (!*name) return m;
   }
   return kPixels;
}

// One objective of an ObjectiveList, in list order (oldest first): whether
// the stock layout shows it at all (the player's team, active or completed),
// and its height in its text's own units.
struct Objective {
   bool  eligible;
   float height;
};

// Where an ObjectiveList's objectives go, as the stock SetupText lays them
// out (Phantom 0x0061AE20) but with the file's numbers: newest first, each
// one shows while it and the gap after it fit in the budget; once one does
// not, no older one shows, though the newest always does. Then, oldest
// first, the shown ones stack down from `top`, each its height and the gap
// below the last. Heights are drawn `scale` times their text's size (the
// file's AuthoredHeight); every other number is in pixels. Stock is a budget
// of the Rect's height less 16, a gap of 2 and a top of 8, at scale 1.
inline void plan_objectives(const Objective* lines, int count, float scale, float budget, float gap,
                            float top, bool* shown, float* y)
{
   float used = 0.0f;
   int   showing = 0;
   bool  full = false;
   for (int i = count - 1; i >= 0; --i) {
      shown[i] = false;
      if (!lines[i].eligible) continue;
      const float next = used + lines[i].height * scale + gap;
      if (budget < next || full) {
         full = true;
         if (showing == 0) {
            shown[i] = true;
            showing = 1;
         }
      } else {
         used = next;
         shown[i] = true;
         ++showing;
      }
   }
   float at = top;
   for (int i = 0; i < count; ++i) {
      y[i] = at;
      if (shown[i]) at += lines[i].height * scale + gap;
   }
}

// A VehicleSeating with no backdrop model stacks its seats down by its
// names' font heights, as pixels (UpdateSeatingState, Phantom 0x0060E8C0):
// seat n's marker sits the sum of the heights of the names before it above
// its template's place, and its name half its own font's height above that.
// In an AuthoredHeight file the names are drawn `scale` times that size, so
// the stack is moved by what the scale adds: these are the offsets to add.
inline void seat_offsets(const uint8_t* heights, uint32_t seat, float scale, float& marker, float& name)
{
   float above = 0.0f;
   for (uint32_t i = 0; i < seat; ++i) above += heights[i];
   marker = (scale - 1.0f) * -above;
   name = (scale - 1.0f) * -(above + heights[seat] * 0.5f);
}

// BorderedBox draws its border Border's numbers of pixels and takes the same
// numbers of texels from each side of its texture. With BorderSize the border
// is drawn its own size, so the texture coordinates the box works out from
// that size are put back to Border's texels by this factor: 1 when either is
// unusable.
inline float texel_factor(float texels, float drawn)
{
   if (!(drawn > 0.0f) || !(texels >= 0.0f)) return 1.0f;
   return texels / drawn;
}

} // namespace hud_relative_units
