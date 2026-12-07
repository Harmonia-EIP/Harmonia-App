#!/bin/bash
# macOS installer: the VST3 plugin and the standalone app of one build, in their standard folders, and the sound
# library where both find it, /Library/Application Support/Harmonia/Samples (#59).
#
#   packaging/make_pkg.sh <build>/Harmonia_artefacts/Release <version> <out.pkg> <sounds folder (fetch_sounds.py)>
#
# Neither the code nor the installer is signed by Apple: macOS asks for "Open Anyway" once, for the installer only
# (what it installs carries no quarantine flag, unlike a .vst3 taken out of a downloaded zip). With an Apple
# Developer account, set HARMONIA_SIGN_APP ("Developer ID Application: ...") and HARMONIA_SIGN_PKG ("Developer ID
# Installer: ..."), then notarise the result.
set -euo pipefail
release="$1"; version="$2"; sounds="$4"
test -f "$sounds/catalog.json" && test -f "$sounds/VERSION.txt" || { echo "$sounds is not a sound library" >&2; exit 1; }
mkdir -p "$(dirname "$3")"; out="$(cd "$(dirname "$3")" && pwd)/$(basename "$3")"
here="$(cd "$(dirname "$0")" && pwd)"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT

plugin="$work/root/Library/Audio/Plug-Ins/VST3/Harmonia.vst3"
app="$work/root/Applications/Harmonia.app"
mkdir -p "$(dirname "$plugin")" "$(dirname "$app")" "$work/resources"
ditto "$release/VST3/Harmonia.vst3" "$plugin"
ditto "$release/Standalone/Harmonia.app" "$app"

for bundle in "$plugin" "$app"; do
  built="$(/usr/libexec/PlistBuddy -c 'Print :CFBundleShortVersionString' "$bundle/Contents/Info.plist")"
  [ "$built" = "$version" ] || { echo "$(basename "$bundle") is version $built, not $version" >&2; exit 1; }
  xattr -cr "$bundle"
  if [ -n "${HARMONIA_SIGN_APP:-}" ]; then
    codesign --force --deep --options runtime --timestamp --sign "$HARMONIA_SIGN_APP" "$bundle"
  else
    codesign --force --deep --sign - "$bundle"   # ad hoc: Apple Silicon refuses code without any signature
  fi
  codesign --verify --deep --strict "$bundle"
done

# Not relocatable: the installer must not "update" another copy of the app it finds on the disk instead
pkgbuild --analyze --root "$work/root" "$work/components.plist" > /dev/null
count="$(/usr/libexec/PlistBuddy -c 'Print' "$work/components.plist" | grep -c 'RootRelativeBundlePath')"
for ((i = 0; i < count; i++)); do
  # a .vst3 has no such entry yet, an .app does
  /usr/libexec/PlistBuddy -c "Delete :$i:BundleIsRelocatable" "$work/components.plist" 2> /dev/null || true
  /usr/libexec/PlistBuddy -c "Add :$i:BundleIsRelocatable bool false" "$work/components.plist"
done
pkgbuild --root "$work/root" --component-plist "$work/components.plist" --identifier com.harmonia-eip.harmonia \
         --version "$version" --install-location / "$work/Harmonia.pkg" > /dev/null

# The sounds are a package of their own: installed whole, next to the plugin's
shared="$work/sounds/Library/Application Support/Harmonia/Samples"
mkdir -p "$shared"
ditto "$sounds" "$shared"
chmod -R a+rX "$work/sounds"
pkgbuild --root "$work/sounds" --identifier com.harmonia-eip.harmonia.sounds --version "$(tr -d '[:space:]' < "$sounds/VERSION.txt")" \
         --install-location / "$work/HarmoniaSounds.pkg" > /dev/null

cp "$here/README.txt" "$work/resources/README.txt"
cat > "$work/distribution.xml" <<XML
<?xml version="1.0" encoding="utf-8"?>
<installer-gui-script minSpecVersion="2">
  <title>Harmonia $version</title>
  <readme file="README.txt" mime-type="text/plain"/>
  <options customize="never" require-scripts="false" hostArchitectures="x86_64,arm64"/>
  <volume-check><allowed-os-versions><os-version min="11.0"/></allowed-os-versions></volume-check>
  <domains enable_localSystem="true"/>
  <choices-outline><line choice="harmonia"/></choices-outline>
  <choice id="harmonia" title="Harmonia">
    <pkg-ref id="com.harmonia-eip.harmonia"/>
    <pkg-ref id="com.harmonia-eip.harmonia.sounds"/>
  </choice>
  <pkg-ref id="com.harmonia-eip.harmonia" version="$version">Harmonia.pkg</pkg-ref>
  <pkg-ref id="com.harmonia-eip.harmonia.sounds">HarmoniaSounds.pkg</pkg-ref>
</installer-gui-script>
XML
productbuild --distribution "$work/distribution.xml" --resources "$work/resources" --package-path "$work" \
             ${HARMONIA_SIGN_PKG:+--sign "$HARMONIA_SIGN_PKG"} "$out" > /dev/null
echo "$out: Harmonia $version, $(du -h "$out" | cut -f1 | tr -d ' ')"
