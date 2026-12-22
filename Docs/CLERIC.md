# Cleric of the Sun Bell • Stage B archive

**Current build** · See [The wand Cleric](CLERIC_WAND.md). Varinha is now fixed. The earlier grip tables, flags and measurements below describe the archived Stage B build.

Private Development checklist, 17 December 2026. Use the spell names below as stable identifiers (ASCII PascalCase in code). A check means verified in the packaged build.

- [x] Register goal, check b81a544 and LFS, preserve app, Cleric packages and source in ../Priston-Cleric/Before.
- [x] A • paired focus rigs and clips, Niagara, sound, HUD, movement and field combat
- [x] A • University, mastery, lesson replay and first five unlocks
- [x] A • package, regressions, six sustained runs, encounters and capture review
- [x] B • levels 10–18, 20–35, 40–65, 70–100 in order
- [x] B • repeat package checks, compare timings, audit assets and deliver evidence

Complete through level 100. To resume, open ../Priston-Cleric/Review.html and choose a result by spell and grip. The local evidence links use the original folder layout. Stage A is preserved in Builds/Mac/WindbellA. The Before, A, VerifiedA, WindbellA and B folders are under ../Priston-Cleric. Compare Reports/Sustained.csv for Stage A with Reports/Casting.csv for Stage B.

| Level | ID | Staff | Wand | Packaged check |
|---|---|---|---|---|
| 1 | DivineRays | [x] | [x] | Six of seven, selected first, rear target included, one credit |
| 2 | Sunlance | [x] | [x] | 34 damage on a charged level 2 primary, 1 credit |
| 3 | PilgrimsGrace | [x] | [x] | Actual healing on self and an injured ally, no credit at full HP |
| 5 | Frostwake | [x] | [x] | Slow and root, repeat cannot extend the protected root |
| 7 | Bellfall | [x] | [x] | Two occupied pulses, one hit on leaving early, none after reset |
| 10 | ClearSpirit | [x] | [x] | The third basic gave 4 bonus MP |
| 14 | Hush | [x] | [x] | Successful interrupt, unavailable warning rejected |
| 18 | Sunbrand | [x] | [x] | One direct hit consumed one mark and granted one credit |
| 20 | Stormglass | [x] | [x] | Lightning shattered Chill even when the target resisted control |
| 25 | WinterCourt | [x] | [x] | Four hits and one practice point |
| 30 | StormRelay | [x] | [x] | Remote hit used a charge, blocked relay retained both |
| 35 | NoondayRay | [x] | [x] | Five hits, early cancellation stopped after two |
| 40 | Wayfarer | [x] | [x] | An eligible post-step hit granted a segment and started its timer |
| 50 | DawnOrbit | [x] | [x] | Three pulses with an immune target |
| 60 | WhiteSquall | [x] | [x] | Outbound and returning wave, one practice point |
| 65 | SharedSpark | [x] | [x] | Five beam ticks restored 8 stamina to a practice ally once |
| 70 | HighTempest | [x] | [x] | Four pulses, shared lock on the other two ultimates |
| 80 | LastLight | [x] | [x] | Delayed charged hit below 30% HP dealt eight times power |
| 90 | LongWinter | [x] | [x] | Initial hit and shatter with one credit |
| 100 | TheGreatBell | [x] | [x] | Thunder single-hit bonus, Dawn MP return and Winter Chill extension |

These are automated Development checks. Each run tests the resolver below the unlock level and at the gate, then drives the equipped traveller through all 15 exercises at level 100. The four passives and capstone use isolated trigger checks. The field cases below exercise actual Windbell enemies and rewards.

## Playing the local class

Press C, 4, Enter to choose the Cleric. H opens the spellbook. The equipped wand is displayed in the book. The previous build offered two grips at rest. Class, equipment and regions share this play session. Closing the app ends the traveller session including levels, mastery and spell practice. The calendar remains independent.

