#!/bin/bash
# Builds the download archive: Harmonia.vst3 + "Harmonia Samples" + LISEZ-MOI.txt, side by side (#59).
#
#   packaging/make_download.sh <path/to/Harmonia.vst3> <folder with the 3 "full" sample archives> <out.zip>
#
# The sample archives are the release samples-1.0.0 of Harmonia-AI (harmonia-samples-full-*.tar); they unpack
# into the same folder (each carries the whole catalog.json and CREDITS.md).
set -euo pipefail
vst3="$1"; archives="$2"
mkdir -p "$(dirname "$3")"; out="$(cd "$(dirname "$3")" && pwd)/$(basename "$3")"
here="$(cd "$(dirname "$0")" && pwd)"
stage="$(mktemp -d)"
trap 'rm -rf "$stage"' EXIT
mkdir -p "$stage/Harmonia/Harmonia Samples"
cp -R "$vst3" "$stage/Harmonia/$(basename "$vst3")"
for a in "$archives"/harmonia-samples-full-*.tar; do
  tar -xf "$a" -C "$stage/Harmonia/Harmonia Samples"
done
test -f "$stage/Harmonia/Harmonia Samples/catalog.json" || { echo "no sample archive found in $archives" >&2; exit 1; }
cp "$here/LISEZ-MOI.txt" "$stage/Harmonia/LISEZ-MOI.txt"
rm -f "$out"
(cd "$stage" && zip -qr -0 "$out" Harmonia)   # FLAC and binaries do not compress: store only
echo "$out: $(du -h "$out" | cut -f1)"
