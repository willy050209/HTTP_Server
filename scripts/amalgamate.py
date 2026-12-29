#!/usr/bin/env python3
# filepath: scripts/amalgamate.py
"""
Amalgamates modular headers in src/detail/*.hpp into the single-header
distribution file include/httplib23.hpp.

Usage:
    python scripts/amalgamate.py          # Regenerate include/httplib23.hpp
    python scripts/amalgamate.py --check  # Verify include/httplib23.hpp is up to date
"""

from __future__ import annotations

import pathlib
import re
import sys

ROOT_DIR = pathlib.Path(__file__).resolve().parent.parent
DETAIL_DIR = ROOT_DIR / "src" / "detail"
OUTPUT_FILE = ROOT_DIR / "include" / "httplib23.hpp"

# Deterministic topological module order.
MODULES: list[str] = [
    "platform.hpp",
    "compat.hpp",
    "types.hpp",
    "utils.hpp",
    "logger.hpp",
    "http_message.hpp",
    "openapi.hpp",
    "router.hpp",
    "compression.hpp",
    "middleware.hpp",
    "multiplexer.hpp",
    "io_uring_proactor.hpp",
    "thread_pool.hpp",
    "websocket.hpp",
    "tls.hpp",
    "session.hpp",
    "server.hpp",
    "client.hpp",
]

PRAGMA_ONCE_RE = re.compile(r"^\s*#pragma\s+once\s*$")
LOCAL_INCLUDE_RE = re.compile(r'^\s*#include\s+"(?:detail/)?([a-zA-Z0-9_\-/]+\.hpp)"\s*$')

HEADER_BANNER = """\
// filepath: include/httplib23.hpp
// AUTO-GENERATED FILE — DO NOT EDIT DIRECTLY.
// Edit modular sources under src/detail/ and regenerate with:
//   python scripts/amalgamate.py
/**
 * @file httplib23.hpp
 * @brief Single-header distribution of httplib23 (auto-generated from src/detail/ modules).
 *        Modern C++23 high-concurrency HTTP/1.1 Server & Client with C++14/17/20 compatibility.
 *        httplib23 單一標頭發行版（由 src/detail/ 模組自動合併生成）。
 *        支援 C++14/17/20/23 全標準相容之高併發 HTTP/1.1 伺服器與客戶端。
 */
#ifndef HTTPLIB23_HPP
#define HTTPLIB23_HPP
"""

FOOTER_BANNER = "\n#endif // HTTPLIB23_HPP\n"


def build_amalgamated_content() -> str:
    module_set = set(MODULES)
    parts: list[str] = [HEADER_BANNER]

    for module_name in MODULES:
        module_path = DETAIL_DIR / module_name
        if not module_path.is_file():
            raise FileNotFoundError(f"Missing module header: {module_path}")

        raw_text = module_path.read_text(encoding="utf-8")
        raw_lines = raw_text.splitlines()
        cleaned_lines: list[str] = []

        for line in raw_lines:
            if PRAGMA_ONCE_RE.match(line):
                continue
            inc_match = LOCAL_INCLUDE_RE.match(line)
            if inc_match and inc_match.group(1) in module_set:
                continue
            cleaned_lines.append(line)

        # Strip leading/trailing blank lines inside each module chunk.
        while cleaned_lines and not cleaned_lines[0].strip():
            cleaned_lines.pop(0)
        while cleaned_lines and not cleaned_lines[-1].strip():
            cleaned_lines.pop()

        parts.append(f"\n// >>> BEGIN MODULE: src/detail/{module_name}\n")
        parts.append("\n".join(cleaned_lines))
        parts.append(f"\n// <<< END MODULE: src/detail/{module_name}\n")

    parts.append(FOOTER_BANNER)
    return "".join(parts)


def main() -> int:
    check_mode = "--check" in sys.argv[1:]
    expected = build_amalgamated_content()

    if check_mode:
        if not OUTPUT_FILE.is_file():
            print(f"[ERROR] Missing generated header: {OUTPUT_FILE}", file=sys.stderr)
            return 1
        actual = OUTPUT_FILE.read_text(encoding="utf-8").replace("\r\n", "\n")
        if actual != expected:
            print(
                "[ERROR] include/httplib23.hpp is out of sync with src/detail/*.hpp!\n"
                "Run: python scripts/amalgamate.py",
                file=sys.stderr,
            )
            return 1
        print("[OK] include/httplib23.hpp is up to date with src/detail/*.hpp.")
        return 0

    OUTPUT_FILE.parent.mkdir(parents=True, exist_ok=True)
    OUTPUT_FILE.write_text(expected, encoding="utf-8", newline="\n")
    print(f"[OK] Amalgamated {len(MODULES)} modules into {OUTPUT_FILE}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
