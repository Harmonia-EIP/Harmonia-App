#!/usr/bin/env python3
"""Builds the instrument download of the website: one zip holding the folder "Harmonia Samples" (#59).

    python packaging/make_samples_zip.py <folder with the 3 "full" archives> <out.zip> [--release release.json]

The archives are the release samples-1.0.0 of Harmonia-AI (harmonia-samples-full-*.tar, under GitHub's 2 GB limit
each); they share one catalog.json and CREDITS.md. Their files go straight from the archives to the zip, stored:
FLAC does not compress. --release checks them against the sha256 pinned in Harmonia-AI's samples/release.json.
"""

import argparse
import hashlib
import json
import sys
import tarfile
import zipfile
from pathlib import Path

FOLDER = "Harmonia Samples"
README = Path(__file__).with_name("README.txt")


def sha256(path: Path) -> str:
    digest = hashlib.sha256()
    with open(path, "rb") as f:
        for chunk in iter(lambda: f.read(1 << 22), b""):
            digest.update(chunk)
    return digest.hexdigest()


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("archives", type=Path)
    parser.add_argument("out", type=Path)
    parser.add_argument("--release", type=Path, default=None, help="Harmonia-AI's samples/release.json")
    args = parser.parse_args()

    if args.release:
        pinned = {a["asset"]: a["sha256"] for a in json.loads(args.release.read_text(encoding="utf-8"))["packs"]["full"]}
        tars = [args.archives / name for name in sorted(pinned)]
        for tar in tars:
            if not tar.exists() or sha256(tar) != pinned[tar.name]:
                sys.exit(f"{tar}: missing, or not the pinned archive")
    else:
        tars = sorted(args.archives.glob("harmonia-samples-full-*.tar"))
    if not tars:
        sys.exit(f"no harmonia-samples-full-*.tar in {args.archives}")

    args.out.parent.mkdir(parents=True, exist_ok=True)
    part = args.out.with_suffix(".part")
    seen: dict = {}
    with zipfile.ZipFile(part, "w", zipfile.ZIP_STORED) as out:
        out.writestr(f"{FOLDER}/README.txt", README.read_bytes().replace(b"\r\n", b"\n").replace(b"\n", b"\r\n"))
        for tar in tars:
            with tarfile.open(tar) as archive:
                for member in archive:
                    if not member.isfile():
                        continue
                    name = member.name.removeprefix("./")
                    if name.startswith("/") or ".." in Path(name).parts:
                        sys.exit(f"{tar.name}: unsafe path {name}")
                    data = archive.extractfile(member).read()
                    digest = hashlib.sha256(data).digest()
                    if name in seen:  # catalog.json and CREDITS.md are in each archive
                        if seen[name] != digest:
                            sys.exit(f"{name} differs between the archives")
                        continue
                    seen[name] = digest
                    out.writestr(f"{FOLDER}/{name}", data)
    if "catalog.json" not in seen or "CREDITS.md" not in seen:
        sys.exit("the archives hold no catalog.json or CREDITS.md")
    part.replace(args.out)
    print(f"{args.out}: {len(seen)} files, {args.out.stat().st_size / 1e9:.2f} GB")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
