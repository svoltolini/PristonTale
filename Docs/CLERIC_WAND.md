# The wand Cleric

The current playable Cleric uses **Varinha**. With the local models installed, the Cleric is the first-launch default. Press H for the spellbook. After changing class, use C, 4 and Enter to return to the Cleric. On the private Mac build, the plus control in town advances to the next unlock. Learn and replay active exercises with Anselm at the University. The training and mastery panel is available in the book. Binding, layout, progress and equipment remain in the existing traveller session. Version 1 profile imports consume the old staff or wand flag in place and select the wand. The old staff rig remains an archived source.

In Windbell Vale use Q near a group. With full practice, hold Q for one cast every 900 ms. Empty the selection or move out of the group and watch the charge stop when the targets are lost. Use T for automatic Bellbolt and X for a swept step. Numbers 4, 5, 6 and 7 operate the other slots on the standard layout. Change layouts in H. Low, reduced motion and the launch option `-ReducedEffects` preserve the primary cue. The three shared equipment slots still accept their normal boots, belts and clasps. There is no staff or wand inventory slot.

## What drives each cue

The simulation owns validation and damage. The effects read releases, pending pulses, confirmed feedback and status expiry. Distances below use game centimetres. Two lights and six Niagara components are allocated when the Cleric enters a field or a lesson. The procedural section reuses arrays and ticks after the skeleton. Varinha has articulated wrists and a rigid hand surface. The free palm rolls inward during the hold. The arm and focus strip are the existing Varinha performance. `focus_tip` supplies the world-space position even when the camera or player turns. No camera shake is added.

| Unlock | Presentation and verification point |
|---|---|
| Bellbolt and Veil Step | The launch position is frozen when flight starts. The point and tail use the pending contact. A separate fleck requires a hit. The step samples pawn positions during the sweep and releases the short trail at the landing. Existing grounded foot contacts and cloth motion remain active. |
| 1 · Divine Rays | The sapphire fringe, violet branches and white channel follow the crystal sweep. Contact remains at 520 ms. The full core and envelope last up to 305 ms with surface light to 362 ms. Closely stacked victims share the additive brightness at the ground. One electrical crack plays for a successful cast. |
| 2 · Sunlance | A spear point extends along the release direction. The first charged cross is larger. |
| 3 · Pilgrim’s Grace | Leaves track remaining attacks. The jade thread requires healing. |
| 5 · Frostwake | A widening front follows terrain. A protected or immune target does not get a new clasp. |
| 7 · Bellfall | A suspended bronze shell falls over its marked circle. Only the delayed echo has a smaller wave. |
| 10 · Clear Spirit | A blue bead appears on the qualifying third core hit when mana can return. |
| 14 · Hush | Arcs shut over an actual interrupted caster. |
| 18 · Sunbrand | The three prongs follow the remaining charges on the selected victim. |
| 20 · Stormglass | Ankle splinters use the Chill break timestamp. |
| 25 · Winter Court | The icy boundary carries four waves. Chips turn inward only when the target moves. |
| 30 · Storm Relay | A suspended little bell shows its charges and links only hits beyond the ordinary radius. |
| 35 · Noonday Ray | The shaft tracks the channel’s constrained aim. Five waves follow the live pulse deadlines. Cancellation clears the shaft. |
| 40 · Wayfarer | The heel wisp requires a completed step. A return accent requires the extra segment. |
| 50 · Dawn Orbit | Three low rings follow the player. The last empowered edge is heavier. A push streak needs real displacement. |
| 60 · White Squall | A narrow lane shows the outbound direction and a charged reversal. |
| 65 · Shared Spark | Jade accents require actual stamina gained. The practice partner is a simulated statistic with a nearby visual marker. There is no multiplayer ally in this slice. |
| 70 · High Tempest | A dark bank forms during the 600 ms lift. Four pulses share a fixed 350 cm radius. A bright 125 cm ring shows the empowered centre. Only confirmed hits connect to the ground. The low rumble follows each successful pulse. The cloud dissipates if the den clears. |
| 80 · Last Light | The aperture narrows during the delay. A low-health hit splits the sun. |
| 90 · Long Winter | A sheet and ankle clasp precede the separate two-second shatter. |
| 100 · The Great Bell | One to three strokes distinguish Thunder, Dawn and Winter. Only the actual lone hit, refunded mana or extended Chill receives a path accent. |

## Source and rebuild

Use an isolated copy containing the private character and Vale packages. Keep existing maps, Blueprints and the original Mage and Cleric masters intact. See [development](DEVELOPMENT.md) for UE 5.9 setup. The authored packages are in `Content/Characters/Players/SunBell`. No new downloaded effects are needed.

