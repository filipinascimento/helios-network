#!/usr/bin/env python3
from __future__ import annotations

import argparse
import re
import sys
from pathlib import Path


RUNTIME_EXPORTS = ("_malloc", "_free", "_calloc")
DEFAULT_HEADER_GLOBS = ("src/native/include/helios/*.h",)


def load_symbols(path: Path) -> list[str]:
    text = path.read_text(encoding="utf-8")
    symbols: list[str] = []
    for line in text.splitlines():
        stripped = line.strip()
        if not stripped or stripped.startswith("#"):
            continue
        symbols.append(stripped)
    return symbols


def project_root() -> Path:
    return Path(__file__).resolve().parents[1]


def parse_wasm_export_symbols(root: Path, header_globs: list[str] | None = None) -> list[str]:
    patterns = header_globs or list(DEFAULT_HEADER_GLOBS)
    headers: list[Path] = []
    for pattern in patterns:
        headers.extend(sorted(root.glob(pattern)))
    if not headers:
        raise RuntimeError("No headers matched export scan patterns")

    symbols: list[str] = list(RUNTIME_EXPORTS)
    seen = set(symbols)
    declaration_pattern = re.compile(r"(?m)^\s*CX_WASM_EXPORT\b(?P<declaration>[^;]+);")
    for header in headers:
        text = header.read_text(encoding="utf-8")
        for match in declaration_pattern.finditer(text):
            declaration = match.group("declaration")
            before_paren = declaration.split("(", 1)[0]
            name_match = re.search(r"\b([A-Za-z_]\w*)\s*$", before_paren)
            if not name_match:
                line = text.count("\n", 0, match.start()) + 1
                raise RuntimeError(f"Could not parse CX_WASM_EXPORT declaration at {header}:{line}")
            symbol = f"_{name_match.group(1)}"
            if symbol in seen:
                line = text.count("\n", 0, match.start()) + 1
                raise RuntimeError(f"Duplicate WASM export marker for {symbol} at {header}:{line}")
            seen.add(symbol)
            symbols.append(symbol)
    return symbols


def check_symbols(generated: list[str], reference: list[str], reference_path: Path) -> int:
    generated_set = set(generated)
    reference_set = set(reference)
    missing = sorted(reference_set - generated_set)
    extra = sorted(generated_set - reference_set)
    duplicate_generated = sorted({symbol for symbol in generated if generated.count(symbol) > 1})
    if not missing and not extra and not duplicate_generated:
        return 0

    print(f"Generated WASM exports differ from {reference_path}:", file=sys.stderr)
    if missing:
        print("Missing exports:", file=sys.stderr)
        for symbol in missing:
            print(f"  {symbol}", file=sys.stderr)
    if extra:
        print("Extra exports:", file=sys.stderr)
        for symbol in extra:
            print(f"  {symbol}", file=sys.stderr)
    if duplicate_generated:
        print("Duplicate generated exports:", file=sys.stderr)
        for symbol in duplicate_generated:
            print(f"  {symbol}", file=sys.stderr)
    return 1


def emit_symbols(symbols: list[str], output_format: str) -> None:
    if output_format == "make":
        print(",".join(symbols), end="")
        return
    print("\n".join(symbols))


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument(
        "--file",
        default=None,
        help="Read a legacy symbol text file instead of scanning CX_WASM_EXPORT headers.",
    )
    parser.add_argument(
        "--check-file",
        default=None,
        help="Compare generated CX_WASM_EXPORT symbols against a reference text file.",
    )
    parser.add_argument(
        "--header-glob",
        action="append",
        default=None,
        help="Header glob to scan relative to the project root. May be passed more than once.",
    )
    parser.add_argument(
        "--format",
        choices=("make", "lines"),
        default="lines",
        help="Output format: 'make' for comma-separated, 'lines' for newline-separated.",
    )
    args = parser.parse_args()

    root = project_root()
    if args.file:
        symbols = load_symbols(Path(args.file))
    else:
        symbols = parse_wasm_export_symbols(root, args.header_glob)

    if args.check_file:
        return check_symbols(symbols, load_symbols(Path(args.check_file)), Path(args.check_file))

    emit_symbols(symbols, args.format)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
