#!/bin/zsh
# Makes the blank stand-ins (Tools/20_stand_ins.py). Only needed when a material or the map names a new picture or model of the game.
P="$(cd "$(dirname "$0")/.." && pwd)"
"${UE:-/Users/Shared/Epic Games/UE_5.8}/Engine/Binaries/Mac/UnrealEditor-Cmd" "$P/RefluxPlayer.uproject" -run=pythonscript -script="$P/Tools/20_stand_ins.py" -unattended -nosplash -nullrhi > "$P/Saved/stand_ins.log" 2>&1
grep -aE "STANDINS|Traceback|Error: " "$P/Saved/stand_ins.log" | head -20
