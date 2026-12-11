#!/usr/bin/env bash
# Usage: ci/assemble.sh <helium-macos tag> <out dir>
# Clones helium-macos at <tag> and layers Argon on top: CI tweaks, then patches/series appended to Helium's.
set -euo pipefail

tag=$1 out=$2
argon=$(cd "$(dirname "$0")/.." && pwd)

git clone -q --depth 1 --branch "$tag" --recurse-submodules --shallow-submodules \
  https://github.com/imputnet/helium-macos "$out"
cd "$out"

git apply "$argon/ci/helium-macos.patch"

# Stock Chromium interface (README "Interface base"): drop Helium's UI patches and the patches that need them.
drop() {  # drop <series> <patch>...  Fails if Helium renamed or removed one, so the list can't go stale quietly.
  local series=$1; shift
  for p; do grep -qxF "$p" "$series" || { echo "assemble: $p is not in $series" >&2; exit 1; }; done
  grep -vxF -f <(printf '%s\n' "$@") "$series" > "$series.new"
  mv "$series.new" "$series"
}
core=helium-chromium/patches/series
# sync-setup-contract only adds a mojom (nothing uses it yet) to a target the shortcuts page creates.
drop "$core" $(grep '^helium/ui/' "$core") \
  helium/core/custom-keyboard-shortcuts.patch helium/settings/custom-keyboard-shortcuts-page.patch \
  helium/settings/sync-setup-contract.patch
# Helium 0.22.7.1 moved its macOS patches into helium-chromium's series.
macos=patches/series
grep -qxF helium/macos/native-frame-materials.patch "$macos" || macos=$core
drop "$macos" helium/macos/{helium-immersive-fullscreen,disable-chromium-immersive-fullscreen}.patch \
  helium/macos/native-frame-materials.patch helium/macos/move-macos-settings.patch

trim() {  # trim <patch> <file>  Removes the patch's changes to a file that only a dropped patch creates.
  local patch=$1 file=$2
  grep -qxF -- "--- a/$file" "$patch" || { echo "assemble: $patch no longer changes $file" >&2; exit 1; }
  awk -v hdr="--- a/$file" '$0 == hdr {skip = 1; next} skip && /^--- (a\/|\/dev\/null)/ {skip = 0} !skip' \
    "$patch" > "$patch.new"
  mv "$patch.new" "$patch"
}
# Force paste's entry in the keyboard-shortcuts list, which goes with custom-keyboard-shortcuts.
# Since 0.22.7.1 that file is a plain file in helium-chromium/chromium/, not in the patch: nothing to trim.
fp=helium-chromium/patches/helium/core/force-paste-action.patch
[ -f "$fp" ] || { echo "assemble: $fp is gone" >&2; exit 1; }
! grep -q browser_shortcut_metadata.cc "$fp" || trim "$fp" chrome/browser/ui/browser_shortcuts/browser_shortcut_metadata.cc
# CI commits this tree, and a submodule would be committed as a bare pointer, losing the edit above: keep plain files.
git rm -q --cached helium-chromium .gitmodules
rm -rf helium-chromium/.git .gitmodules

cp -R "$argon/patches/argon" patches/
# Since 0.22.7.1 Helium ships new files as plain files in helium-chromium/chromium/, copied into the tree before
# patching. Argon's restored Helium patches still create some of them: drop those sections, or patch refuses them.
if [ -d helium-chromium/chromium ]; then
  for p in $(grep -rlxF -- '--- /dev/null' patches/argon); do
    awk 'NR == FNR {have[$0] = 1; next}
      held != "" {f = $0; sub(/^\+\+\+ b\//, "", f); sub(/\t.*/, "", f); skip = (f in have); if (!skip) print held; held = ""}
      $0 == "--- /dev/null" {held = $0; next}
      /^--- / {skip = 0}
      !skip' <(cd helium-chromium/chromium && find . -type f | sed 's|^\./||') "$p" > "$p.new"
    mv "$p.new" "$p"
    grep -q '^+++ ' "$p" || { rm "$p"; echo "${p#patches/}" >> ../emptied; }  # left out of the series below
  done
fi
# Argon's own code lives as plain files in src/; the build gets it as one patch that creates them, applied first.
"$argon/ci/src-patch.sh" "$argon/src" > patches/argon/src.patch
[ -z "$(tail -c1 patches/series)" ] || echo >> patches/series  # no blank line: `he validate series` rejects them
# argon/src.patch goes right after Argon's comment line; the rest of the series must stay byte-identical for resuming.
touch ../emptied
awk 'FILENAME == "../emptied" {gone[$0] = 1; next} FNR == 1 {print; print "argon/src.patch"; next} !($0 in gone)' \
  ../emptied "$argon/patches/series" >> patches/series
rm ../emptied

# Helium's own workflows don't run here (Argon's do), and GITHUB_TOKEN can't push workflow files.
rm -rf .github/workflows
# Resuming a failed build (.github/workflows/build-phase.yml). Helium's CI copies .github/scripts to the root.
cp "$argon/ci/swap-patches.sh" .github/scripts/argon_swap_patches.sh
