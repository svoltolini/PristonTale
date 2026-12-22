# Priston · Light, weather and contact

Sunwell and Windbell share one calendar. Keep warm areas small enough that they still read against moonlit stone. Follow the gold sign and jade doorway to the Sun & Bell, look across the mill race at night, then walk under the red roof at East Bell during rain.

## Runtime ownership

| Location | Source | Behaviour |
| --- | --- | --- |
| World | MarketLighting.cpp, MarketInteriors.cpp | A cached sky capture, the existing exposure, local bloom, sun and moon shadow cascades and short contact shadows. Eave, wheel and East Bell bounce lights have bounded radii. Indoor transitions disable the outdoor pools. The three rooms use their own practical lights. |
| Air and seasons | MarketWeather.cpp, PristonRoofs.h, Scripts/vfx_roofs.py | Gusts follow the calendar. The masks for rain, flakes and ground keep the landing areas drier. The East Bell precipitation ceiling follows the tile slope in Windbell/workshop.py. The pottery uses its cutaway test as well. Full rooms suppress precipitation. Existing seasonal trees and snow banks remain calendar driven. |
| Canal, lake and fountain | MarketWeather.cpp, MarketFish.cpp, Scripts/weather_art.py | Fountain streams terminate at the pool. The foam, lamp glints, bridge shade, lake shore and five skiff positions use the built geometry. The wheel shares its shaft rate and blade angle with the spray. Trout rings start at the two surface crossings. The mixer sends the landing event once with its existing 50 ms lead. Hardware output latency varies. |
| Fire | MarketLighting.cpp, Scripts/Windbell/import_vale.py | Separate fire meshes for the street, the hearth and the camps. The ember hue, rise and breeze change together. The inn suppresses outdoor wind. M_Cinder provides the field fire colour. |
| Ground contact and services | ContactEffects.cpp, MarketSound.cpp, TravellerInventory.cpp, Waylight.cpp | Read the traveller’s footfall serial, side and strength. Require grounded displacement and a valid surface at the shoe. The same floor classifier drives footstep sound and visible stone, wet bank, grass and snow contacts. Warps and appearance changes flush previous marks. One transient mesh holds at most twelve marks. A normal step lasts 0.30 s, forge sparks 0.42 s and a service response up to 0.66 s. |
| Exploration | MarketPortal.cpp, WaylightHUD.cpp, Waylight.cpp | The seal crest uses the existing progress value. The trail keeps its display order and contrast. Learning, using a draught and changing equipment observe the existing success branches. |
| Player and creature effects | Mage.cpp, Windbell.cpp, WindbellMagic.cpp | Both Mage looks, Knight, Archer, Cleric, Orc and Berserker use their current action clocks. A warning chevron belongs to an attacking creature. A projectile follows its launch and connection state. A cancelled or lost attack closes at the hand. The hit visual reads the confirmed point. Starfall reads the locked targets and scales secondary detail with group size. No damage, selection, reward or cooldown is computed in the drawing code. |
| Accessibility | PristonEffects.cpp, MarketPlay.h | Low, the existing reduced motion setting, the launch flag `-ReducedEffects` and the console variable `priston.ReducedEffects 1` select quieter secondary layers. Warnings, active missiles, primary trails and confirmed impacts stay present. The launch flag overrides a zero console value. |

Use the project's existing procedural mesh and material paths for the small spray, contact, fire and combat batches. The [wand Cleric](CLERIC_WAND.md) uses NS_SunThread for branching strikes. The earlier [Stage B](CLERIC.md) used NS_IonDust for secondary landing debris. Its source is the UE 5.9 DirectionalBurstLightweight template. BellLight.cpp creates the main rays, ground marks, frost and spell shapes. Reduced effects retain the main cues. The Cleric requires no changes to saved maps or Blueprints.

## Rebuilding the artwork

Start with an isolated complete checkout and checkpoint existing packages. Use UE 5.9 and the tools from the project development guide. Paths below are relative to the project unless a separate working directory is stated.

