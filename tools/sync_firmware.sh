#!/usr/bin/env bash
# Copy the VoIP Stack firmware components into this plugin, pinned to one ref.
# Tessera builds a plugin from its own components/ folder, so the SIP phone is bundled here.
# Usage: tools/sync_firmware.sh <path to esphome-voip-stack checkout> <git ref>
set -euo pipefail
src="${1:?path to an esphome-voip-stack checkout}"
ref="${2:?git ref, such as v2026.12.0}"
here="$(cd "$(dirname "$0")/.." && pwd)"
commit="$(git -C "$src" rev-parse "$ref^{commit}")"
for component in voip_stack ldap_directory phone_client; do
  rm -rf "$here/components/$component"
  git -C "$src" archive "$commit" "esphome/components/$component" | tar -x -C "$here/components" --strip-components=2
done
cp "$(git -C "$src" rev-parse --show-toplevel)/LICENSE" "$here/components/VOIP_STACK_LICENSE" 2>/dev/null || true
printf 'source: https://github.com/n-IA-hane/esphome-voip-stack\nref: %s\ncommit: %s\n' "$ref" "$commit" > "$here/components/VOIP_STACK_VERSION"
echo "bundled $ref ($commit)"
