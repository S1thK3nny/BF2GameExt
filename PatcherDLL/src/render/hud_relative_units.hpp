#pragma once

#include <stdint.h>

namespace hud_number_math { struct Data; }

// =============================================================================
// HUD sizes the stock code fixes in pixels, given in Position's units instead
// ("Pixels", "Screen", "Viewport" or "Frame", converted the way the element's
// own Rect is): docs/RE/HUDRelativeUnits.md lists them all. Pixels stays the
// default, so a .hud without these lines draws as before.
//
//   BorderedBox     BorderSize(w, h[, unit])   the border's drawn size; Border's
//                                             numbers stay the texture's texels
//   ObjectiveList   Margin(x, y[, unit])       the objectives' inset (stock 8, 8
//                                             px; they wrap the Rect less twice x
//                                             and fill its height less twice y)
//                   Spacing(v[, unit])         the gap between them (stock 2 px)
//                   TextFont("name")           their font (stock gamefont_tiny)
//                   TextScale(sx, sy)          their glyph scale (stock 1, 1)
//   VehicleSeating  Position(x, y, z, unit)    now honours its unit
//   ProceduralBarBitmap                        the glow follows BitmapRect's unit
//
// In a file with AuthoredHeight(N), an ObjectiveList's objectives and a
// VehicleSeating's stack of names follow the file's text: laid out as on a
// screen N high and drawn at the screen's height over N.
// No INI key: the file decides. See hud_relative_units.cpp.
// =============================================================================

void hud_relative_units_install(uintptr_t exe_base);

// A new HUD: every element from the last one is gone.
void hud_relative_units_open();

// From TrueWidescreen's Element::ReadData stand-in, for each property an
// element type's reader hands on: true if it was one of these lines, read.
// Position on a VehicleSeating is noted and still read by the game.
bool hud_relative_units_read(void* element, const hud_number_math::Data* data);

// From TrueWidescreen's Element::WriteData stand-in (the modtools HUD editor):
// the element's lines, as the file had them.
void hud_relative_units_write(const void* element, void* file, int indent);

// From TrueWidescreen at the end of each file's load, for each element the
// file made: the scale its AuthoredHeight draws its text at, when not 1.
void hud_relative_units_made(const uint8_t* element, float textScale);
