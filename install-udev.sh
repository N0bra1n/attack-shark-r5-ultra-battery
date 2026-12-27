#!/usr/bin/env bash
set -euo pipefail

RULE_SRC="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)/70-attackshark-r5-ultra.rules"
RULE_DST="/etc/udev/rules.d/70-attackshark-r5-ultra.rules"

echo "Installing udev rule to ${RULE_DST}..."
sudo cp "${RULE_SRC}" "${RULE_DST}"
sudo chmod 644 "${RULE_DST}"
sudo udevadm control --reload-rules
sudo udevadm trigger --subsystem-match=hidraw

echo "Done! If permissions still show root-only, unplug and replug the 2.4GHz dongle."
