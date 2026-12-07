#!/usr/bin/env python3
"""Puts the sound library in one folder, for the installers (#59).

    python packaging/fetch_sounds.py build/sounds [--archive <the archive, already downloaded>]

The library is a release of Harmonia-App (sounds-<version>), made by packaging/make_sounds.py and pinned with its
sha256 in packaging/sounds.json. VERSION.txt says which library is installed: the plugin reads it to ask for a light
update.
"""

import argparse
import hashlib
import json
import shutil
import sys
import tarfile
import urllib.request
from pathlib import Path

PINS = Path(__file__).with_name("sounds.json")


def sha256(path: Path) -> str:
    digest = hashlib.sha256()
    with open(path, "rb") as f:
        for chunk in iter(lambda: f.read(1 << 22), b""):
            digest.update(chunk)
    return digest.hexdigest()


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("out", type=Path)
    parser.add_argument("--archive", type=Path, default=None, help="do not download: the archive is here")
    args = parser.parse_args()

    pins = json.loads(PINS.read_text(encoding="utf-8"))
    if args.out.exists():
        shutil.rmtree(args.out)
    args.out.mkdir(parents=True)
    archive = args.archive or args.out.with_suffix(".tar")
    if not args.archive:
        print("downloading", pins["url"], flush=True)
        with urllib.request.urlopen(pins["url"]) as source, open(archive, "wb") as f:
            shutil.copyfileobj(source, f, 1 << 22)
    if sha256(archive) != pins["sha256"]:
        sys.exit(f"{archive}: not the pinned archive")

    count = size = 0
    with tarfile.open(archive) as tar:
        for member in tar:
            if not member.isfile():
                continue
            if member.name.startswith("/") or ".." in Path(member.name).parts:
                sys.exit(f"unsafe path {member.name}")
            target = args.out / member.name
            target.parent.mkdir(parents=True, exist_ok=True)
            with open(target, "wb") as f:
                shutil.copyfileobj(tar.extractfile(member), f, 1 << 20)
            count, size = count + 1, size + member.size
    if not args.archive:
        archive.unlink()
    for needed in ("catalog.json", "CREDITS.md"):
        if not (args.out / needed).is_file():
            sys.exit(f"the archive holds no {needed}")
    (args.out / "VERSION.txt").write_text(pins["version"] + "\n", encoding="ascii")
    print(f"{args.out}: sound library {pins['version']}, {count} files, {size / 1e9:.2f} GB")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
