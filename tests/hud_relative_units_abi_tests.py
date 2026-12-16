"""Read-only audit of the HUD relative units hooks against all three game PEs.

Usage: python tests/hud_relative_units_abi_tests.py PATH_TO_GAMEDATA
Requires pefile and capstone. Reads the addresses from game_addrs.hpp and the
install guards and layout constants from the module, and checks them against
each executable: every guard's bytes, that no byte a retail guard compares is
one the loader moves, the CALL the install rewrites, the vtable slots that
name the hooked functions, and the field offsets in the code they were read
from. Never loads or executes the game. Not an in-game behaviour test.
"""
import codecs
import re
import struct
import sys
from pathlib import Path

import capstone
import pefile

ROOT = Path(__file__).resolve().parents[1]
source = (ROOT / "PatcherDLL/src/render/hud_relative_units.cpp").read_text()
addresses = (ROOT / "PatcherDLL/src/core/game_addrs.hpp").read_text()

EXES = {"modtools": "BF2_modtools_NoDVD_NoConsole.exe", "steam": "BattlefrontII.exe", "gog": "BattlefrontII_GoG.exe"}
NAMES = ["hud_glow_post_read", "hud_bordered_box_setup", "hud_bordered_box_uv_call", "red_nine_slice_set_tex_coords",
         "hud_bordered_box_vtable", "hud_objective_list_setup_text", "hud_objective_list_owner",
         "hud_objective_list_vtable", "hud_group_width_pixels", "hud_group_height_pixels", "red_text_get_rect",
         "red_text_set_text_scale", "red_font_find", "red_glyph_set_font", "hud_seating_update_state",
         "hud_seating_post_read", "hud_seating_vtable", "hud_red_text_set_text_box"]


def const(name):
    match = re.search(r"constexpr \w+\s+" + name + r"\s*=\s*(0x[0-9A-Fa-f]+|\d+)", source)
    assert match, name
    return int(match.group(1), 0)


def build_addresses(build):
    body = re.search(r"namespace %s \{(.*?)\n\} // namespace %s" % (build, build), addresses, re.S).group(1)
    found = dict(re.findall(r"constexpr uintptr_t (\w+)\s*=\s*(0x[0-9A-Fa-f]+);", body))
    return {name: int(found[name], 16) for name in NAMES}


# ---- the module -------------------------------------------------------------

layout = {name: const(name) for name in (
    "kRed", "kMode", "kGroupWidth", "kGroupHeight", "kRedLocal", "kRedX", "kRedY", "kRedZ", "kRedW", "kVt_Enable",
    "kGlowRed", "kBitmapRectMode", "kRectLeft", "kRectRight", "kRectTop", "kRectBottom", "kGlowWidth", "kGlowHeight",
    "kBorderWidth", "kBorderHeight", "kBorderBitmap", "kListFirst", "kListEnd", "kNodeNext", "kNodeObject",
    "kObjectiveTeam", "kObjectiveState", "kObjectiveText", "kCharacterTeam", "kStateActive", "kStateCompleted",
    "kTextFontPtr", "kTextBoxHeight", "kSeatStates", "kSeatMarkers", "kMarkerStride", "kSeatNames", "kNameStride",
    "kSeatRed", "kNameFont", "kSeatModel", "kFontHeight", "kMaxSeats")}
assert layout == {
    "kRed": 0xB0, "kMode": 0x158, "kGroupWidth": 0x100, "kGroupHeight": 0x104, "kRedLocal": 0x30, "kRedX": 0x60,
    "kRedY": 0x64, "kRedZ": 0x68, "kRedW": 0x6C, "kVt_Enable": 0x04, "kGlowRed": 0x120, "kBitmapRectMode": 0x118,
    "kRectLeft": 0x78, "kRectRight": 0x7C, "kRectTop": 0x80, "kRectBottom": 0x84, "kGlowWidth": 0x378,
    "kGlowHeight": 0x37C, "kBorderWidth": 0x204, "kBorderHeight": 0x208, "kBorderBitmap": 0x210, "kListFirst": 0x204,
    "kListEnd": 0x20C, "kNodeNext": 0x4, "kNodeObject": 0xC, "kObjectiveTeam": 0x0, "kObjectiveState": 0x4,
    "kObjectiveText": 0x10, "kCharacterTeam": 0x134, "kStateActive": 2, "kStateCompleted": 3, "kTextFontPtr": 0x70,
    "kTextBoxHeight": 1000, "kSeatStates": 0x4110, "kSeatMarkers": 0x1410, "kMarkerStride": 0x270,
    "kSeatNames": 0x2C70, "kNameStride": 0x210, "kSeatRed": 0x100, "kNameFont": 0x170, "kSeatModel": 0x42B8,
    "kFontHeight": 0x0E, "kMaxSeats": 10}, layout
