# Windbell Vale monster production

The ten local monsters have a second animation and material pass. See [the field guide](WINDBELL_VALE.md) for rules and [asset provenance](../ASSETS.md) before handling the private files. The game still accepts a checkout without these local models.

The [combat pass](WINDBELL_COMBAT.md) adds locked attack shapes, movement, interruptions, audio and encounter checks on these same clips. Keep the landing mark and the original aim separate when fitting a contact pose.

## Animation contract

`Source/Priston/DenLayout.h` lists the inclusive 30 fps takes, per-species dimensions, turn angles and attachment bones. The importer and Blender read it through `Scripts/den_layout.py`. Keep the roster order the same as Windbell.h. New common and Bell Thief timelines end at 429. The legacy timeline ends at 233 for ordinary species and 220 for the Thief. Refined Clover Knave uses its existing 375 endpoint and eight takes. Its six-section original remains under Monsters. The base paint, mesh and texture must stay together.

| Creature | Movement and gathering | Responses |
|---|---|---|
| Clover Knave | Sniff, planted patrol and stepped turn | Rake and Scoop contact on local 18 |
| Orchard Guard | Short squared steps and brace | Forward and shoulder-led strikes |
| Thornshot | Low asymmetric bound and independent pursuit stride | Short close action and amber dart |
| Bell Thief | Listening pause, low step and suspended bell | Swipe and alternate, then two chime partial groups |
| Briar Watch | Tall scanning pose and measured turn | High and low anticipations |
| Reed Hexer | Short steps, tilting mask | Spring and contracting turquoise ring |
| Brook Seer | Head-led turn and balancing tail | Compact strike and paired blue currents |
| Scale Warden | Low drive and braking step | Alternating shoulders and feet |
| Bellscar Orc | Long support phase and counter-rotating shoulders | Wide arcs with a heavy settle |
| Vale Wyrm | Grounded diagonals, independent tail and folded wings | Neck-led close action and a locked 38° breath fan |

The counter resolves inside `TickHunt`. Animation, cues and transient facets consume its result. Contact never comes from an animation notify. `DenMesh.cpp` maps distance to stride and samples close contact or release at local 16. A cast starts at the moving attachment and freezes its origin at release. A hit interrupts a charging pack member when Starfall imposes its existing delay. A light hit overlays the prior pose. In the development build, `-DenChecks` runs destructive encounter simulations in a disposable tour session. Use it only in a test run.

## Build from local sources

Work on an isolated project copy with UE 5.9 and no concurrent build or import. Checkpoint Source, Scripts, Config, the entire ignored Vale art, Saved/Goblin, Saved/Knave, Saved/Monsters, Saved/Den and the current app outside the project first. Check space and preserve any hand edits. Use the old input masters for regeneration. The new masters contain the result of the weighting pass and should never be fed through it twice.

```bash
set -eu
checkpoint="/path/to/checkpoint"
work="$(mktemp -d)"
blender=/Applications/Blender.app/Contents/MacOS/Blender
for model in ValeWyrm BellscarOrc Thornshot OrchardGuard BriarWatch ReedHexer BrookSeer ScaleWarden CloverKnave BellThief; do
    source_file="$checkpoint/Saved/Goblin/Roster/Exports/$model.blend"
    case "$model" in
        CloverKnave) source_file="$checkpoint/Saved/Goblin/Knave/Art/CloverKnave.blend" ;;
        BellThief) source_file="$checkpoint/Saved/Goblin/BellThief.blend" ;;
    esac
    "$blender" -b --factory-startup --disable-autoexec -t 3 "$source_file" \
      --python-exit-code 1 -P "$PWD/Scripts/den_motion.py" -- "$work"
done
designer="/Applications/Adobe Substance 3D Designer/Adobe Substance 3D Designer.app/Contents/MacOS"
python3 Scripts/den_substance.py "$work/Surface" "$designer"
# This Python environment needs NumPy and Pillow.
Saved/Goblin/Roster/venv/bin/python Scripts/den_pack.py "$work/Surface"
mkdir -p Saved/Den
cp "$work"/*.fbx "$work/Surface/T_DenFibre.tga" "$checkpoint"/Saved/Monsters/T_*.jpg \
  "$checkpoint/Saved/Goblin/T_BellThief.jpg" Saved/Den/
```

Keep the editable blend files, named GLB takes, FBX files and Surface graph together outside Saved. The generated RGBA relief map uses tangent normal XY, roughness variation and value variation. Import it as linear masks. The per-model colours remain sRGB. Vertex channels select the face, hard surfaces and scales. The cutout trim uses its own slot. The import regenerates three skeletal mesh detail levels.

## Isolated reimport and rollback

In the **staging copy** move the three prior imports outside Content. Leave all six original Clover Knave packages in Monsters. Do not run a second editor against an active project.

```bash
for name in Monsters BellThief Knave; do
    if test -d "Content/Vale/$name"; then mv "Content/Vale/$name" "$work/$name"; fi
done
mkdir -p Content/Vale/Monsters
cp "$work"/Monsters/*CloverKnave*.uasset Content/Vale/Monsters/
./Scripts/mac.sh build
./Scripts/mac.sh editor /Engine/Maps/Entry -ExecutePythonScript="$PWD/Scripts/import_den.py" \
    -unattended -nosplash -NoSound -stdout -FullStdOutLogOutput > "$work/import.log" 2>&1
grep DEN_IMPORT_OK "$work/import.log"
./Scripts/mac.sh package
./Scripts/mac.sh tour -RenderOffScreen -NoSound
./Scripts/mac.sh tour -RenderOffScreen -NoSound -ValeWalk -ValeRoad -ValeSeed=5
./Scripts/mac.sh tour -RenderOffScreen -NoSound -ValeWalk -ValeReel -DenChecks -ValeSeed=44 -UseFixedTimeStep -FPS=30
./Scripts/mac.sh screenshots -RenderOffScreen -NoSound -ValeWalk -ValeReel -DenViews -ValeSeed=44 -UseFixedTimeStep -FPS=30
./Scripts/mac.sh tour -ValeWalk -ValeReel -MonsterBench -ValeSeed=44 -MarketHour=11 -GraphicsPreset=High
```

Confirm all ten DEN_SAVED rows, the exact clip durations and two sections at each level. Verify the cooked viewport before comparing captures. Use [the tour commands](DEVELOPMENT.md) for the recording, audio and ordinary checks. Use a separate fresh cook for missing-art tests. Removing only Knave must retain the original short model path. Removing Monsters and BellThief as well leaves quiet dens, plants, the guide and travel. All diagnostic entry points are inside the non-shipping tour.

Install only the validated three package directories and matching Saved/Den. To roll back, close the staging editor, stow the new folders outside Content, restore the three matching directories from the same checkpoint and restore just the monster hunks of the runtime and scripts. Check for newer shared edits first. Rebuild, cook and run the tour. Restoring the previous signed app is sufficient for a standalone play session. Git cannot recover ignored imports or the original local takes.
