#!/bin/sh
# Exercise both sources without downloading or redistributing the game.
set -eu
cd "$(dirname "$0")/.."
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
mkdir -p "$work/scripts" "$work/.github/release" "$work/bin"
cp scripts/fetch-master-elite.sh "$work/scripts/"
cd "$work"
disc=discs/elite-master-flicker-free-sng47.ssd
printf 'test disc' > fixture
digest=$(python3 -c 'import hashlib; print(hashlib.sha256(b"test disc").hexdigest())')
echo "disc $disc $digest" > .github/release/pins.txt

cat > bin/curl <<'CURL'
#!/bin/sh
set -eu
while [ "$1" != -o ]; do shift; done
case "$3" in
  https://raw.githubusercontent.com/*) result=$primary ;;
  https://elite.bbcelite.com/*) result=$secondary ;;
  *) exit 2 ;;
esac
echo "$result" >> attempts
case "$result" in
  ok) cp fixture "$2" ;;
  timeout) echo partial > "$2"; exit 28 ;;
  bad) echo '<html>error</html>' > "$2" ;;
esac
CURL
chmod +x bin/curl
export PATH="$work/bin:$PATH"

check() {
  export primary=$1 secondary=$2
  : > attempts
  if scripts/fetch-master-elite.sh > log 2>&1; then
    [ "$3" = pass ] && cmp fixture "$disc" || { cat log; exit 1; }
    rm "$disc"
  else
    [ "$3" = fail ] || { cat log; exit 1; }
  fi
  expected=$primary
  if [ "$primary" != ok ]; then expected="$primary $secondary"; fi
  [ "$(paste -sd ' ' attempts)" = "$expected" ]
  [ -z "$(ls -A discs)" ]
}
check ok timeout pass
check timeout ok pass
check bad ok pass
check bad bad fail
check timeout timeout fail
echo "Master Elite download tests passed"
