# Windbell Vale

**Hunting map 1 of 20 · single player · west of Sunwell**

Three campfires mark the road through flowering pear trees. The brass bells on the bridges go dark at dusk. A brook separates the bright clover pastures from a ridge of silver firs. The largest bell lies beyond the brook. A winged Vale Wyrm guards the ridge above it.

Windbell Vale is the first place to practise hunting, earn XP and collect materials. Clover grows beneath the pear trees and ferns mark the edges of pack clearings. Rain darkens the ground and winter can still cover it with snow. Services, shops and residents stay in Sunwell. Cities are counted separately from the 20 hunting maps.

Follow the trees around the vale. The orchard narrows beside East Bell, the ground opens out south of the brook and a spur of high ground shelters the fallen bell in the northwest. The treeline stays in place between visits, so you can learn a route even when the pack sizes change.

The packaged Mac tours measured **158,158 m² of connected ground** in Windbell Vale and **72,781 m²** in Sunwell. That gives players **2.17 times** the walkable area of the city.

[View from East Bell](Views/Windbell.jpg) · [Monster stats and rewards](#monsters-and-rewards)

![Windbell Vale routes. Sunwell is to the right, the two beginner fields are near East Bell and the Vale Wyrm is beyond the brook in the upper left.](WindbellVale.svg)

[Full-size route plan](WindbellVale.svg) · [Roadmap](ROADMAP.md)

## First visit

1. In Sunwell, choose **Walk to Windbell**. The character passes Sun Gate and the orchard fire. At the west cart choose **Enter Windbell Vale**. Merely walking past it leaves you in town.
2. At East Bell, choose **Pear Rows** or **Clover Fold** to approach a Clover Knave. The five field buttons lead towards the nearest available solo den on that route. Fields without any active monsters are still open for travel and gathering.
3. Click a monster to approach and fight. The red bar above it shows remaining health. A broken rim shows the next attack. Click a nearby clear spot to dodge and keep the solo target. Click the enemy again to close distance. Press **Esc** to cancel focus and run out of danger to end pursuit. See [combat and escape](WINDBELL_COMBAT.md).
4. Each win gives XP, gold and one material. Gold goes straight into your coin balance for purchases in Sunwell. Press **B** for the field guide, loot and total gold earned on hunts. Gathering Sweetleaf and Silver rush gives no XP or gold.
5. **Walk to East Bell** takes you back to the shelter. **Return to Sunwell** brings you to the cart on the town side. The clock, weather, music setting, XP and bag follow you across this trip. **Hunting progress lasts for the current play session.** Closing the app clears it. The existing local calendar save is separate.

## Bell Thief

Choose **Pear Rows**. Follow the trail west from the first Clover Knave for about nine metres. A goblin with pear blossom tucked into its hood patrols the bend. A stolen brass bell hangs from a green cord on its belt. Watch for the goblin to stop and listen before it turns back.

Click the **Bell Thief** to start a solo hunt. The camera turns to show both opponents. You can still orbit by hand. Listen for the bell to ring on the swipe and again as it swings back. The goblin has 34 HP and hits for 7. Each win earns 18 XP and one **Brass bell**, plus two gold. The thief returns after 50 seconds once you are 12 metres away. This extra den sits just off the ten regular sites in Pear Rows.

The encounter appears in local builds with the [supplied Tripo art](../ASSETS.md#bell-thief-in-windbell-vale). For a fresh local import, build with the editor closed and use the original rigged GLB. The importer preserves existing packages. Before a new iteration, checkpoint the working files and move the existing `Content/Vale/BellThief` folder outside Content.

```sh
./Scripts/mac.sh build
/Applications/Blender.app/Contents/MacOS/Blender --background --factory-startup --disable-autoexec \
  --python-exit-code 1 --python Scripts/bell_thief.py -- "$HOME/Downloads/fantasy goblin.glb" "$PWD/Saved/Goblin"
./Scripts/mac.sh editor /Engine/Maps/Entry -ExecutePythonScript="$PWD/Scripts/import_bell_thief.py" -unattended -nosplash -NoSound -stdout -FullStdOutLogOutput
./Scripts/mac.sh package
./Scripts/mac.sh screenshots -RenderOffScreen -NoSound -ValeWalk -BellThiefWalk -MarketHour=14 -UseFixedTimeStep -FPS=30
```

Look for `PRISTON_BELL_THIEF_SAVED` after import. The editable Blender file and the GLB with five named clips are in `Saved/Goblin`. Unreal uses a single 30 fps sequence with the same markers. The hunt sets the pose from the patrol distance, counter, impact and fall timers. The dedicated walk checks the route, selection, counterattack damage, reward, cooldown and return to Sunwell.

For a close view of just this encounter, add `-BellThiefWalk` to the [Mage reel command](DEVELOPMENT.md#windbell-vale). The output files are `BellThief.bgra` and `BellThief.pcm` in the same formats as the Mage reel.

## Pack clearings

Choose **Scout a pack** to approach the nearest occupied clearing. The route ends about 14 m from its centre. Look for a ring of mushrooms and ferns around a bare patch with rocks on the far side. The monsters give chase when you come within 10 m of the centre. Clicking one from the edge can provoke the group early.

| Where | Monsters | What to expect |
| --- | --- | --- |
| Hazel Rise | Thornshots | A first group hunt north of Bell Road |
| Reed Bend | Brook Seers | A longer fight south of the road |
| South pasture in Bellscar | Scale Wardens | The hardest group beyond the brook |

Each group starts with **three to five monsters**. They close in from several directions, with separate health and attack timers. Look for the amber lane in Hazel Rise, the gap between blue crests in Reed Bend and the low glowing shoulder in Bellscar. Only one major attack can be active per group. Smaller attacks can overlap. Stand still to defend yourself automatically, or click one to focus on it. Each win gives the same material, gold and XP as a solo win. Each group member deals one third of its solo hit, rounded up.

**Starfall** is the Mage’s first group skill. In the [pack playtest](DEVELOPMENT.md#windbell-vale), press **Q** or click the Starfall icon when several attackers are in reach. A star falls on each member of the active pack within four metres, up to five at once. The numbers above them show how much health they lost. Solitary creatures, plants and other packs stay out of the fight.

The [Cleric](CLERIC.md) starts with Divine Rays on **Q**. Get within 4.5 m of a selected solitary foe or enter an occupied clearing. A single downstroke hits up to six foes around the Cleric, including those behind him. Bellfall is a separate aimed spell available from level 7. Use **H** to put it on the bar at rest.

The Mage needs no mana or training for this skill. An empty cast costs nothing. Once the cast starts, the button counts down 3.25 seconds until it’s ready again. Each star takes 0.76 seconds to land. If a monster moves out of range before impact it escapes the hit. At level one, a star deals up to 32 damage and delays the next attack by 1.45 seconds. The Mage resumes his basic attack automatically. Every defeat counts towards XP and drops, including simultaneous wins.

**To escape, run out of the clearing.** Pressing Esc alone leaves you in range. The group turns back at 16 m from the centre. Survivors recover and keep patrolling. After a kill, the group reforms with a fresh random size after 105 seconds out of combat, once the traveller is at least 22 m away. The two beginner circuits and Bell Road remain clear of group attacks.

[Campfire at night](Views/WindbellFire.jpg)

### Listen to the vale

The [sound controls and cue inventory](AUDIO.md) cover both regions. Contacts use the player mesh’s side and serial, with separate textures for wet banks, meadow, road, snow and wooden crossings. Monster steps, wind-up, release, contact and fall use the same events as the visible encounter. Leaving combat eases the music back towards its exploration balance.

Sunwell keeps its own music. Windbell has a pipe melody, plucked strings and a drum pulse that builds during a hunt. Listen for soft footfalls in grass, wings above and the rustle of a group closing in. The spell rises in pitch as the Mage raises his hand. Impacts and calls follow the direction of the attack. Press **K** to mute or restore footsteps for this play session. The brook and campfires follow the camera’s direction. **M** silences the music and leaves the outdoor sounds audible. Only the three campfires light the landscape at night. Spell trails use emissive geometry.

## Monsters and rewards

The nine new monsters occupy the original 66 regular dens and one rare den. The Bell Thief has a separate den in Pear Rows. The pack clearings add three to five attackers each. Numbers below are for a solo encounter. Caster types can answer at range and switch to melee within 2.45 m. The Vale Wyrm is the rare encounter, with a four-minute respawn.

| Monster | Attack | HP | Hit | XP | Gold | Drop | Solo dens |
| --- | --- | ---: | ---: | ---: | ---: | --- | ---: |
| Clover Knave | Melee | 16 | 3 | 9 | 1 | Clover knot | 8 |
| Orchard Guard | Melee | 24 | 5 | 13 | 1 | Pear seal | 9 |
| Thornshot | Ranged and melee | 34 | 7 | 18 | 2 | Briar seed | 11 |
| Bell Thief | Melee | 34 | 7 | 18 | 2 | Brass bell | 1 |
| Briar Watch | Melee | 46 | 9 | 23 | 2 | Thorn ring | 7 |
| Reed Hexer | Ranged and melee | 60 | 11 | 29 | 3 | Reed mask | 7 |
| Brook Seer | Ranged and melee | 76 | 13 | 36 | 4 | Brook glass | 12 |
| Scale Warden | Melee | 94 | 15 | 43 | 5 | Ember scale | 8 |
| Bellscar Orc | Melee | 114 | 17 | 51 | 6 | Iron crest | 4 |
| Vale Wyrm | Ranged and melee | 136 | 19 | 60 | 12 | Wyrm heart | 1 |

A lost fight restores the traveller to full health at East Bell with their coins, bag and XP intact. HP recovers between encounters, faster along the safe road. The first level takes 90 XP. Either starter circuit yields 124 XP for its ten regular dens.

### Local monster art

The [nine supplied GLBs](../ASSETS.md#windbell-monsters) stay local. A build without these imports keeps the fields and plants, leaves their monster sites empty and hides unavailable entries in the guide. The original Bell Thief uses its own import above.

For a fresh import use Blender 5.3 and a tools environment with NumPy and meshoptimizer 0.2.30a0. Put the nine source files in a single local directory. The script uses their original filenames. Checkpoint the previous import before moving it out of Content. With the editor closed, run from the project directory.

```sh
./Scripts/mac.sh build
python3 Scripts/vale_reduce.py "$HOME/Downloads" Saved/MonsterMeshes
for i in 1 2 3 4 5 6 7 8 9; do
  /Applications/Blender.app/Contents/MacOS/Blender -b --factory-startup --disable-autoexec --python-exit-code 1 -P Scripts/vale_rig.py -- "$PWD/Saved/MonsterMeshes" "$PWD/Saved/Monsters" "$i"
done
./Scripts/mac.sh editor /Engine/Maps/Entry -ExecutePythonScript="$PWD/Scripts/import_vale_monsters.py" -unattended -nosplash -NoSound -stdout -FullStdOutLogOutput
./Scripts/mac.sh package
./Scripts/mac.sh screenshots -RenderOffScreen -NoSound -ValeWalk -MonsterWalk -UseFixedTimeStep -FPS=30 -MarketHour=14
```

Each of the nine sequences runs at 30 fps. Watch starts at frame 0, Patrol at 91, Strike at 116, Cast at 153, Stagger at 190 and Fall at 203. The GLB has separate named clips. The Blender and Unreal versions use one timeline. The monster walk tests nine solo battles with a fresh health pool and a level appropriate to each opponent. It checks counters, spell launches, XP, material counts, cooldowns and the spendable coin balance.

### Clover Knave animation

The optional [Knave import](../ASSETS.md#clover-knave-motion) replaces the six shared clips for this species. With only the original monster set installed, the Knave still uses the shared clips. No level or Blueprint edits are needed.

| Clip | Frames at 30 fps | Motion |
|---|---:|---|
| Watch | 0–120 | Breathing, sniffing and looking around |
| Patrol | 121–153 | Two alternating steps over 66 cm before model scaling |
| Pivot | 154–184 | Stepped half turn, with heading driven by the game |
| Guard | 185–233 | Crouch and shift weight while facing the traveller |
| Rake | 234–270 | Right hand sweeps down, contact at 252 |
| Scoop | 271–307 | Left hand sweeps up, contact at 289 |
| Stagger | 308–320 | Standalone reaction for animation review |
| Fall | 321–375 | Knees give way, seat and shoulder hit, heels settle |

The game stops the approach at 1.57 m. Both swipes land on local frame 18. The jump covers the remaining gap and the hit sound follows the damage timer. Incoming hits tilt the chest and head over the current action so the swipe continues. Gold appears as the body lands. The Knave disappears after 2.15 seconds. HP, damage, cooldown and rewards follow the table above.

To rebuild, first run the local monster import above. Point `MIXAMO` to a local directory containing the four [animation files](../ASSETS.md#clover-knave-motion). Start from the original `CloverKnave.blend` produced by `vale_rig.py`. With the editor closed, checkpoint and move any previous `Content/Vale/Knave` out of Content before importing.

```sh
/Applications/Blender.app/Contents/MacOS/Blender -b --factory-startup --disable-autoexec "$PWD/Saved/Monsters/CloverKnave.blend" --python-exit-code 1 -P "$PWD/Scripts/clover_knave.py" -- "$PWD/Saved/Knave" "$MIXAMO"
./Scripts/mac.sh build
./Scripts/mac.sh editor /Engine/Maps/Entry -ExecutePythonScript="$PWD/Scripts/import_clover_knave.py" -unattended -nosplash -NoSound -stdout -FullStdOutLogOutput
./Scripts/mac.sh package
PRISTON_TOUR_SIZE=1920x1080 ./Scripts/mac.sh tour -RenderOffScreen -NoSound -ValeWalk -ValeReel -KnaveReel -MarketHour=14 -ValeSeed=5 -UseFixedTimeStep -FPS=30
./Scripts/mac.sh screenshots -RenderOffScreen -NoSound -ValeWalk -MonsterWalk -UseFixedTimeStep -FPS=30 -MarketHour=14 -ValeSeed=44
```

The reel checks both hands at impact, the final head height, damage and rewards in two encounters. It writes `CloverKnave.bgra` and stereo `CloverKnave.pcm` to the packaged game's Saved directory. For manual play, launch the Development app with `-PristonTour -ValeWalk -ValeReel -KnavePractice -ValeSeed=5 -MarketHour=14` and click the nearest Knave in Pear Rows.

## Where to hunt

| Circuit | Rank mix | Sites | Mean XP per win | Run time before stops |
| --- | --- | ---: | ---: | ---: |
| Pear Rows | 1–3 · pear trees and blossom | 10 | 12.40 | 288 m, 75 s |
| Clover Fold | 1–3 · open pasture | 10 | 12.40 | 287 m, 75 s |
| Hazel Rise | 2–4 with two rank 6 Brook Seers | 12 | 22.25 | 360 m, 93 s |
| Reed Bend | 3–6 · Reed Hexers on the low bank | 12 | 26.83 | 359 m, 93 s |
| Bellscar | 5–8 · two linked pastures | 22 | 40.64 | 705 m, 183 s |

The 33 dark dots on the plan each mark a den. A second sits halfway along each leg. The gold dot in Pear Rows marks the Bell Thief. The measured drawing gives 6–10 seconds of movement between dens at 3.85 m/s, excluding terrain, turns and fights. The short trail through Bellscar divides it into 422 m and 373 m laps. The safe road is 376 m long with a protected margin of 8 m from its centreline and a 20 m arrival refuge. Each of the three bridges crosses the same brook.

Regular respawns take 50 seconds for ranks 1–3, 68 seconds for 4–6 and 90 seconds for 7–8. The timer runs while in the vale. An occupied den waits until the traveller is at least 12 m away. Sweetleaf grows in the two starter areas. Silver rush grows on each side of the south footbridge. These four plants recover in three minutes.

## Overlap across twenty hunting maps

Only Windbell Vale is built. The following is a balancing plan for the remaining nineteen. A player can cross a border early to try an easier monster there, or return to the previous map for a hard hunt. In particular, **map 2 opens at rank 4**. Its lowest monsters award 23 XP, while the Bellscar Orc on map 1 awards 51 and the Vale Wyrm awards 60. Ranks 4–8 are ordinary on both sides. Keep the same species stats and XP on both sides whenever a monster crosses a border.

For the initial curve, move the eight ordinary ranks up by three per hunting map. Reserve the next rank for an optional rare. The means below weight each of Windbell's 66 ordinary sites equally, excluding packs, the rare and plants. Future rows project that mix at higher ranks. They are targets until each new roster is authored.

| Hunting map | Ordinary | Optional rare | Mean rank | Mean XP |
| ---: | ---: | ---: | ---: | ---: |
| 1 | 1–8 | 9 | 4.27 | 26.23 |
| 2 | 4–11 | 12 | 7.27 | 46.77 |
| 3 | 7–14 | 15 | 10.27 | 73.32 |
| 4 | 10–17 | 18 | 13.27 | 105.86 |
| 5 | 13–20 | 21 | 16.27 | 144.41 |
| 6 | 16–23 | 24 | 19.27 | 188.95 |
| 7 | 19–26 | 27 | 22.27 | 239.50 |
| 8 | 22–29 | 30 | 25.27 | 296.05 |
| 9 | 25–32 | 33 | 28.27 | 358.59 |
| 10 | 28–35 | 36 | 31.27 | 427.14 |
| 11 | 31–38 | 39 | 34.27 | 501.68 |
| 12 | 34–41 | 42 | 37.27 | 582.23 |
| 13 | 37–44 | 45 | 40.27 | 668.77 |
| 14 | 40–47 | 48 | 43.27 | 761.32 |
| 15 | 43–50 | 51 | 46.27 | 859.86 |
| 16 | 46–53 | 54 | 49.27 | 964.41 |
| 17 | 49–56 | 57 | 52.27 | 1,074.95 |
| 18 | 52–59 | 60 | 55.27 | 1,191.50 |
| 19 | 55–62 | 63 | 58.27 | 1,314.05 |
| 20 | 58–65 | 66 | 61.27 | 1,442.59 |

For a new map, mix encounters within each habitat. Put a familiar monster near the crossing, a moderately tougher one along the main loop and an optional challenge off the route. Recalculate averages using the actual site counts. Reject a roster if mean health, hit or XP falls below the preceding map, or if the entry rank exceeds the preceding ordinary maximum. Test XP per minute and retreats over five laps on each side at equal player level. A jump in XP per win alone does not guarantee fair progression.

[Windbell.h](../Source/Priston/Windbell.h) holds the shared rank rules. For rank r, health is 10 + 5r + r², damage is 1 + 2r and XP is 6 + 3r + floor(r²/3). [Windbell.cpp](../Source/Priston/Windbell.cpp) holds the den mixes, gathering positions, cooldowns and local reward logic. The bag currently counts materials. Trading, equipment, multiplayer authority and persistent characters remain later milestones.

## Level and verification

The separate UE 5.9 level is `/Game/Maps/WindbellVale`. The survey frame is 540 × 400 m. The playable outline follows the [windings of the treeline](../Source/Priston/WindbellRim.h). The terrain, collision barriers and in-game chart all use the same 48 radii and smooth interpolation. The route plan approximates that curve with cubic arcs. Map coordinates start at the north-west corner, east right and south down. Convert to world centimetres with `100 × (x − 270, y − 200)`. A walkable surface of at least 150,000 m² and twice the connected area of Sunwell is the acceptance threshold. Ignore water, scenery beyond the rim and isolated floors. Use the same [Recast flood](../Source/Priston/MarketTour.cpp) from the actual player location in both maps.

Follow the [development setup](DEVELOPMENT.md). A normal checkout includes the map and pasture material through Git LFS. The helper can create them from original sources when absent from a source-only checkout. It preserves existing levels and materials.

```sh
./Scripts/mac.sh build
./Scripts/mac.sh package
./Scripts/mac.sh tour -RenderOffScreen -NoSound
./Scripts/mac.sh tour -RenderOffScreen -NoSound -ValeWalk -ValeRoad
PRISTON_TOUR_SIZE=2560x1920 ./Scripts/mac.sh screenshots -RenderOffScreen -NoSound -ValeWalk -ValeSurvey -MarketHour=13 '-ExecCmds=r.Fog 0'
./Scripts/mac.sh screenshots -RenderOffScreen -NoSound -ValeWalk -MarketHour=14
./Scripts/mac.sh screenshots -RenderOffScreen -NoSound -ValeWalk -MarketHour=22 -MarketSnow
```

Use `-ValeSeed=1`, `-ValeSeed=5` or `-ValeSeed=11` with the tour to test three, four or five Thornshots. With `-DeterministicAudio -SoundCheck` instead of `-NoSound`, the test checks the field mix and writes four eight-second scenes to `WindbellMix.pcm`. It also renders five seconds of walking twice with identical ambience, subtracts the muted pass and stores the isolated result as `WindbellSteps.pcm`.

The short field tour moves the traveller near the town cart and first den after checking their routes. Add `-ValeRoad` for the full town walk and Clover Knave approach. The tour checks all legs, every site from East Bell, direct bridge paths both ways, a Clover Knave selection, XP, collection, the guide, fire positions, group attacks, escape, retained drops and the trip back to town. Captures include monster portraits, the HUD and landscape. Check actual image sizes separately from requested resolution.