1. Run `python3 Scripts/vfx_roofs.py` after changing the canopy table. It writes the matching C++ include. Run `./Scripts/mac.sh build`.
2. In a fresh empty authoring directory run `python3 /absolute/project/Scripts/vfx_fields.py`. The project’s Windbell XML helper creates an editable Substance Designer document. Its temporary template folder can stay in the authoring directory. Run Designer’s cooker and renderer from there.

```sh
tools="/Applications/Adobe Substance 3D Designer/Adobe Substance 3D Designer.app/Contents/MacOS"
"$tools/sbscooker" --alias "sbs://$tools/../Resources/packages" --inputs Spindrift.sbs --output-path .
"$tools/sbsrender" render --inputs Spindrift.sbsar --output-path . --output-name '{outputNodeName}' --output-format png
python3 /absolute/project/Scripts/vfx_pack.py
```

3. The packer uses Pillow and NumPy. Put the 512 × 512 TGA at `Saved/VFXSource/T_Spindrift.tga`. The four linear mask channels carry Mist, Crests, Froth and Curls respectively. They provide smoke opacity, jet striations, spray breakup and eddy variation. The texture uses TC_MASKS with sRGB off.
4. Recreate the optional metre-scale contact study with `blender --background --factory-startup --disable-autoexec --python-exit-code 1 --python Scripts/vfx_study.py -- /new/path/Study.blend`. The reference curves are construction geometry. The game calculates the trajectories directly.
5. Run the narrow importer, followed by a separate reload in a new editor process. This explicitly replaces graph expressions in owned materials. It does not execute the bulk market or Vale builders.

```sh
ue="/Users/Shared/Epic Games/UE_5.9/Engine/Binaries/Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor"
for script in import_vfx check_vfx; do
    "$ue" "$PWD/Priston.uproject" /Engine/Maps/Entry -ExecutePythonScript="$PWD/Scripts/$script.py" -unattended -nosplash -NoSound -stdout -FullStdOutLogOutput
done
```

M_River has graph revision 2. M_Rain and M_Snow have revision 3. M_Spray, M_Cobbles, M_Sky, M_Starwater, M_Spate, M_Headland and M_Cinder have revision 1. The last three live under `/Game/Vale/Scenery`. The other seven and T_Spindrift live under `/Game/Art`. The refresh retains existing material references and the project's existing water, stone, wood and current textures. Use `-VFXRiverOnly` or `-VFXRoofOnly` on the import run for the corresponding revision after an initial full import.

## Reproducing the review

Use a private package root. The normal helper writes to that root’s Builds and Saved directories. Leave other people's in-progress packages and editor sessions untouched.

```sh
./Scripts/mac.sh package > Saved/FXPackage.log 2>&1
python3 Scripts/vfx_cook.py Saved/FXPackage.log > Saved/FXCook.json
./Scripts/mac.sh tour -RenderOffScreen -NoSound
python3 Scripts/vfx_proof.py short --out Saved/FXProof/local-short
python3 Scripts/vfx_proof.py review --out Saved/FXProof/local-review
python3 Scripts/vfx_proof.py regression --out Saved/FXProof/local-regression
python3 Scripts/vfx_proof.py field --out Saved/FXProof/local-field
python3 Scripts/vfx_proof.py movies --out Saved/FXProof/local-movies
python3 Scripts/vfx_proof.py bench --out Saved/FXProof/local-bench
python3 Scripts/vfx_report.py Saved/FXProof Saved/FXReview
```

The cook check compares the cooked registry and the packaged IoStore directory. It verifies signature and architecture, records hashes and reports fresh shader compilation separately. A cache hit can lack a new shader-compile line. The texture is data and has no shader of its own.

The runner accepts `--only` followed by labels. Use fresh output names for retries. Each case has its own profile, command, log, viewport check and result. The bench suite waits for competing games and compilers. Run it on AC power without recording or encoding. Retain incomplete and noisy runs as diagnostics. For baseline pairs keep the earlier survey folders as `old-night`, `old-day` and corresponding weather names beside the suite directories. The older signed district survey is in `stable`. The extensive camera survey and raw frame writer are development-only code.

