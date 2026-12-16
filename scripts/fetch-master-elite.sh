#!/bin/sh
# Both sources must match the release disc, even if a server returns an HTML error with HTTP 200.
set -eu
cd "$(dirname "$0")/.."
disc=elite-master-flicker-free-sng47.ssd
dest=discs/$disc
pin=$(awk -v file="$dest" '$1 == "disc" && $2 == file {print $3}' .github/release/pins.txt)
[ -n "$pin" ] || { echo "Missing release checksum for $dest" >&2; exit 1; }

mkdir -p discs
tmp=$(mktemp "$dest.XXXXXX")
trap 'rm -f "$tmp"' EXIT
trap 'exit 1' HUP INT TERM
rev=e6581b586b1c984142a0fee0c8009c7466a38d52
for url in \
  "https://raw.githubusercontent.com/markmoxon/elite-source-code-bbc-master/$rev/5-compiled-game-discs/$disc" \
  "https://elite.bbcelite.com/versions/flicker_free_elite/$disc"
do
  if curl -fsSL --connect-timeout 10 --max-time 30 --retry 1 -o "$tmp" "$url"; then
    actual=$(python3 -c 'import hashlib, sys; print(hashlib.sha256(open(sys.argv[1], "rb").read()).hexdigest())' "$tmp")
    if [ "$actual" = "$pin" ]; then
      mv "$tmp" "$dest"
      echo "Verified $dest"
      exit 0
    fi
    echo "Checksum mismatch for $url" >&2
  fi
done
echo "Could not fetch a verified $dest" >&2
exit 1