At the University ask Anselm to **Train spells**. Select an unlocked spell, choose **Practical** and use Q for the exercise. Esc returns to the book. Learn Waylight separately. The town charges and Silvan's draughts are for Waylight. The Cleric starts with 100 combat MP even before that lesson.

In the Vale click a hostile to approach and fire Bellbolts. Toggle automatic basics with T. Click ground to break away, or point and press X to take a swept Veil Step for 25 stamina. Q casts Divine Rays around your feet. Level 2 adds Sunlance on 4. Aim through the enemy, then release. At full proficiency hold either core attack to repeat. Press 5 for Grace before taking on a group and aim 6 for Frostwake. After level 7 select Bellfall in H and choose a slot to replace. Aim its circle on the ground. Fill the three marks by landing hits, then use the next Strike to spend them. Grace keeps the marks intact. Number keys 1–3 still work for consumables.

### Reaching level 100 in Development

In town, open **H** outside a lesson. Use **+** by **Test level** to advance to the next unlock. **−** goes back and refunds mastery. This changes the shared traveller level and resets current-level XP in this session. Use a new play session for a normal progression test. The controls are excluded from Shipping. The gear and key-layout controls sit under the curriculum. Each page lists five spells. Use the chevrons to change pages. Select a spell, then its destination key. Unlocks, mastery rank and proficiency are independent.

* Earn a point every fourth level. Ranks 2–5 require levels 4, 12, 24 and 40. In town **Refund all** returns the points without clearing use history.
* A successful field cast trains one point, even across multiple targets or pulses. Grace requires real healing. Hush requires a successful interrupt. Sunbrand needs a direct spell to consume a mark. The relay must actually extend Divine Rays. Anselm grants up to ten points for each first practical. Replays are free. Training does not grant XP or items.
* Hold and release to aim a line, cone or ground spell. At 100%, hold Divine Rays or Sunlance to repeat. Trained Sunlance locks the line on press. A ground click or Veil Step stops repetition. Hush, Sunbrand and Last Light use the hovered or selected foe. You can interrupt only an active enemy spell warning before the missile leaves.
* Three sun segments empower the next Strike or Ultimate. After 50% practice, either core spell can fill the sun. A spender does not earn a segment. A confirmed Bellbolt adds one even on a kill. A full miss releases the reservation if the previous 12-second timer remains valid.
* At 70 the last slot opens with High Tempest. At 80 and 90 the other choices share its remaining lockout. At 100, select The Great Bell on the fourth page. Switch between Thunder, Dawn and Winter when resting. Thunder is the initial engraving.
* The alternate field layout maps the four spells to Z, X, 4 and 5, ultimate to 6 and step to Y. Town navigation and Q inside a lesson keep their original keys.

### Combat and presentation ownership

`SunBell.h/.cpp` hold the single-traveller skill profile, deadlines, cast serials, target filters, delayed pulses and per-foe control state. `BellField.cpp` takes a snapshot of the active den and applies results through Windbell’s existing reward path. A projection uses the same resolver with no inventory writes. `BellLight.cpp` reads confirmed events and pending casts. `BellBook.cpp` handles the Canvas interface and contextual input. `BellTour.cpp`, `BellProof.inl` and `BellBalance.inl` contain Development coverage.

The action strip keeps the ten original clip ranges through frame 394. The two new focus bones are focus_grip and focus_tip, parented under the torso for upper-body layering. The extra takes use 31 inclusive samples each. The gameplay clock maps each cast to its own release and end. The existing capsule and ankle correction control placement. The back ornament remains part of the original surface. A future orbiting item could attach near the left shoulder in the wand variant. No orbital slot is active.

## Local build and verification

The base project needs the local player and Vale folders. Keep the input master unchanged. In a fresh private output directory run the commands below from the project root. Before importing, checkpoint any existing Cajado and Varinha packages and move those two folders outside Content. Leave the original Cleric folder installed. Use one editor process and no other asset writers.

