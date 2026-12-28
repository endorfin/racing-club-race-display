#!/usr/bin/env bash
# ./release.sh <version> "<what is new>"   build, sign, publish
# ./release.sh --dry-run <version>         build and sign only
set -euo pipefail
cd "$(dirname "$0")"

repo=endorfin/racing-club-race-display
key=${RACE_DISPLAY_KEY:-$HOME/.config/racing-club-race-display/signing-key.pem}

fail() {
  echo "$*" >&2
  exit 1
}

publish=true
if [ "${1:-}" = --dry-run ]; then
  publish=false
  shift
fi
version=${1:-}
notes=${2:-}
[[ $version =~ ^[0-9]+\.[0-9]+\.[0-9]+$ ]] || fail "usage: ./release.sh [--dry-run] <version> \"<what is new>\""
[ -r "$key" ] || fail "signing key missing: $key"
cmp -s <(openssl pkey -in "$key" -pubout) firmware/signing-key.pub.pem ||
  fail "firmware/signing-key.pub.pem does not belong to $key: no display would accept this update"
if $publish; then
  [ -n "$notes" ] || fail "say what is new: ./release.sh $version \"...\""
  [ -z "$(git status --porcelain -- . ':!version.txt' ':!*.md' ':!release.sh')" ] || fail "commit the firmware first"
fi

latest=$(gh release list --repo $repo --exclude-drafts --exclude-pre-releases --limit 1 --json tagName --jq '.[0].tagName // ""')
newest=$(printf '%s\n' "${latest#v}" "$version" | sort -V | tail -1)
[ "$version" != "${latest#v}" ] && [ "$newest" = "$version" ] || fail "$version is not newer than $latest"

echo "$version" >version.txt
./build.sh

checksum=$(shasum -a 256 dist/race-display.bin | cut -d' ' -f1)
message="racing-club-race-display $version $checksum"
printf '%s' "$message" | openssl dgst -sha256 -sign "$key" -out dist/race-display.sig
printf '%s' "$message" | openssl dgst -sha256 -verify firmware/signing-key.pub.pem -signature dist/race-display.sig >/dev/null ||
  fail "the signature does not verify"

if ! $publish; then
  echo "dist/"
  exit
fi

gh release create "v$version" --repo $repo --title "$version" --notes "$notes" --latest dist/*
echo "commit version.txt ($version)"
