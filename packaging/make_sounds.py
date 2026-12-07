#!/usr/bin/env python3
"""Makes the sound library the installers carry, from the full sample pack of Harmonia-AI (#59).

    python packaging/make_sounds.py <folder with the harmonia-samples-full-*.tar of Harmonia-AI> <out.tar>

The recordings are mostly 24-bit, and the plugin keeps them in 16 bits (toInt16 in SampleLibrary.cpp). They are
stored here in 16-bit FLAC with the same rounding, so the plugin plays the same samples, bit for bit, from less than
half the size: 1.3 GB instead of 2.9, under the 2 GB GitHub accepts for a release file. Each file is read back and
compared. The result goes in a release of Harmonia-App (sounds-<version>) and its sha256 in packaging/sounds.json.

Needs numpy and soundfile. Run by hand, once per version of the library.
"""

import argparse
import hashlib
import io
import sys
import tarfile
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path

import numpy as np
import soundfile as sf

CHANGES = """
## Changes
Every recording was converted to 16-bit FLAC for Harmonia. Instruments, names and levels are described in catalog.json.
"""


def as_the_plugin(audio: np.ndarray) -> np.ndarray:
    """toInt16 of SampleLibrary.cpp: clamp, then round half away from zero."""
    scaled = np.clip(audio, -1.0, 32767 / 32768) * 32768
    return (np.sign(scaled) * np.floor(np.abs(scaled) + 0.5)).astype(np.int16)


def lighten(item: tuple) -> tuple:
    name, data = item
    audio, rate = sf.read(io.BytesIO(data), always_2d=True, dtype="float32")
    played = as_the_plugin(audio)
    out = io.BytesIO()
    sf.write(out, played, rate, format="FLAC", subtype="PCM_16", compression_level=1.0)
    light = out.getvalue()
    back, back_rate = sf.read(io.BytesIO(light), always_2d=True, dtype="float32")
    if back_rate != rate or not np.array_equal(as_the_plugin(back), played):
        raise ValueError(f"{name}: the plugin would not play the same samples")
    return name, light if len(light) < len(data) else data, len(data)


def recordings(archives: list, others: dict):
    """(name, content) of each recording; the other files (catalogue, credits) go in `others`."""
    seen = set()
    for archive in archives:
        with tarfile.open(archive) as tar:
            for member in tar:
                if not member.isfile():
                    continue
                name = member.name.removeprefix("./")
                data = tar.extractfile(member).read()
                if not name.endswith(".flac"):
                    if others.setdefault(name, data) != data:
                        sys.exit(f"{name} differs between the archives")
                elif name not in seen:
                    seen.add(name)
                    yield name, data


def add(tar: tarfile.TarFile, name: str, data: bytes) -> None:
    info = tarfile.TarInfo(name)
    info.size, info.mode = len(data), 0o644
    tar.addfile(info, io.BytesIO(data))


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("archives", type=Path)
    parser.add_argument("out", type=Path)
    args = parser.parse_args()
    archives = sorted(args.archives.glob("harmonia-samples-full-*.tar"))
    if not archives:
        sys.exit(f"no harmonia-samples-full-*.tar in {args.archives}")

    others: dict = {}
    before = after = count = 0
    with tarfile.open(args.out, "w") as tar, ProcessPoolExecutor() as pool:
        batch: list = []
        source = recordings(archives, others)
        while True:
            batch = [item for _, item in zip(range(256), source)]
            if not batch:
                break
            for name, data, old in pool.map(lighten, batch, chunksize=4):
                add(tar, name, data)
                before, after, count = before + old, after + len(data), count + 1
        others["CREDITS.md"] = others["CREDITS.md"].rstrip() + b"\n" + CHANGES.encode()
        for name in sorted(others):
            add(tar, name, others[name])
    digest = hashlib.sha256()
    with open(args.out, "rb") as f:
        for chunk in iter(lambda: f.read(1 << 22), b""):
            digest.update(chunk)
    print(f"{count} recordings, {before / 1e9:.2f} GB -> {after / 1e9:.2f} GB, the same samples in the plugin")
    print(f"{args.out}: {args.out.stat().st_size} bytes, sha256 {digest.hexdigest()}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
