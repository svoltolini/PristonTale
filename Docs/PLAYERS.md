# Player production

The playable Cleric now uses [Varinha only](CLERIC_WAND.md). Keep Cajado as an archived source. The [Cleric focus variants](CLERIC.md#local-build-and-verification) build on the six base looks below. Rebuilding those looks alone leaves out the staff, wand and impact dust. Back up Cajado, Varinha and SunBell with the rest of the wardrobe. Rebuild them after the base Cleric and before cooking. Each focus has its own skeleton, 1,046-sample strip and grip and tip joints. Keep the original Cleric for the base import and fallback.

## Remembered class

The default class is Cleric (slot 3, shortcut 4). The Mage at slot 0 uses the CourtMage assets from Mage.glb. SunwellMage is retired and excluded from cooking. Archived sources remain available for recovery.

The picker saves the confirmed asset name to `Settings/PlayerClass.txt` under the game’s local Saved directory. The game reads it once per session. Unknown or missing choices fall back to the Cleric, then an available class, then the base traveller. A fallback or preview never overwrites the preference. This file contains no inventory, XP or skill data.

The packaged tour ignores personal class settings. For this test only, `-RosterPreference` uses `Tests/PlayerClass.txt` in a fresh isolated user directory. Run each line in a separate launch with the same test directory. The initial run chooses the Mage. The second previews and cancels. The third verifies that cancellation preserved the Mage, then confirms the Cleric.

```sh
dir="$(mktemp -d)"
./Scripts/mac.sh tour -RenderOffScreen -NoSound -ClassWalk -RosterPreference -ExpectLook=3 -ConfirmLook=0 "-UserDir=$dir"
./Scripts/mac.sh tour -RenderOffScreen -NoSound -ClassWalk -RosterPreference -ExpectLook=0 "-UserDir=$dir"
./Scripts/mac.sh tour -RenderOffScreen -NoSound -ClassWalk -RosterPreference -ExpectLook=0 -ConfirmLook=3 "-UserDir=$dir"
./Scripts/mac.sh tour -RenderOffScreen -NoSound -ClassWalk -RosterPreference -ExpectLook=3 "-UserDir=$dir"
```

## Rebuild the optional wardrobe

Work on a private copy with UE 5.9 and Blender 5.3. Save any unsaved work and close the editor for that copy. Back up both `Content/Characters/Players` and `Saved/Players` outside the working copy and move them aside before running either generation command. Keep the original masters unchanged. See [asset provenance](../ASSETS.md#player-mage-and-class-models).

```sh
./Scripts/mac.sh build
./Scripts/mac.sh player-refresh "$HOME/Desktop/Priston-Mage"
./Scripts/mac.sh package
./Scripts/mac.sh tour -RenderOffScreen -NoSound
```

The input tree contains one original `<Look>_Rigged.blend` with a same-named GLB per look. The output under `Saved/Players/<Look>` includes the new editable scene, GLB with named actions, 30 Hz FBX strip, original PBR maps and new 512 px portrait. For the raw sources use the [players command](DEVELOPMENT.md#player-mage) instead. Both paths use the same final skin and action passes.

To import already exported files, copy the six complete folders to an empty `Saved/Players`. Keep the target content directory empty. Run the following and check for `PRISTON_PLAYERS_COMPLETE 6` before packaging. Do not replace a single skeletal mesh inside an existing folder. Its track and skeleton belong together.

```sh
/Applications/Blender.app/Contents/MacOS/Blender -b --factory-startup --disable-autoexec --python-exit-code 1 -P Scripts/check_players.py -- "$PWD/Saved/Players"
./Scripts/mac.sh editor /Engine/Maps/Entry -ExecutePythonScript="$PWD/Scripts/import_players.py" -unattended -nosplash -NoSound -stdout -FullStdOutLogOutput
```

The baked meshes keep the original proportions, UV splits and attachment points. For Knight, Court Mage, Cleric, Orc and Berserker the fit pass first joins open boundaries above the chest, with limits of 2.85–4.1 mm. Small holes use a nearby patch of the same atlas. It then uses a temporary position-welded cage and four normalized influences per vertex. The Archer head surface skips the joining step. Surface textures use sRGB for base color, linear G roughness and B metallic. The normal is imported with green flipped for Unreal. Garments retain two-sided rendering for open hems. Keep Inlay two-sided as well. This shared slot includes the open travelling collars and narrow borders. Check the Knight collar against the portrait after import. The HUD uses the same scene in a fixed light rig.

## Motion contract

`Source/Priston/PlayerClips.inl` owns the inclusive first and last sample of each action. The C++ header, Blender exporter and Unreal Python importer read that definition. Version 1 ends at Cast. Version 2 appends Ready, Sprint, BasicA, BasicB, React and Recover. Keep both the old prefix and the explicit final clip check when extending it. Regenerate all six strips together. The old cast remains available for the two existing skills and as a presentation fallback with old tracks. Missing or incompatible looks leave the previous selection intact.

The capsule owns displacement. The player advances gait phase from horizontal distance and crosses two half-cycle markers per stride. Starts alternate the next supporting leg. Speed changes preserve phase. Layering uses the pelvis at rest and the spine during travel. A short lower-body blend, two ankle traces, a bounded anchor during stance and a two-link leg solve compensate for slopes. Upper-body acceleration and heading offsets ease out after a stop. Each look has its own breathing, arm timing and delayed hem motion.

Only `UWindbellHunt::TickHunt` confirms a basic hit. The attack pose reads elapsed time from Strike. Release crosses the existing flight threshold and the recovery starts on the authoritative hit. A cancelled target clears the pending cue. Alternate gestures, local preview, reaction and recovery cannot apply damage. The picker accepts Space once per preview, with no hit, cooldown or combat audio. The Vale footstep toggle consumes muted contacts to prevent replay. The field mix and music retain independent controls.

## Regressions

Use a private build. Copy each log and image before running the next check. The tour helper defaults to 2560 × 1440. For a smaller media run set `PRISTON_TOUR_SIZE=1280x720`. These routes are development-only.

```sh
./Scripts/mac.sh screenshots -RenderOffScreen -NoSound -ClassWalk -MarketHour=15 -UseFixedTimeStep -FPS=30
./Scripts/mac.sh tour -RenderOffScreen -NoSound -ValeWalk -ValeRoad -ClassVale -TravelLook=2
./Scripts/mac.sh tour -RenderOffScreen -NoSound -ValeWalk -PlayerStudy -ValeSeed=44 -MarketHour=14 -UseFixedTimeStep -FPS=30
./Scripts/mac.sh tour -RenderOffScreen -NoSound -ValeWalk -PlayerInterrupt -ValeSeed=44 -UseFixedTimeStep -FPS=30
./Scripts/mac.sh tour -RenderOffScreen -DeterministicAudio -SoundCheck -ValeWalk -ValeRoad -PlayerAudio
./Scripts/mac.sh tour -RenderOffScreen -NoSound -PlayerBench -GraphicsPreset=High -MarketHour=15
```

Travel indices 0 through 5 mean Mage, Knight, Archer, Cleric, Orc and Berserker. Repeat the study at 60 and 120 Hz and use `-PlayerNear` for the short engagement. `-PlayerFilm` writes raw BGRA and stereo signed 16-bit PCM at 24 kHz in the game save directory. The names are PristonPlayers and PristonPlayersNear. Each take lasts nine seconds. Keep raw captures private. `-PlayerBench` emits wall, game, render and GPU frame times, the custom sampler and finalization cost, scene draw counter and sampled process memory. Benchmark without fixed playback or capture. For a fallback test run `-MageViews` on a separate cook without local player packages.

For a repeatable movement check add `-ValeWalk -PlayerMobility -UseFixedTimeStep -FPS=30` to a tour. It equips Trail Boots inside the disposable tour session, crosses the middle bridge on each look and checks speed, stamina exhaustion, contact count and a clean stop. The movement controller remains authoritative. The mesh waits for the traveller tick so that the visible foot and the sampled gait phase refer to the same step. Rapid braking completes the current stride without requesting intermediate gaits on consecutive frames.

`PLAYER_FRAME` records the sampled clip position, pawn and world ankle coordinates, event counts, strike countdown and stereo block peak. `PLAYER_MARK` records contact count and side, release serial, action age, visibility, confirmation and joint heights. `PLAYER_SOLE` uses a ray under each ankle and the reference ankle height to approximate the sole gap. For flat contact use the middle 22–59% of stance. Stance occupies 54%, 29% and 25% of the walk, run and sprint cycles respectively. Compare the same foot in contiguous samples. The markers approximate sole motion. They do not measure every vertex. A 30 Hz sprint may have only one sample in the flat interval.