```sh
export PRISTON_CLERIC="$HOME/Desktop/Priston-Cleric/Scenes"
for focus in Cajado Varinha; do
  /Applications/Blender.app/Contents/MacOS/Blender -b --disable-autoexec \
    "$HOME/Desktop/Priston-Players/Scenes/Cleric/Cleric_Rigged.blend" \
    --python-exit-code 1 -P "$PWD/Scripts/cleric_rig.py" -- "$PRISTON_CLERIC/$focus"
done
/Applications/Blender.app/Contents/MacOS/Blender -b --factory-startup --disable-autoexec \
  --python-exit-code 1 -P Scripts/check_cleric.py -- "$PRISTON_CLERIC"
./Scripts/mac.sh build
./Scripts/mac.sh editor /Engine/Maps/Entry -ModelContextProtocolPort=8291 \
  -ExecutePythonScript="$PWD/Scripts/import_cleric.py" -unattended -nosplash -NoSound -stdout -FullStdOutLogOutput
./Scripts/mac.sh package
./Scripts/cleric_tests.sh Check town high vale seed classes other waylight university sound rain
./Scripts/cleric_tests.sh Check staff wand levels wandlevels journey wandjourney balance trainedbalance benchplain bench
PRISTON_TOUR_SIZE=1280x720 ./Scripts/cleric_tests.sh Check film wandfilm sustainfilm wandsustain low wandmedium
PRISTON_TOUR_SIZE=1280x720 ./Scripts/cleric_tests.sh Check wandbalance trainedwandbalance staffhz60 wandhz60 staffhz120 wandhz120
./Scripts/cleric_film.sh Check film wandfilm sustainfilm
python3 Scripts/cleric_report.py "$HOME/Desktop/Priston-Cleric/Check"
```

Run tests with a fresh label in place of Check. The driver stores exact invocations and logs in Desktop/Priston-Cleric and raw Development recordings under the app container's Data/Cleric folder. Use real-time bench runs without other tests running. Fixed time steps measure game time. A tour controls the pawn through the game controller, stages levels and places the pawn at scenario boundaries. Sustained tests use a durable projection and normal level-2 strength, combat regeneration and action deadlines. Films use frame-matched effect renders with no music. The encoder uses Saved/ValeStudio/ffmpeg or a local executable supplied in FFMPEG. The short films use 30 frames per second. The 60 and 120 Hz scenarios use fixed simulation steps for gameplay checks.

### Stage A measurements

The pre-change High town tour at 2560 × 1440 with offscreen rendering and sound off averaged 10.19 ms (p95 12.49 ms). The first packaged combat sample on the same M5 Max at High had the following times. Ten warm-up frames per section were excluded. The comparison switch suppresses Cleric geometry and dust. The two runs have different frame counts and uncontrolled background activity. These figures describe individual runs.

| Scene | Effects | Samples | Median frame ms | p95 frame ms | Peak ms | Game p95 | Render p95 | GPU p95 |
|---|---|---:|---:|---:|---:|---:|---:|---:|
| Solo | On | 203 | 8.36 | 14.31 | 19.71 | 4.16 | 13.40 | 11.65 |
| Solo | Off | 139 | 12.13 | 19.18 | 22.06 | 9.34 | 20.10 | 14.52 |
| Five wardens | On | 552 | 11.36 | 16.98 | 20.93 | 4.33 | 17.02 | 16.56 |
| Five wardens | Off | 665 | 9.18 | 14.56 | 19.00 | 5.55 | 14.58 | 13.51 |

The first pack run with effects narrowly missed the 16.7 ms p95 target. The asset checker examined the complete Stage A strips. At the hold the staff tip was 2.33 m above the rig origin, the wand tip 2.40 m. Tip descent to sample 18 measured 0.86 m and 1.60 m respectively. The script uses the rig's hand axes to check contact. The supplied mesh has no separately jointed fingers.

### Combat measurements

The two packages use the v2 rank-1 costs and coefficients. The novice wait after recovery falls in proportion to the remaining practice. A skill snapshots rank and practice at release. A new point affects the following cast. All eight Strikes passed the buffered repeat at full practice, including the 1.62 s channel cycle. The other six Strikes keep their regular MP prices. The blessing and utilities retain 80% of their rank-adjusted cooldown, the ultimates 90%.