* `Source/Priston/SunBell.*` holds the resolver and version 1 profile reader. Feedback adds presentation facts. `BellField.cpp` passes through final displacement, stamina and audio. `BellLight.cpp` draws the aiming marks and projection targets. `BellSilk.h/.cpp` owns the pool, late pose sampling, geometry and surface treatment.
* `Mage.cpp`, `PlayerMotion.cpp`, `PlayerPicker.cpp` and `BellBook.cpp` handle rig selection, wrist pose, roster loading and the equipped-wand label.
* `BellAuthor.cpp` is compiled only in the editor. It embeds a copy of Epic’s UE 5.9 StaticBeam emitter, removes parent inheritance and configures a local-space 42-point fork with a bound material. `Scripts/cleric_light.py` authors the two additive shader graphs, including the taper, controlled noise, distortion and falloff. The primary line and contact shapes are authored procedurally. Low retains them when Niagara detail is disabled.
* To regenerate, checkpoint M_SunSilk, M_SunThread, NS_SunThread and M_TempestCloud. Move NS_SunThread outside Content in the private copy for a new system. The importer rebuilds both material graphs. Existing systems are preserved. Run a full cook after a resource change. For ordinary builds with the packages present omit both editor import lines.

```sh
./Scripts/mac.sh build
./Scripts/mac.sh editor /Engine/Maps/Entry -ExecutePythonScript="$PWD/Scripts/cleric_light.py" -unattended -nosplash -NoSound -stdout -FullStdOutLogOutput -ModelContextProtocolPort=8365
./Scripts/mac.sh editor /Engine/Maps/Entry -ExecutePythonScript="$PWD/Scripts/tempest_light.py" -unattended -nosplash -NoSound -stdout -FullStdOutLogOutput -ModelContextProtocolPort=8382
./Scripts/mac.sh package
./Scripts/mac.sh tour -RenderOffScreen -NoSound -GraphicsPreset=High
export PRISTON_REPORT="$PWD/Saved/WandChecks"
PRISTON_TOUR_SIZE=1280x720 ./Scripts/cleric_tests.sh Fresh levels journey film filmhz60 labfilm galleryfilm encounterfilm minutefilm
./Scripts/cleric_film.sh Fresh film filmhz60 labfilm galleryfilm encounterfilm minutefilm
PRISTON_TOUR_SIZE=2560x1440 ./Scripts/cleric_tests.sh Warm repeated
```

Choose a fresh run folder each time. Set FFMPEG to a local binary if needed. Run the last command separately, on a quiet machine. The real-time driver discards 4.5 seconds per group. The five-warden field sequence also needs an ordinary combat benchmark using `bench`. Fixed-step clips are illustrations of the game clock. Their effects mix uses the post-update snapshot that supplied the pixels. The lab and gallery use actual packaged gameplay with durable Development projections. The field film uses ordinary opponents. No camera plates, hand-painted strikes or offline glows are present in the game recordings.

The [Stage B record](CLERIC.md) retains original training and balance evidence and historical grip tests. In current builds the old -Wand switch is redundant. Reserve the Mage’s staff and its separate character work for the Mage pass.

The additional `encounterfilm` sets the level, starting resources, position and den between shots. In each shot Windbell uses the regular monster AI, warnings, collision, damage and recoil. The 22 chapters include separate capstone choices. Use the durable projections to see all four pulses or a late shatter when a field opponent would die before that stage. The integration project also contains the Sundial adapter and painterly Vale scenery. It is a local test snapshot. Shared source edits are limited to the Cleric work.


## Storm and thunder

The shared combat logic remains in SunBell. Tempest.cpp reads the lift, current area and confirmed hit events. It uses a separate translucent section for the cloud and its footprint. The electric arcs use the existing additive material. Two lights are shared with Divine Rays. Low and reduced settings keep the primary strikes and concentric boundary cues with fewer billows, no falling spray, no extra forks and no contact lights. The storm shader can be regenerated independently with Scripts/tempest_light.py.

PristonFoley.cpp synthesizes the electrical windup, direct crack and filtered air pressure. A successful High Tempest pulse sends a single sound event. The four pulses vary in stereo placement and their final echo length. BellField and the Development movie recorder read the same confirmed victim counts. Divine Rays retains its separate charge, contact, early-stop behavior and 900 ms trained interval.

For inspection, use -ClericTour -BellQuick -WandBook -TempestStudy for the regular and empowered exercise, with -ValeSeed=44. The full -WandHunt movie still covers the field encounter. The Thunderhead review build adds a separate extended encounter for evaluating all four pulses against the same pack. Ordinary encounters retain their original health. -WandTrace logs individual grounding events. -BellFilm requires fixed time. The summoned wind and thunder are effects on the action bus.
