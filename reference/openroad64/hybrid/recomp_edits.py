"""OpenRoad64's edits to the RoadRash64Recompiled clone, re-applied by tools/rr.py.

The clone is not part of this repo (RoadRash64Recompiled/ is ignored), so these
small changes live here instead of as a patch: each one finds a piece of the
recomp's original source and puts our text before or after it, unless it is
there already (its marker is found). A fresh clone gets them all on the next
`python tools/rr.py test`.

(rr.py also adds the hybrid include lines to native/CMakeLists.txt and
native/src/rr64_native.hpp itself.)
"""
import re
from pathlib import Path

# (file in the clone, marker that means "already applied", anchor text, "before"/"after", text to add)
EDITS = [
    # RT64: OPENROAD64_DUMP_TEXTURES=<folder> saves every texture used (for tools/make_font_pack.py).
    ("native/lib/rt64/src/hle/rt64_state.cpp",
     "OPENROAD64_DUMP_TEXTURES",
     "        this->checkInterrupts = checkInterrupts;\n",
     "after",
     "\n"
     "        // OpenRoad64: set OPENROAD64_DUMP_TEXTURES=<folder> to save every texture used (for making texture packs).\n"
     "        if (const char *dumpDir = std::getenv(\"OPENROAD64_DUMP_TEXTURES\"); (dumpDir != nullptr) && (dumpDir[0] != '\\0')) {\n"
     "            dumpingTexturesDirectory = std::filesystem::u8path(dumpDir);\n"
     "            std::filesystem::create_directories(dumpingTexturesDirectory);\n"
     "        }\n"),

    # Quit straight away: no "Are you sure you want to quit?" prompt.
    ("native/lib/RecompFrontend/recompui/src/base/ui_state.cpp",
     "OpenRoad64: quit straight away",
     "void recompui::open_quit_game_prompt() {\n",
     "after",
     "    // OpenRoad64: quit straight away, no \"Are you sure you want to quit?\" prompt.\n"
     "    ultramodern::quit();\n"
     "    return;\n"),

    # The main menu's rows are drawn by OpenRoad64 (src/game/ui/main_menu.cpp, via hybrid/hooks.cpp).
    ("native/src/rr64_online_menu.cpp",
     "openroad64_main_menu_draw",
     "extern \"C\" void rr64_online_main_menu_draw(unsigned char *rdram, void *context) {\n",
     "before",
     "#ifdef OPENROAD64_HYBRID\n"
     "extern \"C\" void openroad64_main_menu_draw(uint8_t *rdram, recomp_context *ctx);\n"
     "#endif\n"),
    ("native/src/rr64_online_menu.cpp",
     "OpenRoad64 draws every main-menu row",
     "extern \"C\" void rr64_online_main_menu_draw(unsigned char *rdram, void *context) {\n"
     "    if (!rdram || !context) return;\n",
     "after",
     "#ifdef OPENROAD64_HYBRID\n"
     "    // OpenRoad64 draws every main-menu row (src/game/ui/main_menu.cpp).\n"
     "    openroad64_main_menu_draw(rdram, static_cast<recomp_context *>(context));\n"
     "    return;\n"
     "#endif\n"),

    # Mouse (hybrid/mouse.cpp): which input is active, cursor visibility, clicks as A / B.
    ("native/src/main.cpp",
     'extern "C" uint16_t openroad64_mouse_buttons()',
     "bool get_local_input_with_road_rumble(",
     "before",
     "#ifdef OPENROAD64_HYBRID\n"
     "extern \"C\" uint16_t openroad64_mouse_buttons();\n"
     "extern \"C\" void openroad64_input_update(uint16_t pad_buttons, float stick_x, float stick_y);\n"
     "extern \"C\" bool openroad64_mouse_active();\n"
     "#endif\n"
     "\n"),
    ("native/src/main.cpp",
     "openroad64_input_update(*buttons",
     "    if (got_response && buttons != nullptr) {\n"
     "        apply_responsive_menu_navigation(profile_index, *buttons, x, y);\n",
     "before",
     "#ifdef OPENROAD64_HYBRID\n"
     "    // Whichever of gamepad/keyboard or mouse was used last is active; the cursor\n"
     "    // shows only while the mouse is (and never in a race).\n"
     "    if (got_response && buttons && profile_index == 0) {\n"
     "        openroad64_input_update(*buttons, x ? *x : 0.0f, y ? *y : 0.0f);\n"
     "        if (!recompinput::game_input_disabled() && recompinput::game_window_focused()) {\n"
     "            const bool racing = rr64_is_race_mode_active() != 0;\n"
     "            recompui::set_cursor_visible(openroad64_mouse_active() && !racing);\n"
     "            if (!dismissal_input_blocked && !racing) {\n"
     "                *buttons |= openroad64_mouse_buttons();\n"
     "            }\n"
     "        }\n"
     "    }\n"
     "#endif\n"),
]


def _anchor_pattern(anchor: str) -> re.Pattern:
    # The recomp's files mix LF and CRLF line ends: match either.
    return re.compile(r"\r*\n".join(re.escape(line) for line in anchor.split("\n")))


def apply(recomp: Path) -> list[str]:
    """Apply any missing edits; returns the files changed."""
    changed = []
    for rel, marker, anchor, where, text in EDITS:
        path = recomp / rel
        if not path.exists():
            raise SystemExit(f"recomp_edits: {rel} not found (is the clone at {recomp}?)")
        src = path.read_bytes().decode("utf-8")
        if marker in src:
            continue
        m = _anchor_pattern(anchor).search(src)
        if m is None:
            raise SystemExit(f"recomp_edits: can't find where to edit {rel} (the recomp changed?)")
        eol = "\r\n" if "\r" in m.group(0) else "\n"
        add = text.replace("\n", eol)
        pos = m.end() if where == "after" else m.start()
        path.write_bytes((src[:pos] + add + src[pos:]).encode("utf-8"))
        changed.append(rel)
    return changed