| Divine Rays practice | Cost in MP | Wait after recovery | Start to start |
|---|---:|---:|---:|
| 0% | 12 | 2,820 ms | 3,720 ms |
| 25% | 10 | 2,115 ms | 3,015 ms |
| 50% | 7 | 1,410 ms | 2,310 ms |
| 75% | 4 | 705 ms | 1,605 ms |
| 100% | 1 | 0 ms | 900 ms |

A single packaged encounter of each type was repeated with the other focus. Both sets produced these results at 30 simulation steps per second. The opening positions and levels are staged. The live enemies pursue and deal damage. Times include target selection and the opening approach within the encounter. XP/min excludes travel, waiting for respawns and time between engagements. The HP column is net HP lost. The novice uses automatic basics. The trained Cleric uses the fully practised core spells without basics and opens the pack fight with a fresh Bellfall.

| Opponent | Training | Seconds | HP lost | XP | XP/min | End MP | Basics |
|---|---|---:|---:|---:|---:|---:|---:|
| Clover Knave at level 1 | Beginner | 2.033 | 3 | 9 | 265.6 | 100 | 3 |
| Clover Knave at level 1 | Trained | 1.633 | 0 | 9 | 330.6 | 99 | 0 |
| Five Scale Wardens at level 7 | Beginner | 5.800 | 50 | 215 | 2,224.1 | 85.60 | 4 |
| Five Scale Wardens at level 7 | Trained | 3.733 | 40 | 215 | 3,455.4 | 75.47 | 0 |
| Vale Wyrm at level 7 | Beginner | 2.200 | 19 | 60 | 1,636.4 | 94.87 | 3 |
| Vale Wyrm at level 7 | Trained | 2.000 | 19 | 60 | 1,800.0 | 99 | 0 |

The pack clear improved by 2.067 s while the Wyrm still landed one hit. The starter creatures die too quickly to evaluate level 100 damage. The short fights support leaving the starter coefficients and shared economy unchanged. The movement and range checks, channel interruption, control windows, costs and target caps constrain repeated attacks. The useful next comparison would be with an appropriately durable late-game foe.

### Scope of the checks

* The field controller places the player at the start of each encounter. The Anselm journey uses navigation through town, interacts at the desk, takes the free lesson twice and travels by cart. The lessons use separate preview resources. The 20-level sweep uses a preset in the University court for all exercises. A practice ally exists inside the resolver. Multiplayer, trading, a second inventory for weapons and new item rolls are outside this slice. The current merchant representation has no optional class roll.
* Character motion uses the existing fitted hands, shared locomotion, flinch and recovery with new focus-specific takes. The speed and turn corrections remain procedural. The original wheel, robe, gloves and boots are parts of the supplied mesh. Grip positions and hand axes were sampled across both complete strips. These checks cannot establish perfect cloth clearance at every camera angle or on every slope.
* The test controller issues game commands and runs the game clock. It does not simulate every physical key or provide human playtesting. There are two selectable layouts. A trained Sunlance keeps the confirmed aim while the key remains held. The footage shows selected excerpts of the rotations. The six uncut minute-long measurements are in the logs. The effects-only audio on the clips is a separate render of action cues. Live audio has its own game mixer.

### 60-second rotations

All six rotations gave identical results between Stage A and Stage B at a fixed 30 Hz. Each used a level 2 Cleric, rank 1, 100% practice on the two core spells, 10/100 starting MP, one 100,000 HP projection and 2 MP/s regeneration. No basics, potions, additional buffs or rewards occurred in the measured windows. The controller requests an alternating spell inside the final 120 ms or holds one core input. Each extra delay below is the largest observed gap above the action duration. The last alternating cast was still winding up at the cutoff.

