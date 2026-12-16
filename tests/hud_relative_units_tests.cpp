// Standalone tests (not a DLL build). Compile with /std:c++17 /W4 /WX, no NDEBUG.
#include "../PatcherDLL/src/render/hud_relative_units_core.hpp"
#include <cassert>
#include <cmath>
#include <cstdio>

using namespace hud_relative_units;

namespace {

bool near(float a, float b) { return std::fabs(a - b) < 1e-4f; }

} // namespace

int main()
{
   // Unit words: Position's four, any case; nothing else.
   Mode mode = kPixels;
   assert(mode_named("Viewport", mode) && mode == kViewport);
   assert(mode_named("screen", mode) && mode == kScreen);
   assert(mode_named("FRAME", mode) && mode == kFrame);
   assert(mode_named("Pixels", mode) && mode == kPixels);
   assert(!mode_named("Percent", mode) && !mode_named("View", mode) && !mode_named("", mode));
   for (Mode m : { kPixels, kScreen, kViewport, kFrame }) {
      Mode back = kPixels;
      assert(mode_named(mode_name(m), back) && back == m);
   }

   // Position's mode as the game reads it: a word by the start of a name, a
   // number as a bool.
   assert(position_mode("Viewport", 0) == kViewport && position_mode("viewportX", 0) == kViewport);
   assert(position_mode("Frame", 0) == kFrame && position_mode("SCREEN", 0) == kScreen);
   assert(position_mode("View", 0) == kPixels && position_mode("", 0) == kPixels);
   assert(position_mode(nullptr, 0x3F800000u) == kViewport && position_mode(nullptr, 0) == kPixels);
   assert(position_mode(nullptr, 0x80000000u) == kPixels);   // -0.0 is off

   // The stock layout (gap 2, top 8, the Rect's height less 16, scale 1):
   // three 12 px objectives in a 60 px list stack from 8, 2 apart.
   {
      const Objective lines[] = { { true, 12 }, { true, 12 }, { true, 12 } };
      bool shown[3];
      float y[3];
      plan_objectives(lines, 3, 1.0f, 60.0f - 16.0f, 2.0f, 8.0f, shown, y);
      assert(shown[0] && shown[1] && shown[2]);
      assert(near(y[0], 8) && near(y[1], 22) && near(y[2], 36));
   }
   // Newest first: when the budget runs out, the oldest go, and a later one
   // that would fit does not come back.
   {
      const Objective lines[] = { { true, 10 }, { true, 30 }, { true, 10 }, { true, 10 } };
      bool shown[4];
      float y[4];
      plan_objectives(lines, 4, 1.0f, 30.0f, 2.0f, 8.0f, shown, y);
      assert(!shown[0] && !shown[1] && shown[2] && shown[3]);
      assert(near(y[2], 8) && near(y[3], 20));
   }
   // The newest always shows, even when it alone is past the budget; then
   // nothing else does.
   {
      const Objective lines[] = { { true, 10 }, { true, 100 } };
      bool shown[2];
      float y[2];
      plan_objectives(lines, 2, 1.0f, 30.0f, 2.0f, 8.0f, shown, y);
      assert(!shown[0] && shown[1] && near(y[1], 8));
   }
   // Not the player's, or neither active nor completed: skipped, and they
   // take no room.
   {
      const Objective lines[] = { { true, 10 }, { false, 50 }, { true, 10 } };
      bool shown[3];
      float y[3];
      plan_objectives(lines, 3, 1.0f, 30.0f, 4.0f, 6.0f, shown, y);
      assert(shown[0] && !shown[1] && shown[2]);
      assert(near(y[0], 6) && near(y[2], 20));
   }
   // AuthoredHeight: heights in the text's own units are drawn `scale` times
   // that, so a 4K-sized line at half the height takes half the room.
   {
      const Objective lines[] = { { true, 40 }, { true, 40 } };
      bool shown[2];
      float y[2];
      plan_objectives(lines, 2, 0.5f, 50.0f, 3.0f, 10.0f, shown, y);
      assert(shown[0] && shown[1]);
      assert(near(y[0], 10) && near(y[1], 33));
      plan_objectives(lines, 2, 1.0f, 50.0f, 3.0f, 10.0f, shown, y);
      assert(!shown[0] && shown[1]);   // at full size only one fits
   }

   // Seats: the marker moves by what the scale adds to the names above it,
   // the name by that and half its own font.
   {
      const uint8_t heights[] = { 20, 16, 24 };
      float marker, name;
      seat_offsets(heights, 0, 0.5f, marker, name);
      assert(near(marker, 0) && near(name, 5));   // stock: name 10 above; drawn half size, 5
      seat_offsets(heights, 2, 0.5f, marker, name);
      assert(near(marker, 18) && near(name, 24));
      seat_offsets(heights, 2, 1.0f, marker, name);
      assert(near(marker, 0) && near(name, 0));   // scale 1: the stock stack
      seat_offsets(heights, 1, 2.0f, marker, name);
      assert(near(marker, -20) && near(name, -28));
   }

   // BorderSize: the coordinates SetupElements works out from the drawn size
   // go back to Border's texels.
   assert(near(texel_factor(2, 8), 0.25f));
   assert(near(texel_factor(38, 19), 2.0f));
   assert(near(texel_factor(2, 0), 1.0f) && near(texel_factor(-1, 4), 1.0f));

   std::puts("HUD relative units tests passed (unit words, the stock objective layout and its budget, AuthoredHeight "
             "objectives, seat offsets, border texels).");
   return 0;
}
