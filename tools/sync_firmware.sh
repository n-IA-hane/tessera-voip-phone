#!/usr/bin/env bash
# Bundle a single immutable firmware revision. Only maintainers need a source checkout.
# Usage: tools/sync_firmware.sh <path to esphome-voip-stack checkout> <git ref>
set -euo pipefail
src="${1:?path to an esphome-voip-stack checkout}"
ref="${2:?git ref, such as v2026.12.0}"
here="$(cd "$(dirname "$0")/.." && pwd)"
commit="$(git -C "$src" rev-parse --verify --end-of-options "$ref^{commit}")"
stage="$(mktemp -d "$here/.sync.XXXXXXXX")"
trap 'rm -rf "$stage"' EXIT
components=(voip_stack ldap_directory phone_client)
git -C "$src" archive "$commit" LICENSE "${components[@]/#/esphome/components/}" | tar -xf - -C "$stage"
for component in "${components[@]}"; do
  test -s "$stage/esphome/components/$component/__init__.py"
done
test -s "$stage/LICENSE"
# What Tessera needs and the source does not have: its older ESPHome, its validator's rules on Python, and separate
# saved accounts for the external PBX. A source that moved under the patch stops here, before anything is replaced.
patch --directory="$stage" --strip=1 --forward --fuzz=0 --no-backup-if-mismatch < "$here/tools/tessera.patch"
for component in "${components[@]}"; do
  rm -rf "$here/components/$component"
  mv "$stage/esphome/components/$component" "$here/components/"
done
mv "$stage/LICENSE" "$here/components/VOIP_STACK_LICENSE"
printf 'source: https://github.com/n-IA-hane/esphome-voip-stack\nref: %s\ncommit: %s\n' "$ref" "$commit" > "$here/components/VOIP_STACK_VERSION"
echo "bundled $ref ($commit)"
