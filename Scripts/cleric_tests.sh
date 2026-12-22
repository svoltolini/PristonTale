#!/bin/bash
# Standalone UE Development runs. Keep each user directory, log and capture separate.
set -eu
cd "$(dirname "$0")/.."
run="${1:-Cleric}"
shift || true
root="$HOME/Library/Containers/io.github.svoltolini.Priston/Data/Cleric/$run"
report="${PRISTON_REPORT:-$HOME/Desktop/Priston-Cleric}/$run"
mkdir -p "$report" "$root"
for name in "$@"; do
    mode=tour
    flags=(-RenderOffScreen -NoSound)
    case "$name" in
        town) flags=() ;;
        high) flags+=(-MarketHour=15) ;;
        vale) flags+=(-ValeWalk -ValeRoad) ;;
        seed) flags+=(-ValeWalk -ValeRoad -ValeSeed=5) ;;
        classes) mode=screenshots; flags+=(-ClassWalk -MarketHour=15 -UseFixedTimeStep -FPS=30) ;;
        other) flags+=(-ValeWalk -ValeRoad -ClassVale) ;;
        waylight) mode=screenshots; flags=(-RenderOffScreen -DeterministicAudio -WaylightWalk -MarketHour=15) ;;
        university) mode=screenshots; flags+=(-CollegeViews -CollegeWalk -MarketHour=15) ;;
        sound) flags=(-RenderOffScreen -DeterministicAudio -SoundCheck) ;;
        rain) flags+=(-MarketRain) ;;
        *)
            mode=screenshots
            case "$name" in *hz120) rate=120;; *hz60) rate=60;; *) rate=30;; esac
            flags+=(-ClericTour -MarketHour=15 -ValeSeed=44 -UseFixedTimeStep "-FPS=$rate")
            case "$name" in *wand*) flags+=(-Wand);; esac
            case "$name" in *low*) flags+=(-GraphicsPreset=Low);; *medium*) flags+=(-GraphicsPreset=Medium);; esac
            case "$name" in
              *film*) flags+=(-BellFilm); mode=tour ;;
              *journey*) ;;
              *balance*) flags+=(-BellQuick -BellBalance); mode=tour ;;
              *levels*) flags+=(-BellLevels) ;;
              *bench*) flags=(-RenderOffScreen -NoSound -PlayerBench -ClericTour -MarketHour=15 -ValeSeed=44 -BellQuick); mode=tour ;;
              *) flags+=(-BellQuick) ;;
            esac
            case "$name" in
              *encounter*) flags+=(-WandHunt -WandTrace);;
              *lab*) flags+=(-WandLab -WandTrace);;
              *gallery*) flags+=(-WandBook -WandTrace);;
              *minute*) flags+=(-BellSustain -WandMinute -WandTrace);;
              *repeated*) flags=(-RenderOffScreen -NoSound -PlayerBench -PristonPerf -ClericTour -MarketHour=15 -ValeSeed=44 -BellQuick -WandPerf -GraphicsPreset=High); mode=tour;;
            esac
            case "$name" in *reduced*) flags+=(-ReducedEffects);; esac
            case "$name" in *sustain*) flags+=(-BellSustain);; esac
            case "$name" in *trained*) flags+=(-Trained);; esac
            case "$name" in *plain*) flags+=(-BellPlain);; esac
            ;;
    esac
    dir="$root/$name"
    mkdir -p "$dir"
    echo "$name"
    printf '%q ' "PRISTON_TOUR_SIZE=${PRISTON_TOUR_SIZE:-2560x1440}" ./Scripts/mac.sh "$mode" ${flags[@]+"${flags[@]}"} "-UserDir=$dir" > "$report/$name.args"
    printf '\n' >> "$report/$name.args"
    result=0
    PRISTON_TOUR_LOG="$report/$name.log" ./Scripts/mac.sh "$mode" ${flags[@]+"${flags[@]}"} "-UserDir=$dir" || result=$?
    if [[ -d "$dir/Saved/Screenshots/Mac" ]]; then
        mkdir -p "$report/$name"
        ditto "$dir/Saved/Screenshots/Mac" "$report/$name"
    fi
    if [[ $result != 0 ]]; then
        grep -E 'BELL_|PristonTour FAIL|Error:' "$report/$name.log" | tail -20
        exit 1
    fi
done