Use `Scripts/vfx_clips.py --out Saved/FXReview/clips --ffmpeg /path/to/ffmpeg` followed by individual completed run directories. Rerun the report after encoding. The encoder checks that 24 kHz stereo and viewport frames have the same duration, then decodes the resulting H.264/AAC movie. Keep recordings, local snapshots, caches and review files out of source control.

## Replaying specific checks

The controller masks the components of a resident directly in front of the player while the class picker is open. This operates on the local view only. Closing the picker restores the same resident, including work props. Run the rainy `lesson-close` case to try on both Mage looks at the teacher, cancel, then finish the normal Waylight journey. The fixture runs through the actual service and preview code.

| Evidence | Command label | What it covers |
| --- | --- | --- |
| `FX_STEP`, `MIX_EVENT id=0` | field, contacts and wetsteps | Match the movement serial and contact side. Ground codes 0–3 are dry stone, splash, powder and grass. The audio log uses the separate EFooting enumeration in AudioEvents.h. It can include contacts without drawn dust, for example when there is no solid floor hit. |
| `FX_EVENT` | regression, outfit and waylight | Check the successful upgrade against the anvil and the existing UI confirmations. Types 4–15 are forge, herb, level, recovery, mana, life, vigour, equipment, learning, preview, miss and interrupted. |
| `FX_ROOMS` | regression, transitions | Four circuits through the bank, library and inn in rain. Check component counts after returning to the street and compare process memory after warm-up. |
| `FX_LOCK` | field, lock | Disposable synthetic positions at 400 cm and just beyond. Exercise the installed five-member group at 30 and 60 Hz. A late entrant cannot join. A departing member cannot be hit. Empty and cooldown attempts cannot start a cast. The test runs in its own process. |
| `FX_GEOMETRY` | short, five | Time construction and game-thread submission of the shared section in microseconds. GPU render time is measured separately. The same TArrays are reset for subsequent frames. |
| `FX_CUT`, `FX_SYNC` | movies | The recorder pairs one viewport frame with 800 or 400 stereo frames at 24 kHz. Frame indices are zero-based. The wheel follows the entering paddle. The offline landing sound follows the crossing itself, while live hardware gets the regular lead. The local effects bed omits music and speech. Combat films use the existing encounter recorder. |
| `DenFrame`, `SunwellTime`, `FX_TIME` | bench | Use samples from uncapped real-time tours, two passes per scene. The normal audio pass uses the default output device. Use the activity list and power record beside the command to reject contaminated measurements. |

For isolated repeat checks use a fresh directory, for example `python3 Scripts/vfx_proof.py field --only lock den --out Saved/FXProof/retest-field`. The fallback suite expects a separate package cooked with the twelve original residents and without the optional player models, vendor wardrobe and creatures. Never remove shared assets to test it.

## Reading a night approach

The traveller already has a warm face light and a cool fill on lighting channel 2. The second light sits off the opposite shoulder. Its contribution increases with the street lamps at ordinary play distance and falls towards the close portrait. Snow reduces the extra return. A room visit disables the exterior adjustment. No additional lights, collision shapes, arm settings or gameplay inputs are installed by this pass.

Use the `film-inn` case to see the original starting camera negotiate the stall. The spring arm can shorten sharply here and flags can cross the traveller. The separate `film-facing` case uses the ordinary orbit and zoom controls in the development tour, turns toward the sign and stays at the hearth for longer. Both cases check position, weather readiness, heading, tilt and target distance after the exit. A return to the default camera is performed only after verifying the second view. Compare the two recordings with the same night setting. The three main art checks are InnDoor and Wheel at 22 h and Refuge at 14 h with rain. The recording rig does not change normal play.

The tour gallery uses original PNGs, including the laptop and ultrawide shots when available. A local comparison needs the retained proof tree beside the review folder. Use native image links for shadow or text checks. The video selector includes the output size, simulation rate, length and any camera chapters. An effects-only shot uses the existing offline mixer and omits music and dialogue. The full encounter recorder includes its own game mix. The 30 and 60 Hz study reports frame-aligned release and hit markers even without recording video. The live device has separate latency.