| Grip | Rotation | Starts | Hits | Min MP | End MP | Grants | Spends | Max extra ms |
|---|---|---:|---:|---:|---:|---:|---:|---:|
| Staff | Divine Rays | 67 | 67 | 10 | 63 | 51 | 16 | 0 |
| Staff | Sunlance | 87 | 87 | 9.8 | 43 | 66 | 21 | 10 |
| Staff | Alternating | 76 | 75 | 10 | 55 | 57 | 18 | 10 |
| Wand | Divine Rays | 67 | 67 | 10 | 63 | 51 | 16 | 0 |
| Wand | Sunlance | 87 | 87 | 9.8 | 43 | 66 | 21 | 10 |
| Wand | Alternating | 76 | 75 | 10 | 55 | 57 | 18 | 10 |

Independent resolver tests at 60 and 120 Hz reached the same totals. The maximum extra was 10 ms at 60 Hz and 1.667 ms at 120 Hz. A step of the respective simulation is 16.667 and 8.333 ms. These checks measure action timing. The game can render more slowly under load.

### Stage B visual and frame checks

The ordinary windowed town run averaged 14.79 ms (67.6 fps), p95 20.55 ms. The High offscreen town run averaged 27.87 ms (35.9 fps), p95 36.90 ms. The earlier town reference used the installed 15 December app. That version predates the 17 December source checkpoint and shows an older interface. Other local Priston processes ran during timing. These changes cannot be attributed to the Cleric alone.

| Scene | Effects | Samples | Median frame ms | p95 frame ms | Peak ms | Game p95 | Render p95 | GPU p95 |
|---|---|---:|---:|---:|---:|---:|---:|---:|
| Solo | On | 115 | 13.99 | 21.66 | 58.75 | 6.99 | 20.71 | 19.47 |
| Solo | Off | 113 | 9.82 | 36.87 | 122.37 | 6.60 | 36.83 | 9.98 |
| Five wardens | On | 588 | 9.23 | 20.85 | 73.19 | 8.30 | 20.61 | 10.66 |
| Five wardens | Off | 676 | 8.61 | 16.49 | 60.98 | 8.62 | 15.88 | 10.53 |

The High combat measurements ran with 100% render scale on Apple M5 Max, macOS 27.2.1, Metal, UE 5.9.0 Mac Development arm64. They exclude fixed time steps and video recording. Each effect-on run included a five-target downstroke. The figures do not establish a locked 60 fps.

The complete Stage B set comprises 32 packaged tours. The capture checker matched 120 PNGs at 2560 × 1440 and 42 at 1280 × 720 to their respective game viewports. Low ran at 55% render scale and Medium at 77%. Both 314-frame field recordings use a fixed 30 Hz clock. In the raw frames for each grip, the command arrived before the update on zero-based frame 183. The first bright columns above the caster appeared on frame 198, the sixteenth simulation update including the input frame. This is the first sampled update at or after the 520 ms deadline. The logs show five new hits and one heal. The 538-frame training clip includes a real kill and short excerpts from each sustained rotation.


A repeat with the effect-on run first measured 20.36 ms solo and 14.04 ms in the pack at p95. Effects off measured 24.29 ms solo and 21.84 ms in the pack. Town averaged 27.41 ms with p95 of 41.07 ms. Three other Priston processes were present at the start of the repeated combat measurement. The variation exceeds the apparent difference between effect settings. Reports/Repeat.txt contains the thread and GPU results. Use a single active game instance before making a performance commitment.

### Handoff

The playable Mac app lives at Builds/Mac/Priston.app. The separate checkpoint is Builds/Mac/WindbellA/Priston.app. The external Priston-Cleric folder contains Review.html, recordings in B, the paired Blender scenes and exported FBX files in Scenes, the original backup in Before and the Stage-A-Source and Stage-B-Source snapshots. Reports/changed-files.txt lists the edited source, documents, tools and private packages. Reports/Cleric.patch captures just the source and documentation relative to b81a544. No commit or upload is needed to play locally. Only the Mac Development configuration was built and exercised.
