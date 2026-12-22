# Windbell Vale combat

Click a monster to approach. Look at the ground when it plants its feet. A broken rim shows where the centre of the traveller is at risk. An ordinary movement click can leave that area. A hit needs contact with the marked area or moving front, even if the player remains in reach. An expired mark, ash, loose seeds, foam and the echo of a bell are harmless.

A valid solo ground click within 335 cm of the player can keep the enemy selected, with its remaining HP. The destination must be outside sanctuary and within the enemy's engagement radius plus 335 cm. Click the enemy again to approach after the dodge. Long moves and Esc still cancel focus. In an active Cleric encounter or pack, moving out of the leash or returning to safety ends pursuit. Esc by itself does not make a clearing safe. Press **B** for each tell and drop.

## Reading an attack

The times below run from commitment to the scheduled contact or end of flight. They are nominal solo times. The caster commits at its current separation. A crossing can meet a travelling front sooner. A member reaching attack range late may have less preparation time. One signature occupies one existing attack opportunity.

| Creature | Action | Time | Safe response |
|---|---|---:|---|
| Thornshot | Briar Dart | 1.03 s | Leave the 75 cm lane. Its three seeds line up before a 0.43 s flight. |
| Scale Warden | Ember Rush | 0.78 s | Step across either side of the 100 cm lane. The final drive lasts 0.18 s. |
| Vale Wyrm | Cinder Breath | 0.95 s | Take either flank of the 38° fan. The last 0.18 s carries the fire to the rim. |
| Reed Hexer | Marsh Seal | 0.92 s | Step out of the fixed 94 cm radius circle before the water rises. |
| Brook Seer | Split Current | 1.06 s | Enter the 105 cm gap between the two moving crests, or get outside both. |
| Clover Knave | Clover Pounce | 0.68 s | Step back from the small leaf circle. A miss ends with a paw print. |
| Orchard Guard | Orchard Brace | 0.68 s | Circle outside the 50° wedge on the planted side. |
| Bell Thief | False Chime | 0.84 s | Wait out the hood flick. The short brass arc marks the one dangerous sweep. |
| Briar Watch | Root Sweep | 0.77 s | Leave the wide violet arc. The furrow ends at the reach limit. |
| Bellscar Orc | Bellscar Quake | 0.88 s | Leave the 99 cm radius circle in front of the raised arms. |

Six close fighters open with their signature and mix in ordinary responses. The four hybrids choose close through 245 cm, ranged beyond it. The Wyrm reaches 540 cm and the other three reach 425 cm. The refined Knave reaches 157 cm. The other melee limits remain 235 cm. Keep all stats, progression and economy in the existing game rules.

## Simulation and presentation

- `WindbellThreat.h` owns the geometry, hint and timing definitions. `WindbellThreat.cpp` locks a unique action, feet, forward axis, intended aim and ground mark. The original intent fits the motion even when the centre of an impact circle is inset so its edge ends at maximum reach.
- The solver clips a tick to the flight interval and intersects the moving player with the moving dart or crest in relative coordinates. Each crest remembers its own cover. Other attacks interpolate the player to the contact instant and test the frozen disc, wedge or lane. The same live flag closes both crests on a hit. One hit produces one reaction, cue and HP change. Miss effects stay in the world. A cancelled attack cannot finish from an animation callback.
- `Windbell.cpp` owns timing, stagger, central recovery, Starfall, reset and rewards. Each group chooses its approach slots at alert. An active major warning or its short rest prevents a new major. Before accepting an attack, the pack tests an exit against current footprints and sweeps a capsule through the intervening ground. A blocked attempt consumes its turn. The separate physical and visual positions preserve gameplay queries while the bodies spread.
- `BellField.cpp` shares the cast state with Hush. Only an unreleased spell is eligible. The Hush suggestion additionally requires a selected visible target, sufficient level and MP, reach and enough time to complete the lift. A broken seal withdraws without a pulse. Frostwake and the existing control immunity still belong to the Cleric code.
- `CloverKnave.cpp` and `DenMesh.cpp` layer preparation, recoil, follow-through and settling on the existing skeletons. Both Knave swipes use local sample 18. The general rig uses sample 16. A casting hand or jaw supplies the release origin. `ThreatArt.inl` draws ground-following edges, travelling heads and contact debris in the existing transient 3D section. Low and reduced effects preserve the footprint. The new nonmusical accents use the existing spatial cue path in `PristonFoley.cpp`. No extra map, Blueprint, persistent actor, light, audio file or character package is required.
- See [monster production](WINDBELL_MONSTERS.md) for editable scene provenance, safe import order, the refined and legacy Knave paths, and rollback. No retiming of source clips or asset import is needed for this pass.

## Repeat in a disposable local build

Use an isolated copy of the full project with local content and the current Cleric files. Set a fresh absolute user directory and log for each run. Keep one editor or cook at a time. These development checks change temporary encounter state.

```bash
./Scripts/mac.sh build
./Scripts/mac.sh package
export PRISTON_TOUR_SIZE=1920x1080
./Scripts/mac.sh tour -ValeWalk -ValeReel -ValeSeed=44 -DenChecks -NoSound -RenderOffScreen -UseFixedTimeStep -FPS=30
./Scripts/mac.sh tour -ValeWalk -ValeReel -ValeSeed=44 -ThreatChecks -NoSound -RenderOffScreen
```

The second suite exercises 30, 60 and 120 Hz, a long frame and a varying sequence inside the packaged game. Run the standard town, Vale, road, monster, Bell Thief, Starfall, audio and Cleric tours as well. Keep normal combat and unpaid practice results separate.

- For rehearsal use `-ValeWalk -ValeReel -ValeSeed=44 -ThreatFilm -UseFixedTimeStep -FPS=30`. The default repeats stand, evade and early return for all ten. `-Each` selects a single evasion per creature. Add `-AsCleric` for Veil Step and Hush or `-ThreatGroups` for groups. The combination exercises repeated Divine Rays. `-Trio` limits individual practice to the opening three. Replace 30 with 60 to double the capture rate. The files are Threats.bgra and Threats.pcm in the test user directory, with stereo signed 16-bit sound at 24 kHz. Keep adequate disk space for full-resolution frames.
- For the close responses use `-RosterReel -DenClose` with the standard Vale reel arguments. The 229 cm setup applies only to the four hybrids. Use the normal seed 5 Knave reel to validate both hand contacts and seated landings.
- For an uncapped High sample set `PRISTON_TOUR_SIZE=2560x1440` and run `./Scripts/mac.sh tour -ValeWalk -ValeReel -ValeSeed=44 -ThreatPerf -GraphicsPreset=High -MarketHour=11`. Repeat with `-BellPlain` for the Cleric visual control. Keep sound on and fixed steps off. The first ten seconds warm the scene. The following minute logs whole frame, game thread, render thread and GPU milliseconds. Check the reported viewport and running processes before comparing runs.
