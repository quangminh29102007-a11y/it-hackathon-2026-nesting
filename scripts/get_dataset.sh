#!/usr/bin/env bash
# Download the official training dataset (1000 inputs) next to the code.
#   scripts/get_dataset.sh [DEST]        default DEST = data
set -euo pipefail
DEST=${1:-data}
if [ -d "$DEST/train" ]; then
  echo "dataset already present in $DEST/train"
  exit 0
fi
git clone --depth 1 https://github.com/miqua2308/ITHackathon.git "$DEST"
echo "files: $(ls "$DEST/train" | wc -l)"
