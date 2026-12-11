#!/usr/bin/env python3
"""
Apply out-of-tree patches to the aurora submodule at build time.

Run from the repository root before cmake configuration.
"""

import sys
from pathlib import Path

ROOT = Path(__file__).parent.parent
CARD = ROOT / "extern/aurora/lib/dolphin/card.cpp"


def apply(path: Path, old: str, new: str, description: str) -> None:
    # Windows checkouts of the submodule use CRLF, so match and patch on LF
    # text and write the file back with the line endings it already had.
    with path.open(encoding="utf-8", newline="") as f:
        text = f.read()
    crlf = "\r\n" in text
    if crlf:
        text = text.replace("\r\n", "\n")
    if new in text:
        print(f"[patch-aurora] already applied: {description}")
        return
    if old not in text:
        print(f"[patch-aurora] ERROR: anchor not found for: {description}", file=sys.stderr)
        sys.exit(1)
    patched = text.replace(old, new, 1)
    if crlf:
        patched = patched.replace("\n", "\r\n")
    with path.open("w", encoding="utf-8", newline="") as f:
        f.write(patched)
    print(f"[patch-aurora] applied: {description}")


# ---------------------------------------------------------------------------
# card.cpp: prefer local saves/ folder in CARDInit
# ---------------------------------------------------------------------------
apply(
    CARD,
    '#include "../card/CardGciFolder.hpp"',
    '#include "../card/CardGciFolder.hpp"\n#include <SDL3/SDL_filesystem.h>',
    "card.cpp: add SDL_filesystem include",
)

apply(
    CARD,
    "  std::filesystem::path cardWorkingDir;\n"
    "  if (aurora::g_config.userPath != nullptr)\n"
    "    cardWorkingDir = aurora::io::fs_path_from_string(aurora::g_config.userPath);\n"
    "  else\n"
    "    cardWorkingDir = std::filesystem::current_path();",
    "  std::filesystem::path cardWorkingDir;\n"
    "  {\n"
    "    const char* basePath = SDL_GetBasePath();\n"
    "    if (basePath != nullptr) {\n"
    '      std::filesystem::path localSaves = std::filesystem::path(basePath) / "saves";\n'
    "      SDL_free((void*)basePath);\n"
    "      if (std::filesystem::exists(localSaves)) {\n"
    "        cardWorkingDir = localSaves;\n"
    '        Log.info("Using local saves folder: {}", localSaves.string());\n'
    "      }\n"
    "    }\n"
    "    if (cardWorkingDir.empty()) {\n"
    "      if (aurora::g_config.userPath != nullptr)\n"
    "        cardWorkingDir = aurora::io::fs_path_from_string(aurora::g_config.userPath);\n"
    "      else\n"
    "        cardWorkingDir = std::filesystem::current_path();\n"
    "    }\n"
    "  }",
    "card.cpp: prefer local saves/ folder in CARDInit",
)
