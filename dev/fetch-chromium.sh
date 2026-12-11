#!/usr/bin/env bash
# Usage: dev/fetch-chromium.sh <out dir> <chromium path>...
# Fetches single files of Chromium's source at $CHROMIUM_TAG (default 159.0.8154.58, Helium 0.23.1.1) from
# GitHub's mirror (googlesource answers 429 to bulk fetches), to read upstream code or write a patch without a
# checkout. A file that moved or doesn't exist prints "fail <path>"; devtools-frontend, v8 and other DEPS
# repositories aren't in the mirror.
set -u
out=$1; shift
tag=${CHROMIUM_TAG:-159.0.8154.58}
for p; do
  mkdir -p "$out/$(dirname "$p")"
  [ -s "$out/$p" ] && continue
  curl -sfL "https://raw.githubusercontent.com/chromium/chromium/$tag/$p" -o "$out/$p" \
    && [ -s "$out/$p" ] || { rm -f "$out/$p"; echo "fail $p"; }
done
