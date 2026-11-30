#!/usr/bin/env python3
"""Format first-party C/C++ or lint the translation units in a build."""
import argparse
from concurrent.futures import ThreadPoolExecutor
import json
from pathlib import Path
import re
import shutil
import subprocess

EXTENSIONS = {".c", ".h", ".cc", ".cpp", ".cxx", ".hh", ".hpp", ".hxx"}


def first_party(path, root, trees):
    if not path.is_relative_to(root):
        return False
    parts = path.relative_to(root).parts
    return bool(parts) and parts[0] in trees and not any(
        name.startswith(".") or name in {"build", "third_party"} for name in parts[1:]
    )


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("mode", choices=("format", "format-check", "tidy"))
    parser.add_argument("--root", type=Path, required=True)
    parser.add_argument("--tree", action="append", required=True)
    parser.add_argument("--tool")
    parser.add_argument("--build-dir", type=Path)
    parser.add_argument("--target")
    args = parser.parse_args()
    root = args.root.resolve()
    trees = args.tree
    name = "clang-tidy" if args.mode == "tidy" else "clang-format"
    executable = args.tool or shutil.which(name)
    if not executable:
        parser.error(f"Install {name} and put it on PATH or configure its CMake executable path")

    if args.mode != "tidy":
        sources = sorted(
            path for tree in trees for path in (root / tree).rglob("*")
            if path.suffix in EXTENSIONS and first_party(path, root, trees) and path.is_file()
        )
        flags = ["--dry-run", "--Werror"] if args.mode == "format-check" else ["-i"]
        print(f"{name}: {len(sources)} first-party source and header files", flush=True)
        return subprocess.run([executable, "--style=file", *flags, *sources], cwd=root).returncode

    if not args.build_dir:
        parser.error("--build-dir is required for tidy")
    database = args.build_dir / "compile_commands.json"
    entries = json.loads(database.read_text())
    units = set()
    for entry in entries:
        path = (Path(entry["directory"]) / entry["file"]).resolve()
        if path.suffix in {".c", ".cc", ".cpp", ".cxx"} and first_party(path, root, trees):
            units.add(path)
    if not units:
        parser.error(f"No first-party translation units in {database}")
    header_trees = "|".join(re.escape(tree) for tree in trees)
    options = [f"-p={database.parent}", f"--config-file={root / '.clang-tidy'}",
               f"--header-filter=^{re.escape(str(root))}/({header_trees})/",
               "--exclude-header-filter=.*/third_party/.*"]
    if args.target:
        options.append(f"--extra-arg-before=--target={args.target}")
    print(f"{name}: {len(units)} translation units in {database.parent}", flush=True)

    def lint(path):
        return subprocess.run([executable, *options, path], cwd=root, text=True,
                              stdout=subprocess.PIPE, stderr=subprocess.STDOUT)

    failed = False
    with ThreadPoolExecutor(max_workers=6) as pool:
        for result in pool.map(lint, sorted(units)):
            if result.returncode:
                print(result.stdout, end="", flush=True)
                failed = True
    return int(failed)


if __name__ == "__main__":
    raise SystemExit(main())
