#!/usr/bin/env python3
"""Generate dispatch.c: PS1 code-address → native function-pointer table.

Scans every .c file under src/ for function definitions named *_<8-hex-digit>
and builds a lookup table from the PS1 address to the native function.

For overlay functions that share addresses (50 overlays loaded into the same slot),
the table is keyed by (address, overlay_id).

Usage:
    python3 port/gen/dispatch.py > build/native/gen/dispatch.c
"""
import os
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
OUT = ROOT / "build" / "native" / "gen" / "dispatch.cpp"

# Match a C function definition: starts at column 0, has return type, name with _HEX suffix,
# parameter list, and opening brace. Excludes data symbols, jump tables, and asm-only externs.
RE_FUNC_DEF = re.compile(
    r'^[A-Za-z_]\w*(?:\s*\*)*'          # return type (may have pointer stars)
    r'\s+(\w+_([0-9A-Fa-f]{8}))'        # function name with address suffix
    r'\s*\([^)]*\)\s*\{',               # parameter list + opening brace
    re.MULTILINE,
)

# Also match function declarations (with extern or just type + name + params + ;) in headers
RE_FUNC_DECL = re.compile(
    r'^\s*(?:extern\s+)?'
    r'[A-Za-z_]\w*(?:\s*\*)*'
    r'\s+(\w+_([0-9A-Fa-f]{8}))'
    r'\s*\([^)]*\)\s*;',
    re.MULTILINE,
)

# Skip patterns: data symbols, jump tables, asm labels
SKIP_PREFIXES = ('D_', 'jtbl_', 'gas_', 'str_', 'pad_')

# Overlay directory → overlay key (matches build system naming)
OVERLAY_DIR = ROOT / "src" / "overlays"
MINIGAME_DIRS = {
    "ski_kidz_racing": "mini1",
    "specter_boxing": "mini2",
    "banana": "mini3",
}


def classify_source(path: Path):
    """Return (image_key, overlay_name) for a source file."""
    rel = path.relative_to(ROOT / "src")
    parts = rel.parts
    if parts[0] == "overlays" and len(parts) > 1:
        return ("bns", parts[1])
    if parts[0] == "minigames" and len(parts) > 1:
        mg = parts[1]
        return (MINIGAME_DIRS.get(mg, mg), mg)
    return ("main", None)


C_ONLY_GAME_FILES = {
    "src/game/camera/camera.c",
    "src/game/collision/collision.c",
    "src/game/collision/ground.c",
    "src/game/core/cdload.c",
    "src/game/core/ingame.c",
    "src/game/debug/debug_menu.c",
    "src/game/debug/debug_mon.c",
    "src/game/effects/effect.c",
    "src/game/enemies/enemy_shot.c",
    "src/game/enemies/zako_util.c",
    "src/game/gadgets/gadget.c",
    "src/game/gadgets/projectile.c",
    "src/game/gadgets/slingshot.c",
    "src/game/graphics/model.c",
    "src/game/graphics/trail.c",
    "src/game/items/item.c",
    "src/game/math/math.c",
    "src/game/mechanisms/door.c",
    "src/game/mechanisms/message_obj.c",
    "src/game/monkeys/monkey.c",
    "src/game/player/player_shot.c",
    "src/game/rooms/room_area.c",
    "src/game/rooms/room_enter.c",
    "src/game/save/card.c",
    "src/game/sound/snd.c",
    "src/game/sound/sound.c",
    "src/game/ui/message_window.c",
    "src/game/ui/pause.c",
    "src/game/ui/text.c",
}


def is_c_linkage(path: Path):
    """True if this file is compiled as C (C linkage), false if C++ (mangled)."""
    rel = str(path.relative_to(ROOT))
    if rel in C_ONLY_GAME_FILES:
        return True
    parts = Path(rel).parts
    if parts[0] == "src" and len(parts) > 1:
        if parts[1] == "overlays":
            return True
        if parts[1] == "minigames":
            return True
    return False


def scan_functions():
    """Scan all .c files for function definitions with address suffixes.
    Returns dict: (image_key, overlay_name, addr_hex) -> (func_name, c_linkage)"""
    funcs = {}
    for src_dir in [ROOT / "src"]:
        for path in src_dir.rglob("*.c"):
            image_key, overlay_name = classify_source(path)
            c_link = is_c_linkage(path)
            with open(path, errors="replace") as f:
                text = f.read()
            for m in RE_FUNC_DEF.finditer(text):
                name = m.group(1)
                addr = m.group(2).upper()
                if any(name.startswith(p) for p in SKIP_PREFIXES):
                    continue
                key = (image_key, overlay_name, addr)
                if key not in funcs:
                    funcs[key] = (name, c_link)
    return funcs


