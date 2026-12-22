#!/bin/bash
set -euo pipefail
cd -P "$(dirname "$0")/.."
export DEVELOPER_DIR="${DEVELOPER_DIR:-/Applications/Xcode.app/Contents/Developer}"
UE="${UE_ROOT:-/Users/Shared/Epic Games/UE_5.9}/Engine"
BATCH="$UE/Build/BatchFiles"
PROJECT="$PWD/Priston.uproject"
EDITOR="$UE/Binaries/Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor"
APP="$PWD/Builds/Mac/Priston.app"
# An optional named local checkpoint lets an existing playtest finish on its own bundle.
if [[ -n "${PRISTON_CHECKPOINT:-}" ]]; then
    [[ "$PRISTON_CHECKPOINT" =~ ^[a-zA-Z0-9_-]+$ ]] || exit 2
    mkdir -p "$PWD/Builds/Mac/$PRISTON_CHECKPOINT"
    APP="$PWD/Builds/Mac/$PRISTON_CHECKPOINT/Priston.app"
fi

verify_bundle() {
    local path="$1"
    local data="$path/Contents/UE/Priston/Content/Paks/Priston-Mac"
    for file in "$data.pak" "$data.ucas" "$data.utoc"; do
        test -s "$file" || { echo "Missing game data at $file" >&2; return 1; }
    done
    lipo -verify_arch arm64 "$path/Contents/MacOS/Priston"
    codesign --verify --deep --strict "$path"
}

copy_bundle() {
    # UE 5.9's Mac -archive step can instead copy Binaries/Mac without Contents/UE.
    local staged="$PWD/Saved/StagedBuilds/Mac/Priston.app"
    verify_bundle "$staged"
    mkdir -p "$PWD/Builds/Mac"
    local temp
    temp="$(mktemp -d "$PWD/Builds/Mac/staging.XXXXXX")"
    ditto "$staged" "$temp/Priston.app"
    verify_bundle "$temp/Priston.app"
    if [[ -d "$APP" ]]; then mv "$APP" "$temp/previous.app"; fi
    mv "$temp/Priston.app" "$APP"
    if [[ -d "$temp/previous.app" ]]; then rm -rf "$temp/previous.app"; fi
    rmdir "$temp"
    echo "Ready to play at $APP"
}

generate_players() {
    # Old invocations passed a separate model first. Only the six class GLBs are used.
    local sources="${2:-${1:?Provide the directory containing the six class GLBs}}"
    local out="$PWD/Saved/Players" name hero
    local blender=("${BLENDER:-/Applications/Blender.app/Contents/MacOS/Blender}" --background --factory-startup --disable-autoexec)
    if [[ -e Content/Characters/Players || -e "$out" ]]; then
        echo "Checkpoint and move existing Content/Characters/Players and Saved/Players before rebuilding." >&2
        return 1
    fi
    local models=(Mage knight archer Clerico Orco Terroncito,)
    for name in "${models[@]}"; do
        [[ -s "$sources/$name.glb" ]] || { echo "Missing $sources/$name.glb" >&2; return 1; }
    done
    mkdir -p "$out" Saved/Logs
    for name in "${models[@]}"; do
        case "$name" in
            Mage) hero=CourtMage ;;
            knight) hero=Knight ;;
            archer) hero=Archer ;;
            Clerico) hero=Cleric ;;
            Orco) hero=Orc ;;
            Terroncito,) hero=Berserker ;;
        esac
        "${blender[@]}" --python-exit-code 1 --python "$PWD/Scripts/reduce_player.py" -- "$sources/$name.glb" "$out/$hero.blend"
        "${blender[@]}" "$out/$hero.blend" --python-exit-code 1 --python "$PWD/Scripts/rig_company.py" -- "$sources/$name.glb" "$out/$hero"
    done
    finish_players
}

refresh_players() {
    local masters="${1:?Provide the directory of original rigged Blender scenes and GLBs}"
    local out="$PWD/Saved/Players"
    local blender=("${BLENDER:-/Applications/Blender.app/Contents/MacOS/Blender}" --background --factory-startup --disable-autoexec)
    if [[ -e Content/Characters/Players || -e "$out" ]]; then
        echo "Checkpoint and move existing Content/Characters/Players and Saved/Players before rebuilding." >&2
        return 1
    fi
    mkdir -p "$out" Saved/Logs
    "${blender[@]}" --python-exit-code 1 --python "$PWD/Scripts/refine_players.py" -- "$masters" "$out" \
        CourtMage Knight Archer Cleric Orc Berserker
    finish_players
}

