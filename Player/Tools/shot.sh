#!/bin/zsh
# Tools/shot.sh <name> [extra console commands]  -> Saved/Screenshots/<name>.png  (no window)
P="$(cd "$(dirname "$0")/.." && pwd)"; N="$1"; X="$2"
"${UE:-/Users/Shared/Epic Games/UE_5.8}/Engine/Binaries/Mac/UnrealEditor-Cmd" "$P/RefluxPlayer.uproject" ${DG_MAP:-/Game/Maps/Bar} -game -RenderOffscreen -windowed -ResX=1920 -ResY=1080 -ForceRes -unattended -nosplash ${DG_SOUND:--nosound} -stdout -FullStdOutLogOutput  -ExecCmds="DisableAllScreenMessages${X:+,$X}" -DGShot="$P/Saved/Shots/$N.png" ${=DG_ARGS} > "$P/Saved/shot_$N.log" 2>&1
echo "exit $?"