core = (ROOT / "PatcherDLL/src/render/hud_relative_units_core.hpp").read_text()
assert "enum Mode : uint8_t { kPixels = 0, kScreen = 1, kViewport = 2, kFrame = 3 };" in core

body = re.search(r"\nbool code_matches\(uintptr_t base, bool modtools\)\n\{(.*?)\n\}\n", source, re.S).group(1)
split = body.index("\n   return guard(")
GUARD = r'guard\(base, a\.(\w+), "[^"]*",\s*((?:"[^"]*"\s*)+),\s*"([x?]+)"\)'
guards = {"modtools": re.findall(GUARD, body[:split]), "retail": re.findall(GUARD, body[split:])}
assert len(guards["modtools"]) == 14 and len(guards["retail"]) == 14, {k: len(v) for k, v in guards.items()}
assert ("call_to(base, a.hud_bordered_box_uv_call, a.red_nine_slice_set_tex_coords)" in source)
for name in ("s_glowPostRead, hooked_GlowPostRead", "s_boxSetup, hooked_BoxSetup", "s_setupText, hooked_SetupText",
             "s_updateSeating, hooked_UpdateSeating", "s_seatingPostRead, hooked_SeatingPostRead"):
    assert "DetourAttach(&(PVOID&)" + name + ")" in source, name


def joined(literals):
    text = "".join(re.findall(r'"([^"]*)"', literals))
    return codecs.decode(text, "unicode_escape").encode("latin1")


# ---- each build ---------------------------------------------------------------

# Field offsets each hook relies on, as displacements in the function they
# were read from: (address name or literal VA per build, required displacements).
# Literal VAs are evidence only (ProceduralBarBitmap's OnRender and SetRect_,
# the bitmap rect setup, RedInterfaceElement::SetPosition(x, y)).
EVIDENCE = {
    "modtools": {"glow_on_render": 0x006BA210, "bitmap_rect_setup": 0x00698790, "set_position": 0x00828580},
    "steam":    {"glow_on_render": 0x00566DC0, "glow_set_rect": 0x00566BE0, "bitmap_rect_setup": 0x0054D590,
                 "set_position": 0x006C0820},
    "gog":      {"glow_on_render": 0x00567B40, "glow_set_rect": 0x00567960, "bitmap_rect_setup": 0x0054E2E0,
                 "set_position": 0x006C18B0},
}
OFFSETS = [
    ("glow_on_render", {0x378, 0x37C}),
    ("glow_set_rect", {0x78, 0x7C, 0x80, 0x84}),
    ("bitmap_rect_setup", {0x118, 0xB0}),
    ("set_position", {0x60, 0x64, 0x6C}),
    ("hud_bordered_box_setup", {0x204, 0x208, 0x20C, 0x210}),
    ("hud_objective_list_setup_text", {0x204, 0x208, 0x20C, 0x134, 0x4, 0x8, 0xC}),
    ("hud_objective_list_owner", {0x218}),
    ("hud_group_width_pixels", {0x100, 0x158}),
    ("hud_group_height_pixels", {0x104, 0x158}),
    ("red_text_set_text_scale", {0x98, 0x9C}),
    ("red_glyph_set_font", {0x70}),
    ("hud_seating_update_state", {0x1410, 0x2C70, 0x2DE0, 0x42B8, 0x160, 0x164, 0xE}),
]


