#!/usr/bin/env bash
# Takes one 1280 by 720 picture of the packaged game on a machine with no graphics card,
# by letting the processor do the drawing (Mesa's lavapipe).
#   take_picture.sh <packaged game folder> <picture.png> <log file>
set -euo pipefail

driver=$(find /usr/share/vulkan/icd.d -name 'lvp_icd*.json' | head --lines 1)
if [ -z "$driver" ]; then
  echo "::error::The software graphics driver isn't installed."
  exit 1
fi
export VK_ICD_FILENAMES="$driver" VK_DRIVER_FILES="$driver"

picture=$(realpath --canonicalize-missing "$2")
rm --force "$picture"
chmod +x "$1/Sumo.sh"
timeout 900 "$1/Sumo.sh" --picture "$picture" \
  -RenderOffscreen -AllowCPUDevices -ResX=1280 -ResY=720 -ForceRes -windowed \
  -nosound -unattended -stdout -FullStdOutLogOutput > "$3" 2>&1 \
  || echo "The game ended with code $?. The picture decides."

grep --extended-regexp 'LogVulkanRHI|LogRHI: |Sumo saved' "$3" | head --lines 40 || true
if [ ! -s "$picture" ]; then
  echo "::error::No picture was made."
  exit 1
fi
