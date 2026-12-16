#!/usr/bin/env python3
"""Parses every `.jai` file in the tree with the Jai grammar and reports how many have errors.

The files are only parsed, never compiled or run, so `corpus/upstream` (untrusted third-party code)
is safe to read here. The check fails when a file under `stdlib/` or `examples/` has an `ERROR` or
`MISSING` node. The corpus rate is printed, and fails only above `--max-corpus-rate`.

    python3 test/error_rate.py --jacket /path/to/jacket
    python3 test/error_rate.py --jacket /path/to/jacket --list      # name the files with errors

`--jacket` names a checkout of the jacket repository, the source of the files to parse. Inside that
checkout (editors/jacket-zed/grammar) it is found on its own.
"""

import argparse
import re
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

GRAMMAR = Path(__file__).resolve().parent.parent

# Trees that must parse without errors, and trees that are only measured.
STRICT = ("stdlib", "examples")
MEASURED = ("corpus/upstream",)

RESULT = re.compile(r"^(?P<path>.+?)\s+Parse:.*\((?P<error>ERROR|MISSING)")


def find_cli() -> str:
    cli = shutil.which("tree-sitter")
    if cli is None:
        sys.exit(
            "tree-sitter was not found on PATH.\n"
            "Install it with `npm install -g tree-sitter-cli` or `cargo install tree-sitter-cli`."
        )
    return cli


def jai_files(directory: Path) -> list[Path]:
    return sorted(directory.rglob("*.jai")) if directory.is_dir() else []


def failing(cli: str, files: list[Path]) -> list[Path]:
    """The files that parse with an `ERROR` or `MISSING` node, in `files` order."""
    if not files:
        return []
    with tempfile.NamedTemporaryFile("w", suffix=".txt") as paths:
        paths.write("\n".join(str(f) for f in files))
        paths.flush()
        run = subprocess.run(
            [cli, "parse", "--quiet", "--paths", paths.name],
            cwd=GRAMMAR,
            capture_output=True,
            text=True,
        )
    bad = []
    for line in run.stdout.splitlines():
        found = RESULT.match(line.strip())
        if found:
            bad.append(Path(found["path"].strip()))
    if run.returncode not in (0, 1) and not bad:
        sys.exit(f"tree-sitter parse failed:\n{run.stderr}")
    return bad


def find_jacket(given: str | None) -> Path:
    """The jacket checkout to read files from: `given`, else the one this folder sits in."""
    if given is None:
        for parent in GRAMMAR.parents:
            if (parent / "stdlib").is_dir() and (parent / "examples").is_dir():
                return parent
        sys.exit(
            "this grammar is not inside a jacket checkout; pass --jacket DIR "
            "(git clone https://github.com/matteopolak/jacket)."
        )
    root = Path(given).resolve()
    if not (root / "stdlib").is_dir() or not (root / "examples").is_dir():
        sys.exit(f"{root} is not a jacket checkout (no stdlib/ and examples/).")
    return root


def main() -> int:
    parser = argparse.ArgumentParser(
        description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter
    )
    parser.add_argument(
        "--jacket", default=None, metavar="DIR", help="a jacket checkout to parse"
    )
    parser.add_argument(
        "--list", action="store_true", help="name every file that has an error"
    )
    parser.add_argument(
        "--max-corpus-rate",
        type=float,
        default=None,
        metavar="PERCENT",
        help="fail when more than this percentage of corpus files have errors",
    )
    args = parser.parse_args()
    cli = find_cli()
    root = find_jacket(args.jacket)

    failed = False
    for group, strict in [(STRICT, True), (MEASURED, False)]:
        for name in group:
            files = jai_files(root / name)
            if not files:
                print(f"{name}: no .jai files (not fetched?)")
                continue
            bad = failing(cli, files)
            rate = 100.0 * len(bad) / len(files)
            print(f"{name}: {len(bad)} of {len(files)} files have errors ({rate:.2f}%)")
            if args.list or (strict and bad):
                for path in bad:
                    print(f"  {path.relative_to(root)}")
            if strict and bad:
                failed = True
            if (
                not strict
                and args.max_corpus_rate is not None
                and rate > args.max_corpus_rate
            ):
                print(f"  above the allowed {args.max_corpus_rate}%")
                failed = True
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