def check(build, gamedata):
    pe = pefile.PE(str(Path(gamedata) / EXES[build]), fast_load=True)
    pe.parse_data_directories(directories=[pefile.DIRECTORY_ENTRY["IMAGE_DIRECTORY_ENTRY_BASERELOC"]])
    base = pe.OPTIONAL_HEADER.ImageBase
    moved = set()
    for block in getattr(pe, "DIRECTORY_ENTRY_BASERELOC", []):
        for entry in block.entries:
            if entry.type == 3:
                moved.update(range(entry.rva, entry.rva + 4))
    image = pe.get_memory_mapped_image()
    a = build_addresses(build)
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    md.detail = True

    def at(va, n):
        return image[va - base:va - base + n]

    def u32(va):
        return struct.unpack("<I", at(va, 4))[0]

    def target(va):   # through an incremental-link JMP rel32 (modtools)
        code = at(va, 5)
        return va + 5 + struct.unpack("<i", code[1:])[0] if code[0] == 0xE9 else va

    # The guards.
    for name, literals, mask in guards["modtools" if build == "modtools" else "retail"]:
        want = joined(literals)
        assert len(want) == len(mask), (build, name)
        have = at(a[name], len(mask))
        for i, m in enumerate(mask):
            if m == "x":
                assert have[i] == want[i], (build, name, i, have.hex(" "), want.hex(" "))
                if build != "modtools":
                    assert a[name] - base + i not in moved, (build, name, "compares a moved byte", i)

    # The CALL the install rewrites.
    site = a["hud_bordered_box_uv_call"]
    code = at(site, 5)
    assert code[0] == 0xE8 and site + 5 + struct.unpack("<i", code[1:])[0] == a["red_nine_slice_set_tex_coords"], build
    # SetupElements reaches it, and hands its bitmap (+0x210) in ECX.
    assert a["hud_bordered_box_setup"] < site < a["hud_bordered_box_setup"] + 0x200, build

    # The vtables: VehicleSeating's PostReadSetup (+0x24); BorderedBox's
    # PostReadSetup ends in SetupElements; ObjectiveList's Update (+0x2C) calls
    # GetOwner and SetupText.
    def reaches(fn, wanted, length=0x120):
        found = set()
        for ins in md.disasm(at(fn, length), fn):
            if ins.mnemonic in ("call", "jmp") and ins.operands and ins.operands[0].type == capstone.x86.X86_OP_IMM:
                found.add(target(ins.operands[0].imm))
            if ins.mnemonic == "ret":
                break
        return set(wanted) <= found
    assert target(u32(a["hud_seating_vtable"] + 0x24)) == a["hud_seating_post_read"], build
    assert reaches(target(u32(a["hud_bordered_box_vtable"] + 0x24)), [a["hud_bordered_box_setup"]], 0x20), build
    assert reaches(target(u32(a["hud_objective_list_vtable"] + 0x2C)),
                   [a["hud_objective_list_owner"], a["hud_objective_list_setup_text"]]), build

    # The field offsets.
    sites = dict(a)
    sites.update(EVIDENCE[build])
    for name, wanted in OFFSETS:
        if name not in sites:
            continue
        fn = sites[name]
        seen = set()
        for ins in md.disasm(at(fn, 0x400), fn):
            for op in ins.operands:   # a displacement, or an offset added to a base (ADD reg, 0x2C70)
                if op.type == capstone.x86.X86_OP_MEM:
                    seen.add(op.mem.disp & 0xFFFFFFFF)
                elif op.type == capstone.x86.X86_OP_IMM and ins.mnemonic in ("add", "sub", "lea", "imul"):
                    seen.add(op.imm & 0xFFFFFFFF)
            if ins.mnemonic == "ret":
                break
        assert wanted <= seen, (build, name, sorted(hex(d) for d in wanted - seen))

    # SetupText's fixed numbers: the 8 px inset written as an immediate, the
    # objective's text at +0x10 (LEA reg,[reg+0x10]).
    text = list(md.disasm(at(a["hud_objective_list_setup_text"], 0x300), a["hud_objective_list_setup_text"]))
    assert any("0x41000000" in i.op_str for i in text), build
    assert any(i.mnemonic == "lea" and i.op_str.endswith("+ 0x10]") for i in text), build
    print("ok   %-8s %d guards, the SetTexCoords CALL, 3 vtables, %d offset sets" %
          (build, len(guards["modtools" if build == "modtools" else "retail"]), len(OFFSETS)))


if __name__ == "__main__":
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    for build in EXES:
        check(build, sys.argv[1])
    print("HUD relative units ABI audit passed.")
