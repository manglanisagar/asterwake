#!/bin/zsh
# Run the development game's isolated runtime checks. No player slots are touched.
set -euo pipefail
root="${0:A:h:h}"
game="$root/Build/UnrealMac/Mac/OrbitalHabitat.app/Contents/MacOS/OrbitalHabitat"
if [[ ! -x "$game" ]]; then
    print -u2 "Build the Mac game with Scripts/package_unreal.sh first."
    exit 1
fi
mkdir -p "$root/Saved"
check_game_session() {
    local name="$1" match="$2"
    shift 2
    local logfile="$root/Saved/Check-$name.log"
    "$game" -LLM -windowed -ResX=1280 -ResY=720 -unattended -nosplash -nosound \
        -benchmark -benchmarkseconds=6 -fps=30 -stdout -FullStdOutLogOutput "$@" > "$logfile" 2>&1
    if ! grep -E "$match" "$logfile" || grep -E 'Error:|Ensure condition failed:' "$logfile"; then
        print -u2 "Check failed. See $logfile"
        exit 1
    fi
}
check_game_session Deck 'Deck checks [0-9]+, failures 0' -CheckDeck
check_game_session Voyage 'Voyage checks [0-9]+, failures 0' -CheckVoyage
check_game_session Input 'Menu input test passed' -DeckCapture -View=Input
check_game_session Pointer 'Menu pointer test passed' -DeckCapture -View=Pointer
check_game_session Chart 'Menu pointer test passed' -DeckCapture -View=ChartInput
