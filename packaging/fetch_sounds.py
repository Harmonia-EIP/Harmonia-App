#!/usr/bin/env python3
"""Puts the sound library in one folder, for the installers (#59).

    python packaging/fetch_sounds.py build/sounds [--archives <folder already holding the archives>]

The library is the release samples-<version> of Harmonia-AI, in archives under GitHub's 2 GB limit, pinned with their
sha256 in packaging/sounds.json. They unpack into the same folder (each carries the whole catalog.json and
CREDITS.md). VERSION.txt says which library is installed: the plugin reads it to ask for a light update.
"""

import argparse
import hashlib
import json
import shutil
import sys
import tarfile
import tempfile
import urllib.request
from pathlib import Path

PINS = Path(__file__).with_name("sounds.json")


def sha256(path: Path) -> str:
    digest = hashlib.sha256()
    with open(path, "rb") as f:
        for chunk in iter(lambda: f.read(1 << 22), b""):
            digest.update(chunk)
    return digest.hexdigest()


def unpack(archive: Path, out: Path, seen: dict) -> None:
    with tarfile.open(archive) as tar:
        for member in tar:
            if not member.isfile():
                continue
            name = member.name.removeprefix("./")
            if name.startswith("/") or ".." in Path(name).parts:
                sys.exit(f"{archive.name}: unsafe path {name}")
            data = tar.extractfile(member).read()
            digest = hashlib.sha256(data).digest()
            if seen.setdefault(name, digest) != digest:
                sys.exit(f"{name} differs between the archives")
            target = out / name
            target.parent.mkdir(parents=True, exist_ok=True)
            target.write_bytes(data)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("out", type=Path)
    parser.add_argument("--archives", type=Path, default=None, help="do not download: the archives are here")
    args = parser.parse_args()

    pins = json.loads(PINS.read_text(encoding="utf-8"))
    if args.out.exists():
        shutil.rmtree(args.out)
    args.out.mkdir(parents=True)
    seen: dict = {}
    with tempfile.TemporaryDirectory(dir=args.out.parent) as tmp:
        for pin in pins["archives"]:
            if args.archives:
                archive = args.archives / pin["name"]
            else:
                archive = Path(tmp) / pin["name"]
                print("downloading", pin["name"], flush=True)
                with urllib.request.urlopen(pins["url"] + pin["name"]) as source, open(archive, "wb") as f:
                    shutil.copyfileobj(source, f, 1 << 22)
            if sha256(archive) != pin["sha256"]:
                sys.exit(f"{archive.name}: not the pinned archive")
            unpack(archive, args.out, seen)
            if not args.archives:
                archive.unlink()
    for needed in ("catalog.json", "CREDITS.md"):
        if needed not in seen:
            sys.exit(f"the archives hold no {needed}")
    (args.out / "VERSION.txt").write_text(pins["version"] + "\n", encoding="ascii")
    size = sum(f.stat().st_size for f in args.out.rglob("*") if f.is_file())
    print(f"{args.out}: sound library {pins['version']}, {len(seen)} files, {size / 1e9:.2f} GB")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
