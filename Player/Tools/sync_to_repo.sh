#!/bin/zsh
# Tools/sync_to_repo.sh [repository folder]: copies this project into Player/ of the reflux-player repository (nothing built, no libraries). Does not commit.
set -e
P="$(cd "$(dirname "$0")/.." && pwd)"; R="${1:-$P/../reflux-player}"; [[ -d "$R/.git" && -d "$R/Importer" ]] || { echo "no reflux-player repository at $R"; exit 1; }
python3 "$P/Tools/check_clean.py"
rsync -a --delete --exclude=.DS_Store --exclude=__pycache__ --exclude=/Binaries --exclude=/Intermediate --exclude=/Saved --exclude=/DerivedDataCache --exclude='/*.xcworkspace' \
  --exclude=/Build/AndroidApp --exclude=/Build/Mac --exclude=/Build/Android_ASTC --exclude=/Build/RefluxLibs --exclude=/Build/RefluxLibsMac "$P/" "$R/Player/"
python3 "$R/Player/Tools/check_clean.py"; du -sh "$R/Player"