finish_players() {
    "${blender[@]}" --python-exit-code 1 --python "$PWD/Scripts/check_players.py" -- "$out"
    "${blender[@]}" --python-exit-code 1 --python "$PWD/Scripts/player_portrait.py" -- "$out"/*/*_Rigged.blend
    local log="$PWD/Saved/Logs/Players.log"
    "$EDITOR" "$PROJECT" /Engine/Maps/Entry -ExecutePythonScript="$PWD/Scripts/import_players.py" \
        -unattended -nosplash -NoSound -stdout -FullStdOutLogOutput >"$log" 2>&1
    grep -F "PRISTON_PLAYERS_COMPLETE 6" "$log"
}

model_landmarks() {
    local blender="${BLENDER:-/Applications/Blender.app/Contents/MacOS/Blender}"
    local model
    for model in sun_gate cathedral craft_models craft_maps alpine_maps; do
        "$blender" --background --factory-startup --disable-autoexec --python-exit-code 1 \
            --python "$PWD/Scripts/$model.py" -- "$PWD/Saved/Blender"
    done
}

generate_market() {
    mkdir -p Saved/Logs
    if [[ "${1:-}" != -MarketMaterialOnly ]] &&
        [[ ! -s Content/Art/SM_SunGate.uasset || ! -s Content/Art/SM_Cathedral.uasset ||
           ! -s Content/Art/SM_Guildhall.uasset || ! -s Content/Art/SM_Weaver.uasset ||
           ! -s Content/Art/SM_Malthouse.uasset || ! -s Content/Art/SM_KilnRoof.uasset ||
           ! -s Content/Art/SM_CountingHouse.uasset || ! -s Content/Art/SM_Dyers.uasset ||
           ! -s Content/Art/T_Sett.uasset || ! -s Content/Art/T_Current.uasset ||
           ! -s Content/Art/T_CraftDetail.uasset || ! -s Content/Art/T_LeafSpray.uasset ]]; then
        model_landmarks
    elif [[ ! -s Content/Art/T_SilverFir.uasset || ! -s Content/Art/T_Limewash.uasset ]]; then
        "${BLENDER:-/Applications/Blender.app/Contents/MacOS/Blender}" --background --factory-startup --disable-autoexec \
            --python-exit-code 1 --python "$PWD/Scripts/alpine_maps.py" -- "$PWD/Saved/Blender"
    fi
    local report="$PWD/Saved/Logs/GenerateMarket.log"
    "$EDITOR" "$PROJECT" /Engine/Maps/Entry -ExecutePythonScript="$PWD/Scripts/build_market.py" \
        -unattended -nosplash -NoSound -stdout -FullStdOutLogOutput "$@" >"$report" 2>&1 || {
        tail -30 "$report" >&2
        return 1
    }
    grep -q PRISTON_MARKET_SAVED "$report" || { tail -30 "$report" >&2; return 1; }
}

check_content() {
    local -a files
    files=(
        Content/Maps/MarketSquare.umap
        Content/Art/M_Sunwell.uasset
        Content/Art/M_Starwater.uasset
        Content/Art/SM_SunGate.uasset
        Content/Art/SM_Cathedral.uasset
        Content/Art/SM_Guildhall.uasset
        Content/Art/SM_Weaver.uasset
        Content/Art/SM_Malthouse.uasset
        Content/Art/SM_KilnRoof.uasset
        Content/Art/SM_SunBell.uasset
        Content/Art/SM_FishingSkiff.uasset
        Content/Art/SM_CountingHouse.uasset
        Content/Art/SM_Dyers.uasset
        Content/Art/M_Craft.uasset
        Content/Art/M_Leaves.uasset
        Content/Art/T_CraftDetail.uasset
        Content/Art/T_LeafSpray.uasset
        Content/Art/M_River.uasset
        Content/Art/M_Spray.uasset
        Content/Art/M_Cobbles.uasset
        Content/Art/M_Sky.uasset
        Content/Art/M_Rain.uasset
        Content/Art/M_Snow.uasset
        Content/Art/T_SilverFir.uasset
        Content/Art/T_Limewash.uasset
        Content/Art/T_Sett.uasset
        Content/Art/T_Current.uasset
        Content/Blueprints/BP_MarketMode.uasset
        Content/Blueprints/BP_Mira.uasset
        Content/Blueprints/BP_Traveler.uasset
        Content/Blueprints/BP_Sunwell.uasset
    )
    local count=0
    for file in "${files[@]}"; do
        if [[ -e "$file" ]]; then count=$((count+1)); fi
    done
    if [[ $count == 0 ]] && ! git ls-files --error-unmatch -- "${files[0]}" >/dev/null 2>&1; then
        echo "Generating Sunwell Market from the project source..."
        generate_market
    fi
    files+=(Content/Cursors/Needle.png Content/Cursors/Amber.png)
    local icon
    for icon in Life Mana Endurance Boots Belt Clasp SunClasp Bread Sunstone Astrolabe; do
        files+=("Content/Trade/T_${icon}.uasset")
    done
    if [[ -d Content/Speech/en_GB ]] || git ls-files --error-unmatch -- Content/Speech >/dev/null 2>&1; then
        local who
        files+=("Content/Speech/en_GB/VO_Rowan_Delivered.uasset")
        for who in Mira Rowan Oswin Aldren Tobin Anselm Silvan Reto Lukas Elsbet Ulrich Matthias; do
            files+=("Content/Speech/en_GB/VO_${who}_Context.uasset")
            files+=("Content/Speech/en_GB/VO_${who}_Day.uasset" "Content/Speech/en_GB/VO_${who}_Night.uasset")
        done
    fi
    for file in "${files[@]}"; do
        if [[ ! -s "$file" ]] || head -c 64 "$file" | grep -aq '^version https://git-lfs'; then
            echo "Missing asset or Git LFS pointer at $file. Restore the file or run git lfs pull." >&2
            return 1
        fi
    done
}

build_editor() {
    "$BATCH/Mac/Build.sh" PristonEditor Mac Development -Project="$PROJECT" -Architecture=arm64 -WaitMutex -NoHotReloadFromIDE
}

ensure_vale_asset() {
    local asset="$1" script="$2" flag="$3" report="$PWD/Saved/Logs/$2.log"
    if [[ ! -e "$asset" ]]; then
        if git ls-files --error-unmatch -- "$asset" >/dev/null 2>&1; then
            echo "Restore tracked asset $asset first." >&2
            return 1
        fi
        mkdir -p Saved/Logs
        "$EDITOR" "$PROJECT" /Engine/Maps/Entry -ExecutePythonScript="$PWD/Scripts/$script.py" \
            -unattended -nosplash -NoSound -stdout -FullStdOutLogOutput >"$report" 2>&1
        grep -F "$flag" "$report" || { tail -30 "$report" >&2; return 1; }
    fi
    if [[ ! -s "$asset" ]] || head -c 64 "$asset" | grep -aq '^version https://git-lfs'; then
        echo "Missing asset or Git LFS pointer at $asset. Restore the file or run git lfs pull." >&2
        return 1
    fi
}

create_vale() {
    ensure_vale_asset Content/Vale/M_Pasture.uasset pasture PRISTON_PASTURE_SAVED
    ensure_vale_asset Content/Maps/WindbellVale.umap build_vale PRISTON_VALE_SAVED
}

case "${1:-}" in
  build) build_editor; check_content; create_vale ;;
  vale) check_content; create_vale ;;
  sunwell-surfaces) shift; generate_market -SunwellSurfaces -ExitTimeout=360 -NoProgressTimeout=150 "$@" ;;
  sunwell-craft) shift; generate_market -SunwellCraft -ExitTimeout=420 -NoProgressTimeout=150 "$@" ;;
  smooth)
    check_content
    "${BLENDER:-/Applications/Blender.app/Contents/MacOS/Blender}" --background --factory-startup --disable-autoexec \
      --python-exit-code 1 --python "$PWD/Scripts/craft_models.py" -- "$PWD/Saved/Lane/Models"
    generate_market -MarketSmooth -MarketAlpine -RefreshWeather -ExitTimeout=420 -NoProgressTimeout=150 ;;
  alpine)
    generate_market -MarketAlpine -RefreshWeather -ExitTimeout=210 -NoProgressTimeout=120
    check_content ;;
  refine)
    build_editor
    "${BLENDER:-/Applications/Blender.app/Contents/MacOS/Blender}" --background --factory-startup --disable-autoexec \
      --python-exit-code 1 --python "$PWD/Scripts/craft_models.py" -- "$PWD/Saved/Blender" --refine
    generate_market -MarketRefine -RefreshWeather
    check_content ;;
  editor) shift; exec "$EDITOR" "$PROJECT" -ModelContextProtocolStartServer "$@" ;;
  generate) generate_market ;;
  model) model_landmarks ;;
  players) shift; generate_players "$@" ;;
  player-refresh) shift; refresh_players "$@" ;;
  lighting) generate_market -MarketMaterialOnly ;;
  hud)
    mkdir -p Saved/Logs
    "${HUD_PYTHON:-python3}" Scripts/hud_art.py
    report="$PWD/Saved/Logs/PristonHUD.log"
    "$EDITOR" "$PROJECT" /Engine/Maps/Entry -ExecutePythonScript="$PWD/Scripts/import_trade.py" -PristonHUD \
      -unattended -nosplash -NoSound -stdout -FullStdOutLogOutput >"$report" 2>&1
    grep PRISTON_ICONS_SAVED "$report" ;;
  icons)
    mkdir -p Saved/Logs
    "${BLENDER:-/Applications/Blender.app/Contents/MacOS/Blender}" --background --factory-startup --disable-autoexec \
      --python-exit-code 1 --python "$PWD/Scripts/trade_icons.py" -- "$PWD/Saved/Outfit/Icons"
    report="$PWD/Saved/Logs/TradeIcons.log"
    "$EDITOR" "$PROJECT" /Engine/Maps/Entry -ExecutePythonScript="$PWD/Scripts/import_trade.py" \
      -unattended -nosplash -NoSound -stdout -FullStdOutLogOutput >"$report" 2>&1
    grep PRISTON_ICONS_SAVED "$report" ;;
  residents)
    mkdir -p Saved/Logs
    report="$PWD/Saved/Logs/ImportResidents.log"
    "$EDITOR" "$PROJECT" /Engine/Maps/Entry -ExecutePythonScript="$PWD/Scripts/import_residents.py" \
      -unattended -nosplash -NoSound -stdout -FullStdOutLogOutput >"$report" 2>&1
    grep PRISTON_WARDROBE_SAVED "$report" ;;
  voices)
    mkdir -p Saved/Logs
    report="$PWD/Saved/Logs/ImportVoices.log"
    "$EDITOR" "$PROJECT" /Engine/Maps/Entry -ExecutePythonScript="$PWD/Scripts/import_voices.py" \
      -unattended -nosplash -NoSound -stdout -FullStdOutLogOutput >"$report" 2>&1
    grep PRISTON_VOICES_SAVED "$report" ;;
  portal) build_editor; generate_market -MarketPortal; check_content ;;
  cobbles) generate_market -MarketCobblesOnly ;;
  water) generate_market -MarketWaterOnly ;;
  seasons) build_editor; generate_market -MarketSeasons -RefreshWeather; check_content ;;
  weather) build_editor; generate_market -MarketTownUpgrade -RefreshWeather; check_content ;;
  town) build_editor; generate_market -MarketTownUpgrade; check_content ;;
  package)
    if [[ ! -f Content/Maps/MarketSquare.umap || ! -f Content/Maps/WindbellVale.umap ]]; then "$PWD/Scripts/mac.sh" build; fi
    check_content
    create_vale
    # Load only the chosen outfits and their dependencies on licensed machines.
    # A public checkout stays playable with the original procedural figures.
    options=(-iostore)
    # Opt in only for a code-only test after a full successful cook.
    if [[ "${PRISTON_REUSE_COOK:-0}" = 1 ]]; then options+=(-skipcook); fi
    if [[ -d Content/Fantacy_NPC && "${PRISTON_BASE_CAST:-0}" != 1 ]]; then
      options+=("-AdditionalCookerOptions=-Package=$(cat Scripts/sunwell_cast.txt Scripts/mage.txt | paste -sd+ -)")
    fi
    "$BATCH/RunUAT.sh" BuildCookRun -WaitForUATMutex -project="$PROJECT" -nop4 -platform=Mac -gamearchitecture=arm64 \
      -clientconfig=Development -build -cook -stage -pak -unattended -utf8output "${options[@]}"
    copy_bundle ;;
  export) copy_bundle ;;
  tour|screenshots)
    verify_bundle "$APP"
    mkdir -p Saved/Logs
    opts=(-PristonTour -stdout -FullStdOutLogOutput)
    if [[ "${PRISTON_TOUR_SPLASH:-0}" != 1 ]]; then opts+=(-NoSplash); fi
    if [[ "$1" = screenshots ]]; then opts+=(-MarketShots); fi
    resolution="${PRISTON_TOUR_SIZE:-2560x1440}"
    if [[ ! "$resolution" =~ ^[1-9][0-9]{2,4}x[1-9][0-9]{2,4}$ ]]; then
      echo "Use WIDTHxHEIGHT for PRISTON_TOUR_SIZE" >&2
      exit 2
    fi
    log="${PRISTON_TOUR_LOG:-$PWD/Saved/Logs/$1.log}"
    "$APP/Contents/MacOS/Priston" -windowed "-ResX=${resolution%x*}" "-ResY=${resolution#*x}" -ForceRes -NoVSync -unattended \
      "${opts[@]}" "${@:2}" >"$log" 2>&1
    grep -F "PristonTour PASS $resolution " "$log" ;;
  *) echo "Usage: $0 {build|sunwell-craft|sunwell-surfaces|editor|generate|vale|model|players|player-refresh|smooth|alpine|lighting|portal|hud|icons|residents|voices|cobbles|water|refine|town|weather|seasons|package|export|tour|screenshots}" >&2; exit 2 ;;
esac
