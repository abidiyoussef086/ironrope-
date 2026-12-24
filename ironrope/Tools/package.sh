#!/usr/bin/env bash
# Builds a standalone Linux game in Packages/Linux. Usage: Tools/package.sh [Shipping|Development]
set -euo pipefail

: "${UE:?Set UE to your Unreal Engine 5.9 folder, for example: export UE=$HOME/UnrealEngine-5.9}"
CONFIG="${1:-Shipping}"
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"

# The editor build cooks the content and makes the materials.
"$UE/Engine/Build/BatchFiles/Linux/Build.sh" IronropeEditor Linux Development -Project="$ROOT/Ironrope.uproject" -WaitMutex
"$UE/Engine/Binaries/Linux/UnrealEditor" "$ROOT/Ironrope.uproject" -run=pythonscript -script="$ROOT/Tools/Unreal/build_materials.py" -AllowCommandletRendering

if [[ ! -f "$ROOT/Content/Generated/M_Skin.uasset" ]]; then
	echo "The materials were not built, so the package would have plain surfaces. See the log above." >&2
	exit 1
fi

"$UE/Engine/Build/BatchFiles/RunUAT.sh" BuildCookRun -project="$ROOT/Ironrope.uproject" -noP4 -platform=Linux \
	-clientconfig="$CONFIG" -build -cook -stage -pak -package -archive -archivedirectory="$ROOT/Packages"

echo "Done: $ROOT/Packages/Linux"
