#!/bin/zsh
P="$(cd "$(dirname "$0")/.." && pwd)"
"${UE:-/Users/Shared/Epic Games/UE_5.8}/Engine/Build/BatchFiles/Mac/Build.sh" RefluxPlayerEditor Mac Development -project="$P/RefluxPlayer.uproject" -NoHotReload 2>&1 | grep -E "error|Error|warning:|Result|fatal" | head -40