def generate():
    funcs = scan_functions()

    # Separate main EXE functions from overlay/minigame functions
    main_funcs = {}      # addr -> (name, c_linkage)
    overlay_funcs = {}   # (overlay_name, addr) -> (name, c_linkage)
    mini_funcs = {}      # (mini_key, addr) -> (name, c_linkage)

    for (image_key, overlay_name, addr), (name, c_link) in funcs.items():
        if image_key == "main":
            main_funcs[addr] = (name, c_link)
        elif image_key == "bns":
            overlay_funcs[(overlay_name, addr)] = (name, c_link)
        else:
            mini_funcs[(image_key, addr)] = (name, c_link)

    # Collect all unique overlay names
    overlay_names = sorted(set(ov for (ov, _) in overlay_funcs))

    lines = [
        "/* dispatch.cpp: PS1 code-address → native function-pointer table.",
        f" * Generated by port/gen/dispatch.py. {len(main_funcs)} main, "
        f"{len(overlay_funcs)} overlay, {len(mini_funcs)} minigame functions. */",
        "#include \"native/psx_mem.h\"",
        "#include <cstddef>",
        "#include <cstdio>",
        "#include <cstdlib>",
        "#include <cstring>",
        "",
        "typedef void (*dispatch_fn)(void);",
        "",
    ]

    # Forward declarations with correct linkage
    cpp_names = set()
    c_names = set()
    for (name, c_link) in main_funcs.values():
        (c_names if c_link else cpp_names).add(name)
    for (name, c_link) in overlay_funcs.values():
        (c_names if c_link else cpp_names).add(name)
    for (name, c_link) in mini_funcs.values():
        (c_names if c_link else cpp_names).add(name)

    if cpp_names:
        for name in sorted(cpp_names):
            lines.append(f"extern void {name}(void);")
    if c_names:
        lines.append("")
        lines.append("extern \"C\" {")
        for name in sorted(c_names):
            lines.append(f"void {name}(void);")
        lines.append("}")

    lines.extend(["", "/* ---- Main EXE dispatch ---- */", ""])

    # Main table: sorted array for binary search
    main_sorted = sorted(main_funcs.items(), key=lambda x: int(x[0], 16))
    lines.append(f"static const struct {{ psx_addr_t addr; dispatch_fn fn; }} main_table[] = {{")
    for addr, (name, _) in main_sorted:
        lines.append(f"    {{ 0x{addr}, (dispatch_fn){name} }},")
    lines.append("};")
    lines.append(f"#define MAIN_TABLE_SIZE {len(main_sorted)}")

    # Overlay sub-tables
    lines.extend(["", "/* ---- Overlay dispatch sub-tables ---- */", ""])

    overlay_id_map = {name: i for i, name in enumerate(overlay_names)}
    lines.append(f"#define OVERLAY_COUNT {len(overlay_names)}")

    for ov_name in overlay_names:
        ov_funcs = {addr: name for (ov, addr), (name, _) in overlay_funcs.items() if ov == ov_name}
        ov_sorted = sorted(ov_funcs.items(), key=lambda x: int(x[0], 16))
        c_name = ov_name.replace("-", "_")
        lines.append(f"static const struct {{ psx_addr_t addr; dispatch_fn fn; }} ov_{c_name}_table[] = {{")
        for addr, name in ov_sorted:
            lines.append(f"    {{ 0x{addr}, (dispatch_fn){name} }},")
        lines.append("};")

    # Overlay directory
    lines.extend(["", "typedef struct { const void *table; int count; const char *name; } OverlayDir;"])
    lines.append("static const OverlayDir overlay_dir[] = {")
    for ov_name in overlay_names:
        c_name = ov_name.replace("-", "_")
        count = sum(1 for (ov, _) in overlay_funcs if ov == ov_name)
        lines.append(f"    {{ ov_{c_name}_table, {count}, \"{ov_name}\" }},")
    lines.append("};")

    # Overlay name → id mapping function
    lines.extend([
        "",
        "extern \"C\" int dispatch_overlay_id(const char *name) {",
        "    for (int i = 0; i < OVERLAY_COUNT; i++)",
        "        if (std::strcmp(overlay_dir[i].name, name) == 0) return i;",
        "    return -1;",
        "}",
    ])

    # Active overlay tracking
    lines.extend([
        "",
        "static int active_overlay = -1;",
        "",
        "extern \"C\" void dispatch_set_overlay(int id) { active_overlay = id; }",
        "extern \"C\" int dispatch_get_overlay(void) { return active_overlay; }",
        "",
    ])

    # Binary search helper
    lines.extend([
        "static dispatch_fn bsearch_dispatch(psx_addr_t addr, const void *table, int count) {",
        "    typedef struct { psx_addr_t addr; dispatch_fn fn; } Entry;",
        "    const Entry *entries = (const Entry *)table;",
        "    int lo = 0, hi = count - 1;",
        "    while (lo <= hi) {",
        "        int mid = (lo + hi) / 2;",
        "        if (entries[mid].addr == addr) return entries[mid].fn;",
        "        if (entries[mid].addr < addr) lo = mid + 1;",
        "        else hi = mid - 1;",
        "    }",
        "    return NULL;",
        "}",
        "",
    ])

    # Main dispatch function (extern "C" for use from C code via PSX_CALL)
    lines.extend([
        "extern \"C\" void *psx_dispatch(psx_addr_t code_addr) {",
        "    dispatch_fn fn;",
        "",
        "    /* Try main EXE table first */",
        "    fn = bsearch_dispatch(code_addr, main_table, MAIN_TABLE_SIZE);",
        "    if (fn) return (void *)fn;",
        "",
        "    /* Try active overlay */",
        "    if (active_overlay >= 0 && active_overlay < OVERLAY_COUNT) {",
        "        fn = bsearch_dispatch(code_addr, overlay_dir[active_overlay].table,",
        "                              overlay_dir[active_overlay].count);",
        "        if (fn) return (void *)fn;",
        "    }",
        "",
        "    /* Miss: fatal */",
        "    fprintf(stderr, \"psx_dispatch: unresolved address 0x%08X (overlay=%d)\\n\",",
        "            (unsigned)code_addr, active_overlay);",
        "    abort();",
        "}",
        "",
    ])

    os.makedirs(OUT.parent, exist_ok=True)
    with open(OUT, "w") as f:
        f.write("\n".join(lines))

    print(f"wrote {OUT}: {len(main_funcs)} main + {len(overlay_funcs)} overlay + {len(mini_funcs)} mini"
          f" ({len(cpp_names)} C++, {len(c_names)} C linkage)")


if __name__ == "__main__":
    generate()
