# Working on Sunwell Market

## Toolchain

Use the Epic Games Launcher build of UE 5.9. Launch Xcode once to finish setup. In a shell, select full Xcode for this session and confirm the Metal compiler is available.

```sh
export DEVELOPER_DIR=/Applications/Xcode.app/Contents/Developer
xcodebuild -checkFirstLaunchStatus
xcrun metal --version
```

If the compiler is missing, use `xcodebuild -downloadComponent MetalToolchain`. Install Git LFS before cloning. The build script defaults to the Launcher installation in `/Users/Shared/Epic Games/UE_5.9`. Commands below run from the project root.

## Edit the town

1. Run `./Scripts/mac.sh build` with the editor closed, then `./Scripts/mac.sh editor`.
2. Open MarketSquare. The editor script starts the local MCP listener. Verify the connection with a read-only current-level query. The expected response is `/Game/Maps/MarketSquare`.
3. Use BP_Mira for the original guide look and interaction radius. Edit spoken greetings in SunwellCast.cpp. BP_Traveler supplies the player paint material. BP_Sunwell holds the town seed, wood and water colors, and ambient volume. Start a fresh play session after editing these defaults.
4. Save, check the changed files and commit the source and affected assets together. Avoid concurrent edits to a Blueprint or map.

MarketSquare.cpp assembles the town, lighting groups and collision. MarketStreets.cpp lays out the blocks and street furniture. MarketArchitecture.cpp places the Blender houses, fits the illuminated panes and trade signs, and builds the walls and towers. MarketQuays.cpp builds the canal, walkable bridges and pottery interior. The pottery roof is attached to the shop sign. Both hide when the local player approaches the doorway and return when the player leaves. Each building has a separate mesh for visibility culling. Facets.h projects centimetre-scale coordinates onto weathered surfaces. TownFigure.cpp animates the temporary cast. MarketPlay.cpp handles local Enhanced Input, navigation and interaction requests. MarketHUD.cpp draws the prompts and dialogue. The guide's range check belongs to the character. A future networked version will need server validation, replication and client testing.

The two levels, ten static meshes, eleven materials, fifteen textures, eighteen voice clips and four Blueprints use Git LFS when versioned. A source-only checkout generates the town and vale on first build. Voice clips are separate and can be regenerated as described below. Keep the resulting files while working on the town. The helper `./Scripts/mac.sh generate` is for rebuilding the initial asset setup in a recovery branch. It can change defaults and resave the level. Preserve work first and check for `PRISTON_MARKET_SAVED` in the editor log. Use Git to recover exact versions of edited assets.

### Windbell Vale

The [first hunting map](WINDBELL_VALE.md) uses the Sunwell game mode and a separate `/Game/Maps/WindbellVale` level. `WindbellLandscape.cpp` builds terrain and crossings. `Windbell.cpp` places encounters and runs the local hunt. `UWindbellHunt` keeps the bag and XP in the game instance across level travel. The calendar save remains separate. Only the editor scripts create the level and its material. With the editor closed and the editor target built, `./Scripts/mac.sh vale` creates missing assets in a source-only checkout and leaves existing assets intact.

After packaging, run the normal town tour and `./Scripts/mac.sh tour -RenderOffScreen -NoSound -ValeWalk -ValeRoad`. Compare the connected areas in the logs. The field tour checks the two travel buttons, Pear Rows, all den paths and crossings, the 20-map progression, a solo hunt, a harvest, the field guide, three fires, a group attack, escape and the trip back. Add `-ValeSeed=5` to exercise a four-monster attack. For the sound test replace `-NoSound` with `-DeterministicAudio -SoundCheck`. See [capture commands and acceptance criteria](WINDBELL_VALE.md#level-and-verification).

Use the [local monster setup](WINDBELL_VALE.md#local-monster-art) to populate the nine new species. Add `-RosterReel` to the command below for a portrait and solo battle with each one. It writes `WindbellCast.bgra` and `WindbellCast.pcm`.

For a repeatable close view of the Mage, start the packaged tour with the following options.

```sh
PRISTON_TOUR_SIZE=1920x1080 ./Scripts/mac.sh tour -RenderOffScreen -NoSound -ValeWalk -ValeReel -ValeSeed=44 -MarketHour=11 -UseFixedTimeStep -FPS=30
```

`MageReel.cpp` records a Clover Knave hunt and the Thornshot, Brook Seer and Scale Warden clearings at 30 fps. Seed 44 rolls groups of three, four and five. The test positions the player and restores health between encounters, then uses the usual navigation, targeting, damage and reward code. It checks that every group member attacked. The first shot hides the HUD. The development build writes `MageHunt.bgra` and `MageHunt.pcm` in the game’s Saved directory. Allow 7 GB at 1080p. The sound file is signed 16-bit little-endian stereo at 24 kHz, generated from the game events on the same frame clock. The offscreen pass needs no audio device. Encode both files together with the same viewport size and frame rate.

For the five-opponent test, add `-FoxReel` to the `-ValeReel` command above. This produces `Starfall.bgra` and `Starfall.pcm`. The test starts a fresh level-one Mage, checks a cast out of range, uses Q and the HUD button, and tries to recast during cooldown. It verifies five first-wave hits, one reward per defeat and the final XP balance. Add `-BasicOnly` to record a seven-second control with the same seed and starting health in `FoxBasic.bgra` and `FoxBasic.pcm`. No special input runs during normal play.

To try the recorded fight manually on this Mac, open `Builds/Mac/Windbell/Starfall/Five Foxes.command`. Its adjacent development build retains the Fern Fox roster used for this playtest. The same flags on another build select the species that build assigns to the southern clearing.

```sh
open -n "$PWD/Builds/Mac/Windbell/Starfall/Priston.app" --args -PristonTour -ValeWalk -ValeReel -FoxReel -FoxPractice -ValeSeed=44 -MarketHour=11
```

The practice route hands control back just outside the clearing. Click a fox, let the pack surround the Mage and press **Q** when ready. The automated entry check uses `./Scripts/mac.sh screenshots -RenderOffScreen -NoSound -ValeWalk -ValeReel -FoxReel -FoxPractice -ValeSeed=44 -MarketHour=11`. It checks the safe start, captures the view and exits.

### Blender buildings and vegetation

See [Sunwell environment](SUNWELL_ART.md) for the editable masters, close mesh export, scoped reimports, packed masks, lot and approach surveys, and per-route timing. Work in a separate scratch copy for authoring. The general regeneration commands below can overwrite scratch artwork and rebuild several packages.

Run `./Scripts/mac.sh model` to regenerate the working files in `Saved/Blender`. Copy any manual edits elsewhere first. The generator overwrites the editable full-detail `.blend` files, FBX exports and textures. Authoring dimensions use centimetres. Blender stores metres, with FBX conversion on export.

- `Scripts/sun_gate.py` and `Scripts/cathedral.py` create Sun Gate (13.12 m wide, 12.35 m high) and the Cathedral of the Tides (19.16 m wide, 21.82 m high). Both are exterior landmarks.
- `Scripts/craft_models.py` creates Guildhall, Weaver, Malthouse, CountingHouse, Dyers, KilnRoof, SunBell and FishingSkiff. Each has a full mesh and two simpler versions named `_LOD1` and `_LOD2`. The middle distance uses one face per tile. The far roof uses continuous slopes. Keep the window recesses aligned with the panes in `FMarketBuilder::House` so the evening lights stay behind the leadwork. Check the dormers and side windows too.
- `Scripts/blender_parts.py` handles shared geometry and export. The craft models project their UVs along each face's longest edge into four padded regions for oak, limestone, plaster and tile.
- `Scripts/craft_maps.py` creates four linear TGA maps. The 2048 × 2048 `T_CraftDetail` stores tangent normal X and Y in red and green, colour variation in blue and roughness in alpha. `M_Craft` combines the texture with vertex colour. The 1024 × 1024 `T_LeafSpray` uses an alpha mask for a twig with leaves. `MarketStreets.cpp` grows the trunk and branches from a seed and arranges the leaf clusters around their tips. `M_Leaves` draws both sides.

To rebuild the eight craft models in an existing checkout, checkpoint any local art edits, close Unreal and run `./Scripts/mac.sh build` followed by `./Scripts/mac.sh smooth`. The second command exports three levels per model into `Saved/Lane/Models`, imports the weighted normals and vertex colours, updates the existing static mesh assets in place and refreshes six shared materials. It keeps the level and Blueprint intact. The packaged game uses the cooked assets and has no Blender dependency.

BP_Sunwell references the models and materials. The first import embeds each model's distance levels in a single static mesh. To apply later changes, reimport the affected mesh, its two lower levels where applicable and any changed textures in Unreal. Check vertex colours, normals, scale and roof coverage at all distances. Collision uses separate shapes in C++ so individual tiles and timbers stay out of the navigation mesh.

A 0.1.8 Git LFS checkout includes the open Sun Gate mesh, revised cathedral, navigation bounds and materials. For a previously generated source-only town, back up custom art and the level, close the editor, then regenerate the gate and cathedral with `./Scripts/mac.sh model`. Reimport `Saved/Blender/SM_Cathedral.fbx` and `Saved/Blender/SM_SunGate.fbx` in the editor, preserving vertex colours, save and close it. Run `./Scripts/mac.sh weather` to update the material graphs, BP_Sunwell and navigation bounds. Older cathedral and gate meshes include fixed cloth. Older gate meshes also have a solid centre. A new source-only build generates all of these changes automatically.

## Streets and weather

`MarketRoutes.h` holds the street plan in centimetres. The signed distance to the edge is negative on the road. Use this function for the edge stones, lamp placement and clearance tests. Keep the towpaths and the ends of the bridge decks free. `MarketHills.cpp` samples a continuous ring of ridges beyond the walls, with snow by height and slope.

### Lake Sunwell

The fountain, river and lake share `M_River` and the original `T_Current` wave texture. The lake mask rises smoothly from zero at Y = 6700 cm to one at 7140 cm, spanning the mouth at 6900 cm. It controls the depth tint, reflected sky, swell and highlights. Keep the river and fountain at the zero end of that blend. To refresh just this material from `Scripts/weather_art.py`, checkpoint edits, close the editor and run `./Scripts/mac.sh water`.

`MarketLake.cpp` defines the inland boundary and shoreline in eight adjacent plots plus the civic peninsula. The two central plots extend the existing market paving and leave an eight-metre channel. Keep the pier deck flush at Z = 0 and the rail openings aligned with the dock. The water plane at Z = −168 cm has no navigation. The outer wall follows the exposed plot edges. Update `resize_navigation` in `Scripts/build_market.py` before expanding beyond the current 390 × 330 m navigation volume.

The new houses use variations in storeys, roof pitch, façade colour, shutters and window bays. Their glazed panes share the market lighting groups. The cathedral cloth anchors sit at (4068, ±658, 2223) cm. The spire flags, bank standard, market bunting and bridge standards share a 45 Hz mesh update. Sun Gate has bare stone towers with short gilded tips and no flags. UV0 between U = 2 and U = 3 identifies the blossom clusters on terminal shoots. Spring weight controls the petal radius. Rain and snow recycle a 120 m field around the camera, outside the visible fade.

### Civic Square

The peninsula adds 57 × 62.5 metres of land west of the central pier. Its three exposed sides join the lake wall. Keep the bank avenue at X = −3100 cm clear of benches and lights. `CivicSquare.h` stores stable component tags, building footprints, names and approach points. The controller resolves clicks on a building or its steps to the same entrance used in route tests. The bank has an explorable interior. The assembly, registry and treasury are exterior landmarks. Future services can use the tags independently of the mesh, with permissions and account state on the server.

`MarketCivic.cpp` builds the stone courses, columned entrances, roofs, windows and lettering in the existing town material. The bank’s main lighting belongs to the lantern group. The roof flag shares the cathedral’s cloth update and ambient lighting. Keep the façade lights below the roofline so the flag stays in balance with the other standards after dark.

House flue locations match the first pair of chimney pots in `Scripts/craft_models.py`. Changing the Blender heights, pitches or pot locations requires updating `House` in `MarketArchitecture.cpp`. The registry and bank register their own outlets. The town batches 18 translucent quads per flue into one non-colliding mesh. In M_Spray, U from 2 to 3 identifies smoke, separate from the fountain’s U range. Inspect two Smoke frames and the fountain when changing the material.

### Priston University

The additional plot extends the inland edge of the east bank to Y = −15000 cm. `MarketUniversity.cpp` builds the reading court in the local coordinates of `CivicSquare::University`. Its `Priston.University` collision tag and the HUD link share a destination at (14100, −12635, 0) cm. Keep the approaches to both desks open. The gallery books and the folios are scenery for future skill training.

### Sun Gate and surface consistency

Use `FMarketBuilder::Cobblestones` for paved streets and bridges. It cuts 34 cm courses with irregular lengths and clipped edges, projects UVs in centimetres and uses the same weather material across the map. The stone and grout are visual. Flat walkable solids carry collision. The forest, planted yards, shop floor and pier boards keep their own surfaces. `FMarketBuilder::LakesideHouse` projects the four craft atlas quadrants with the same padding and density as the Blender generator. Preserve the staggered tile edges and check the roof against a nearby timber house in rain and clear light.

The gate is centred at X = −5550 cm. Its two moving collision boxes follow the door pivots. They block the pawn while closed and stay out of Recast so the controller can plan through the doorway. Within the approach lane, the doors open away from the player at 628 cm and close beyond 702 cm. Clicking a door requests a point 758 cm beyond the threshold. Crossing on foot uses the same proximity behaviour. This is local single-player logic. Future multiplayer work needs to account for every occupant before closing the gate.

Keep both sides of the gate sockets embedded in the tower drums. The inner wall ends at round towers 49.6 m apart. `MarketRoutes::WallEnd` sets the offset of each tower from the entrance. Keep the bypasses clear on both sides. `MarketRoutes::CrossStreets` sets the centres of five unobstructed streets. The court fire has a separate material for the coal bed. Only the coals retain a faint glow in clear daylight.

### Shared calendar

`UPristonClimate` is a GameInstance subsystem. It advances once before actors tick in the active, unpaused game world. It holds one `UPristonCalendar` for the play session. Sunwell supplies the initial hour, day length and automatic weather option when it is the first map. Maps without a market actor use the same default 60-minute day. The first visit begins at 15:00 on spring day 1. Two calendar days make a season. Each natural change blends over an in-game hour. The F preview blends over three real seconds.

In standalone play the local save slot `PristonSeasons1` records the calendar, seasonal blend, precipitation, snowpack, wetness, random stream and remaining forecast every minute and on normal shutdown. Play time stops between visits. Editor sessions, automated tours and command-line weather overrides leave this save alone. Multiplayer will need one authority for the clock and forecast.

For new maps, get **Priston Climate** from the Game Instance, then use **Get Calendar**. Read its date, hour, solar altitude, wind and precipitation values. Bind **Apply to Material** to each shared dynamic material instance on the map, passing the sky flag for the sky dome. Place the local lights and precipitation geometry to match the map and set the shelter parameter for covered areas. Map-specific presentation lives in the level. Never create a separate clock or advance time from a level actor.

- A forecast draws 5–12 game hours of fair weather, extended by 32% in summer. Precipitation lasts 36–78 game minutes, plus a gradual fade. Clouds build over the preceding 22 game minutes. Winter produces snow and the other three seasons produce rain. The R preview changes the local weather immediately with a short fade. The next interval is random.
- `UPristonCalendar::Advance` integrates snowfall in game minutes. A winter base of 0.48 leaves room for 0.52 of fresh powder. Full snowfall adds that amount in 36 game minutes and clear winter weather removes it in 156 game minutes. At the default 60-minute day these are 90 and 390 seconds of play. R only accelerates the falling flakes and clouds. F still previews a change of season in three seconds.
- `FreshSnow()` and the paving material both use a smooth curve from 0.48 to 0.91. The surface reaches full visual coverage in about 74 seconds during continuous heavy snow. The last 0.09 of snowpack extends the time at full coverage into the melt. Keep the thresholds in sync. `FMarketBuilder::Drift` builds a single visual mesh for the banks. It scales vertically with the fresh layer and stays out of navigation. With the editor closed, `./Scripts/mac.sh cobbles` rebuilds just M_Cobbles from `Scripts/weather_art.py`.
- `MarketWeather.cpp` shares material instances between meshes. The RGB channels in `Weather` are rain, wetness and wind. `WinterState` carries snowfall, snowpack and cloud cover. `Season` carries the spring, autumn and winter weights, with the balance representing summer. `LightState` holds daylight, twilight and solar altitude. GPU motion drives the flakes, rain, canal and leaves. The streams, rings, clock hands and cloth update at 45 Hz.
- `T_Current` stores slope in RG, refracted light patterns in B and the cloud field in A. The cloud field breaks up snow cover on roof slopes. `T_Sett` stores cobble relief in RG, value in B and the pooled water mask in A. Both use 1024 × 1024 linear samples.
- Save manual graph work before running `./Scripts/mac.sh seasons` with the editor closed. The command rebuilds nine generated materials including M_Sunwell. The larger `weather` upgrade also refreshes the town and navigation. Reimport textures separately after editing their generators.
- BP_Sunwell exposes **Automatic Showers** and **Rain Volume**. The latter defaults to 0.54. The pottery cutaway suppresses precipitation in the shop and reduces rain to 30% of its outdoor level. Snowfall has no rain track. The ambient sound softens in winter.

## Lighting

The sky light captures the clear atmosphere once, before the visible cloud dome appears. Keep that dome out of reflection captures so the sky light can reach shaded walls in the packaged build. The editor viewport shows the daytime layout. Start play to run the clock. BP_Sunwell exposes **Starting Hour** and **Cycle Minutes** under Town → Lighting. The defaults start a new calendar at 15:00 and advance one game hour per 150 seconds of play. The development build maps **N** to a three-second advance to the next preview time, including across midnight.

`MarketLighting.cpp` drives the existing movable sun, a second directional light for the moon and the tint of the cached skylight. The directional lights cast shadows. Local lights have short ranges and no shadow maps. One warm light stays on inside the shop during daylight. The height fog starts beyond the immediate play area and takes its colour from the time of day. Torch flames share one dynamic section updated at 30 Hz while lit. Each light has its own phase. Passing showers also bring up the street lights at reduced intensity. The original vertex colors in `M_Sunwell` feed the base color and multiply the **Radiance** parameter for emissive sections. The brightness values assume the project's fixed exposure.

`PristonTwilight.h` follows solar altitude. It evaluates five smooth curves for the streets, fires and three groups of windows. The clock runs at the natural rate during play. The same curves have a maximum change of 0.84 per second during fast previews. Loading a game starts immediately at the saved time’s brightness. The torches and bonfire share a fade for point lights, flame height, spark travel and glow. Only the sheltered pottery light retains 35% power in clear daylight.

The helper `./Scripts/mac.sh lighting` only upgrades the original material graph.

## Sunwell interiors, shore and sound

Use `./Scripts/mac.sh refine` with the editor closed to upgrade an existing 0.1.10 source-generated town after backing up custom work. It runs the editor build, regenerates just the inn and skiff Blender sources, imports missing meshes with two additional detail levels, and updates M_Sunwell, M_Cobbles, M_Craft, M_Leaves and BP_Sunwell. The map stays intact. For later geometry edits, reimport all three levels of an existing mesh in the editor. A full 0.1.11 LFS checkout already has these changes.

- `MarketPlaces.h` defines local doors and three disconnected walkable floors within the existing navigation bounds. `MarketInteriors.cpp` creates the rooms during play. Only the active room renders. Keep street and interior polygons separate. Route to a landing, check the player's distance on entry, cancel movement, and preserve the outdoor camera. The tavern hearth uses the same moving flame geometry as the town torches. These are local exploration spaces with no account, currency or training state.
- `MarketShore.h` supplies bank extents to construction, ambient sound and trout placement. Keep the jetty and headland clearances aligned with the boats. `MarketFish.cpp` places jumps only near a player at the lake. A one-second arc uses gravity of 980 cm/s². The stream gets its splash event just before landing to allow for buffered audio. A separate random stream keeps this independent of the forecast.
- `MarketMeadow.cpp` batches grass blades, reeds, flowers and snow caps. In M_Leaves the U coordinates 4, 6 and 8 select grass, petals and lamp caps. V represents the inverse bend weight on blades and the lift in centimetres on caps. Keep the roots fixed and exclude all these sections from navigation. M_Cobbles combines the existing T_Sett channels at different scales for pasture, damp soil and stone.
- `MarketSound.cpp` sends scene parameters and game events to the [world and menu renderers](AUDIO.md). Unreal pulls their stereo PCM from `UPristonStream`. The game thread samples the player position and camera yaw. `SunwellSound.cpp` smooths gains per sample and schedules original sounds at 24 kHz. The river follows its centreline, the lake follows the nearest shore and the fountain and fire court use point sources. The pottery shop and the three rooms reduce the outdoor mix. Wind, season, cloud and solar altitude shape the wildlife and background. The church bell rings on the hour from 07:00 to 21:00, with a cooldown for time previews.

### Alpine materials and woodland

The tracked materials are ready to use. To rebuild their graphs, checkpoint local edits and close the editor. Run `./Scripts/mac.sh build` then `./Scripts/mac.sh alpine`. This updates M_Sunwell, M_Craft, M_Cobbles, M_Leaves, M_River and M_Sky without saving the map or Blueprints. The command imports missing Alpine textures. For changes to existing source textures, rerun the Blender script and reimport the two TGAs before rebuilding graphs.

```sh
/Applications/Blender.app/Contents/MacOS/Blender --background --factory-startup --disable-autoexec \
  --python-exit-code 1 --python "$PWD/Scripts/alpine_maps.py" -- "$PWD/Saved/Blender"
```

T_Limewash stores the relief slope in red and green, brightness in blue and decay in alpha. T_SilverFir contains two crossed-tree profiles. Its four channels store light, needle colour weighting, density and coverage. M_Leaves reserves the U range 10–11 for distant firs. `MarketHills.cpp` batches those trees by angle and keeps them outside the walkable area. For the opaque procedural surfaces in M_Sunwell, vertex alpha selects timber (0.25), mountain (0.5), iron (0.75) or ordinary paint (1). Keep the surface tags constant across a face.

### Graphics presets

`PristonGraphics` applies the scene render percentage together with Unreal's shadow, reflection, post-processing and effects quality groups. Keep UI hit testing at viewport resolution. Opening the menu stops the current trip. A click outside dismisses the menu and consumes that click. Press G again or Escape to close by keyboard.

The controller stores the selected name under the game's local `Saved/Settings/Graphics.txt`. Missing or unrecognised values select High. An unsuccessful save leaves the setting active for the current session and shows a warning in the panel. Play in Editor restores the editor's quality levels at the end of play.

Automated tours start on High unless passed `-GraphicsPreset=Low` or `-GraphicsPreset=Medium`. The graphics walk selects each row, checks Unreal's live settings and reads the choice back from `Saved/Tests/Graphics.txt`. It exercises Escape, G and clicking away, including a check for accidental player movement.

### Steering, Sun Mill and Starwater Court

The controller records the pixel and world hit at button down so a moving camera cannot change a click while Enhanced Input dispatches it. A ground press takes the normal route immediately. After 220 ms the controller projects the pointer onto navigation and checks the direct route every frame. A blocked line falls back to a full route search at most every 50 ms. A brief trace miss has a 60 ms grace period. Moving over a control clears the route immediately. Releasing a held press starts braking on that input event. Only ground presses can start steering.

Run `python3 Scripts/compass_cursor.py` to regenerate the two 64-pixel cursors. The PNGs are staged loose for the native loader. Keep the tip at (2,2) in a 32-point image. The game uses the HUD fallback if native registration fails. Automated screenshots draw the simulated pointer on the canvas because hardware cursors do not appear in a viewport capture. The cursor tip and button tests share canvas coordinates while traces use viewport pixels. Keep both gameplay cameras unconstrained.

The camera eases toward a zoom target. The boom retracts immediately when blocked and eases out along the current trace after the obstruction clears. Camera lag is limited to 28 cm. Mouse drag deltas are conserved across frames, including the brief tail after release.

`MarketRoutes::MillBridge` marks the upper crossing. Its crown function drives the individual stones and the sloped collision slabs in `MarketMill.cpp`. Keep both Sun Mill parapets free of lamps. The lanterns on the wheel hoist belong to the mill. The other five bridges each have one lamp per bank on opposite corners. The tour checks each crossing for misplaced or unexpected fixtures even in daylight. The hoist sits above the towpath. The only rotating part is a single mesh at its hub.

`MarketPortal::QuayEnd` extends the eastern bank for the court, which shares the shoreline calculations used for lake sound and trout. The resident, floor click, ambient chord and camera use the same portal origin. Eight transient materials animate the compass letters using the visitor’s foot position.

### Starwater and the city theme

With the editor closed, use `./Scripts/mac.sh portal` to regenerate only M_Starwater and its BP_Sunwell reference in an existing 0.1.11 town. The normal build uses the tracked assets. The seal is a two-sided disc with local UVs ranging from −1 to 1. Its custom material rotates the coordinates of T_Current and draws the compass, stars and water. All portals belong in the ground. Use the existing walkable floor and compare the clicked point with the circle in `MarketPortal.h`. Both the HUD and direct clicks target the centre. Do not add a vertical collision volume or automatic travel. The HUD route eases the camera towards the compass. A manual orbit cancels the adjustment.

The original D Dorian melody in `SunwellMusic.cpp` uses six pulses per bar and a quieter night arrangement. The score and its four delay lines advance in audio samples. Their random timing is separate from the weather. BP_Sunwell’s Music Volume defaults to 0.48 before the shared Ambience Volume gain. M mutes only the music bus for this visit. The hourly church bell has a separate bus. Its two strikes lower the target music gain to 37% for five seconds.

## Player Mage

`ATraveler` owns the same capsule, orbit camera and controls on both maps. `PlayerPicker.cpp` previews the actual pawn. Confirming stores the selected look in `UWaylightSession` and refreshes the portrait. The roster shares the existing inventory, abilities and progression. The default is the wand Cleric. The only playable Mage is CourtMage from the supplied Mage.glb. The local class preference uses the roster asset name and loads once per game instance. See [cross-launch tests](PLAYERS.md#remembered-class). `UMageMesh` changes only the visible skeleton and animation. Waylight and Starfall retain the cast layer. Ordinary attacks use their own poses, clock and sounds. The waystone or hand socket supplies the effect origin.

To rebuild the optional local class set, close the editor, build the project and use Blender 5.3 with the six filenames listed in [ASSETS.md](../ASSETS.md). Checkpoint and move any prior `Saved/Players` and `Content/Characters/Players` first. These commands run from the project root.

```sh
./Scripts/mac.sh build
./Scripts/mac.sh players "$HOME/Downloads"
./Scripts/mac.sh package
./Scripts/mac.sh screenshots -RenderOffScreen -NoSound -ClassWalk -MarketHour=15 -UseFixedTimeStep -FPS=30
./Scripts/mac.sh tour -RenderOffScreen -NoSound -ValeWalk -ValeRoad -ClassVale
```

To reproduce the revised player set from the six **original** rigged scenes and matching GLBs, use `./Scripts/mac.sh player-refresh "$HOME/Desktop/Priston-Mage"` in place of the `players` command above. The command requires fresh output directories. It reads the masters with scripts disabled, exports each character, reopens the resulting scenes, validates the action ranges and GLB structure, and renders the HUD portraits. The new scenes carry a version marker to prevent a second skinning pass. See [Player production](PLAYERS.md) for the timing contract, local import, tests and fallback checks.

Without the local class models, the optional resident wardrobe supplies the travelling Mage through `Scripts/mage.txt`. With neither set installed, the game builds a hooded Mage from the project's robe, mantle and orrery geometry.

Run `./Scripts/mac.sh screenshots -RenderOffScreen -NoSound -MageViews -MarketHour=15` on a local package. This checks the mesh, idle, walk, run and palm, then captures `Traveller`, `Satchel`, `Mage`, `MageCast` and the close player view `MageOrbit` before the regular tour. Add `-BaseCast` to this check to force the hooded Mage in a development build. Use `-MarketHour=22` to check the light on the hand. Repeat the Waylight and Vale walks after changing either trigger.

## Speaking residents

`SunwellCast.cpp` defines the cast and uses stable Unreal text keys for the role and each day, night or contextual line. Slot zero belongs to the existing map guide. Other actors spawn on entry. Keep the actor clear of navmesh bottlenecks. `ATownGuide` owns the range check and plays the matching idle on a compatible skeleton. The controller chooses a line when the player arrives, holds it through replays, uses a short camera blend and stops speech on exit. The original view remains available if all three camera angles are blocked. Character lighting uses channel 1.

The [resident workshop and schedules](RESIDENT_ROUTINES.md) cover Blender masters, the original fallback cast, offline recordings and the pear delivery. `ResidentWork.cpp` layers work, gait, gaze and speech on a fresh skeletal pose. The hand targets ease into a rest pose during conversation. `ResidentRoutine.cpp` follows the public navigation surface. Reserve an approach to a live actor with `Meet` and revalidate range, height and line of sight for actions. Keep the four traders at their posts. The stripped game target uses Engine bone and curve compression for all original clips. Use `python3 Scripts/check_residents.py --wav` to check them before cooking.

For a licensed local build, add Modular Fantasy NPC to the project through Fab. Keep its original directory `Content/Fantacy_NPC` local. `Scripts/sunwell_cast.txt` lists the maps, the shared idle animation and the resident presets. The helper passes those roots to the cooker only when the vendor folder exists. Keep preset numbers in sync with the cast. Test the portable fallback with `PRISTON_BASE_CAST=1 ./Scripts/mac.sh package`. Repackage normally afterwards to restore the detailed models. The editor can see any locally installed outfits independently of the last package.

### Waylight

The local game instance owns one UWaylightSession. It starts with twelve coins and no skill. The controller checks proximity and the resident’s service before a lesson or purchase. The spell samples a separate Recast path in 80 cm steps. Its HUD draws the visible section for up to a minute. A rejected route does not consume mana. The traveller can keep steering throughout.

Run `./Scripts/mac.sh screenshots -RenderOffScreen -DeterministicAudio -WaylightWalk -MarketHour=15` to walk to the university, learn, cancel, cast, try an empty cast, walk to Silvan, buy two draughts, check the potion capacity and full mana guards and cast towards Sun Gate. Run the day and night resident walks below to inspect the work gestures and replay the voices.

### The traveller’s HUD

See [the interface and test notes](INTERFACE.md) for normal entry, pause, accessibility, routing, test isolation and the development-only input checks. The HUD uses Canvas with the engine's runtime font metrics. `AtlasInput.cpp` intercepts modal keys and pointer presses before Enhanced Input so the menu works while paused. The title and maps allow Recast to finish the dynamic survey in the background. The paused world clock, movement and encounters stay frozen.

`MarketHUD.cpp` owns layout and pointer coordinates. `Astrolabe.cpp` reads the session’s vitals and inventory, captures a portrait once per pawn and registers action buttons. `TownChart.cpp` builds one transient map per outdoor HUD from the road plan and collision hulls. World +X is north and +Y is east. The chart uses centimetres. Update its water mask when reshaping a shore.

The imported texture ships with the project. To edit the artwork, install `resvg-py==0.5.0` in a Python virtual environment, then run `HUD_PYTHON=/path/to/venv/bin/python ./Scripts/mac.sh hud` with the editor closed. This regenerates the 2048 × 1024 texture from a 1024 × 512 layout. Keep the intermediate SVG and PNG under `Saved/Hud`.

After packaging, run `./Scripts/mac.sh screenshots -RenderOffScreen -DeterministicAudio -HudWalk -MarketHour=13`. Repeat with `PRISTON_TOUR_SIZE=1280x720`. Check the PASS dimensions and inspect MarketStart, MarketHudWide, MarketHudSkill and MarketHud. Run the Waylight and outfit walks for the merchant and lesson flows.

### Inventory and trade

`UWaylightSession` owns the purse, stacks, equipment, mana and stamina for this solo session. `TravellerInventory.cpp` enforces capacity and validates exchanges before spending. A build with the local field subsystem reads HP from that subsystem. The town-only build has no source of damage so a life potion stays in the bag at full health. The first equipment pass changes stats and the inventory display. It does not replace clothing on a character rig.

Run `./Scripts/mac.sh screenshots -RenderOffScreen -DeterministicAudio -OutfitWalk -MarketHour=15` to follow the shop links from the inventory, buy and equip all three pieces, cancel and confirm an upgrade, then check the quick slots, resale and capacity. Use `-WaylightWalk` to inspect Silvan's stock and the university lesson. To regenerate the nine item textures, close the editor and run `./Scripts/mac.sh icons` with Blender and Unreal installed. It renders into `Saved/Outfit/Icons` and imports only the trade textures. Ordinary builds use the checked-in assets.

### British speech

The game plays 37 imported SoundWaves under `/Game/Speech/en_GB`. No speech service is required at runtime. A missing clip leaves the subtitle available. British English is the first and only implemented language. For another locale, keep the `Sunwell` text namespace and stable keys, supply a translation catalogue and select a matching audio folder with British English fallback. Test long subtitles and button labels before enabling the locale.

The generated clips are in Git LFS. To regenerate them on a development machine, use Python 3.12 in a separate environment with `kokoro-onnx==0.6.1` and `soundfile==0.14.0`. Place `kokoro-v1.0.onnx` and `voices-v1.0.bin` from [the model release](https://github.com/thewh1teagle/kokoro-onnx/releases/tag/model-files-v1.0) in an untracked directory. Run `python Scripts/make_voices.py /path/to/model-directory` and audition the WAVs in `Saved/Voice/en_GB`. With the editor closed and the current editor target built, run `./Scripts/mac.sh voices` to import them. This replaces matching clips. Keep the existing UAssets until the new readings have passed review. To limit a revision to two residents, append `Anselm Silvan` to the generation command and run `PRISTON_VOICES="Anselm Silvan" ./Scripts/mac.sh voices`.

## Verify a change

```sh
git lfs fsck
./Scripts/mac.sh build
./Scripts/mac.sh package
./Scripts/mac.sh tour
./Scripts/mac.sh tour -MarketHour=22
./Scripts/mac.sh tour -MarketRain
./Scripts/mac.sh tour -MarketSnow
./Scripts/mac.sh tour -MarketSnow -MarketHour=22
./Scripts/mac.sh screenshots -MarketCycle -TownViews
./Scripts/mac.sh screenshots -SeasonCycle
./Scripts/mac.sh screenshots -LakeViews -LakeWalk
./Scripts/mac.sh screenshots -GateViews -GateWalk -MarketHour=22
./Scripts/mac.sh screenshots -CivicViews -BankWalk -MarketHour=22
./Scripts/mac.sh screenshots -CivicViews -MarketHour=15
./Scripts/mac.sh screenshots -RenderOffScreen -CollegeViews -CollegeWalk -MarketHour=15
./Scripts/mac.sh screenshots -RenderOffScreen -CollegeViews -MarketHour=22
./Scripts/mac.sh tour -ClimateTravel
./Scripts/mac.sh screenshots -RenderOffScreen -NoSound -DetailViews -MarketHour=13
./Scripts/mac.sh screenshots -RenderOffScreen -NoSound -DetailViews -MarketSnow
./Scripts/mac.sh screenshots -RenderOffScreen -NoSound -RoomWalk -MarketSnow
./Scripts/mac.sh screenshots -RenderOffScreen -NoSound -LakeWalk -FishWatch
./Scripts/mac.sh tour -RenderOffScreen -DeterministicAudio -SoundCheck
./Scripts/mac.sh screenshots -RenderOffScreen -NoSound -GraphicsWalk
./Scripts/mac.sh tour -RenderOffScreen -NoSound -PointerWalk -GraphicsPreset=Low
./Scripts/mac.sh tour -RenderOffScreen -NoSound -PointerWalk -GraphicsPreset=Medium
./Scripts/mac.sh tour -RenderOffScreen -NoSound -PointerWalk -GraphicsPreset=High
./Scripts/mac.sh screenshots -RenderOffScreen -NoSound -AlpineViews -MarketHour=9
./Scripts/mac.sh screenshots -RenderOffScreen -NoSound -LaneViews -MarketHour=9
./Scripts/mac.sh screenshots -RenderOffScreen -NoSound -LaneViews -MarketHour=21 -RoomWalk
./Scripts/mac.sh screenshots -RenderOffScreen -NoSound -CourtViews
./Scripts/mac.sh tour -RenderOffScreen -NoSound -MillWalk
./Scripts/mac.sh screenshots -RenderOffScreen -NoSound -RiverViews -MarketHour=13
./Scripts/mac.sh screenshots -RenderOffScreen -NoSound -RiverViews -MarketHour=22 -MillWalk
PRISTON_TOUR_SIZE=1728x1117 ./Scripts/mac.sh screenshots -RenderOffScreen -NoSound -PointerWalk
./Scripts/mac.sh screenshots -RenderOffScreen -DeterministicAudio -ResidentsWalk -MarketHour=11
./Scripts/mac.sh screenshots -RenderOffScreen -DeterministicAudio -ResidentsWalk -MarketHour=21
./Scripts/mac.sh screenshots -RenderOffScreen -NoSound -PortalWalk -MarketHour=11
./Scripts/mac.sh screenshots -RenderOffScreen -NoSound -PortalWalk -MarketHour=22
```

Use `-RiverViews` to compare the mill deck, its landing, the towpath, two other crossings, the river mouth, the open lake and the harbour. Add `-MillWalk` to test the route in both directions after the camera pass.

Use `-LaneViews` for fixed views of the inn lane, nearby workshops, fountain, bridge and Mage. Compare `Carving`, `Casks`, `Coping` and `Satchel` at the same hour between builds. The normal tour checks that the compact and wider bevels keep their bounds, unit normals and outward-facing triangles. It also checks the craft models, their three distance levels and the materials on every instance.

Use `-MarketRain`, `-MarketSnow`, `-MarketHour=22` or `-MarketSeason=Autumn` for isolated tours. Use `-ClimateSeed=4292` in a normal development run to reproduce a forecast without using the local save.

`-SeasonCycle` checks the real F, R and N inputs, intermediate season blending, the start, midpoint and peak of a flurry, snow after dark, gradual settling and wet thaw. The tour skips long waits by running the same calendar in one-second steps between captures. It also repeats two interrupted showers at 1 and 60 updates per second. A separate in-memory test advances 28,801 one-second steps, checking daily rollovers, precipitation spacing, seasonal weather and a save/load midway through the first summer transition. These tests run independently of the player save.

The separate `-ClimateTravel` tour requests a winter shower and reloads the market. It checks that the same calendar survives the world change, snowfall builds and the clock continues once. Run this test on its own with the standard starting conditions.

The lighting cycle samples a full clear day at one-second steps for each season. It also starts a live check at 15:00 and presses R twice to check the shower and its drying period. It then presses N four times, checks lamp states and torch flicker, and samples the wind. Seven captures cover the sequence. The optional TownViews pass adds the full set of inspection angles and clicks into and out of the pottery shop to check the sign and roof. Every tour checks the street posts against the road edges and verifies that each new model is placed, uses the craft material and contains all three detail levels. It also validates the scale of the two landmarks, tests a direct crossing on each bridge and checks paths to seven destinations. Use tours without screenshots for frame timings.

The tour sums horizontal triangle areas across Recast polygons connected to the starting position. The acceptance floor is 56,644 m², four times the full 119 × 119 m footprint of the original square. Route checks include both outer banks, the upper river and all five piers. `-LakeViews` isolates the ten lake and orchard camera positions, including two exposures of the cathedral flags. Use `-LakeWalk` separately from `-TownViews` to exercise the two HUD route clicks after the normal dialogue test. This extra journey is excluded from the market frame-time sample.

The package command stages a Development build, verifies the Apple Silicon slice, signature and game archives, and copies the signed bundle to Builds/Mac. The export command repeats the copy using the latest successful stage.

The tour requests a 2560 × 1440 window and VSync off. After at least four seconds of warmup and completion of runtime navigation, it supplies input events with a test cursor, checks a detour around the fountain, turns and zooms the camera, tests W and D while stationary, tilts and turns with A and S during a second route, approaches Mira and clicks Farewell. Look for `PristonTour PASS` in Saved/Logs/tour.log. Compare the mean and 95th percentile frame times with the 16.67 ms budget for 60 FPS. Run `./Scripts/mac.sh screenshots` separately for visual review. Screenshot readback can distort timing.

For a manual check, double-click the app with the editor closed, walk along building walls, rotate near a stall, try Shift and test the trackpad. Click the guide's label, orbit while approaching and close dialogue with Escape. Walk inside the shop, step back into the square and check that the roof returns. No account or server is required.

Use `-GateViews` to isolate the eight gate, court and surfacing angles. Run `-GateWalk` separately from the shop or lake walk. It clicks the closed gate from each side, checks that the doors clear the approach, crosses and waits for each closure. All tours check the wall joints, both end towers, the five cross streets and the court fire’s response to daylight. Inspect the materials on the former east edge, bridge, towpath, courtyard and outer roofs in the captures.

Use `-CivicViews` for eleven inspection angles. `-BankWalk` uses the HUD link to reach the bank, rotates the camera, clicks the assembly and checks both arrival points. Use one walking variant at a time. Every tour checks all four civic approaches and their collision tags.

Use `-CollegeViews` to inspect seven angles of the university, reading desks and shortened wall. `-CollegeWalk` clicks the university link after visiting Mira and checks the final distance to the steps. Every tour tests the paths to both desks and the steps.

Use `-DetailViews` to inspect the inn, fishing boat, reeds, grass, balconies, lanterns and rooftops. `-RoomWalk` places the player at the bank and university landings, then walks to the tavern from the market. It presses the HUD buttons, clicks the central aisle and checks the exit location, weather and camera. `-LakeWalk -FishWatch` takes the normal path to the pier and adds a controlled close-up of a trout jumping and landing before the return walk.

`-SoundCheck` validates source direction, seasonal gains, waveform peaks and RMS levels. It writes `SunwellMix.pcm` under the packaged app’s Saved directory. This is 64 seconds of signed 16-bit little-endian stereo at 24 kHz before the master volume. The eight-second sections are the fountain, river, lake with a splash, summer lake at night, winter lake at night, tavern, portal and market with the music off. Use `-DeterministicAudio` to exercise Unreal’s offline audio device and check that the procedural stream is consumed. With `-NoSound` only the generator is checked.

`-PointerWalk` holds a ground press, changes direction, crosses a HUD control, resumes and releases. The sweep counts distinct destinations over 330 ms and checks braking distance. The tour checks both sides of the Farewell button edge from the physical viewport size. It injects input in the controller and does not move the desktop mouse. `-MillWalk` follows the shortcut, then crosses the arch in both directions. `-CourtViews` captures the galleries, trees, cloth, bridge and wheel.

Use `-PortalWalk` alone or with `-SoundCheck`. It tests the HUD route, M key in both directions, landing distance, floor click and clear passage across the seal. Screenshot mode also captures the approach, the resting compass, the light sweep and two views of the active seal.

`-ResidentsWalk` begins after the normal Mira interaction. Each additional visit starts several metres from a resident, then uses a simulated mouse click on a label or an actor to walk into range, play and replay a reading and leave with Escape. It checks that residents resume their assignments after the visitor leaves. Pass `-RequireWardrobe` for ten optional presets plus the original Mira and Elsbet, or `-BaseCast` for twelve original rigs. Run this separately from other walking routes.

### Market performance

Since 0.1.8, the benchmark uses `-RenderOffScreen` to prevent window resizing from changing the viewport during a walk. This still uses Metal rendering and omits desktop presentation. Append the option to `tour` or `screenshots` for repeatable runs.

These samples used the packaged Apple Silicon Development app on an M5 Max. Each row represents a single walk with one game instance at a verified 2560 × 1440, with VSync and capture off. Frame times cover the route around the fountain and the approach to Mira. They exclude startup and the architectural inspection views.

| Version | Start | Mean frame | 95th percentile | Mean FPS |
| --- | --- | --- | --- | --- |
| 0.1.3 | 15:00 | 8.33 ms | 8.52 ms | 120.0 |
| 0.1.3 | 22:00 | 10.03 ms | 10.35 ms | 99.7 |
| 0.1.4 | 15:00 | 8.33 ms | 8.50 ms | 120.0 |
| 0.1.4 | 22:00 | 8.44 ms | 8.58 ms | 118.5 |
| 0.1.5 | 15:00 clear | 8.33 ms | 8.43 ms | 120.0 |
| 0.1.5 | 15:00 rain | 8.33 ms | 8.43 ms | 120.0 |
| 0.1.5 | 22:00 clear | 8.33 ms | 8.43 ms | 120.0 |
| 0.1.6 | 15:00 clear | 8.35 ms | 8.92 ms | 119.8 |
| 0.1.6 | 15:00 rain | 8.33 ms | 9.26 ms | 120.0 |
| 0.1.6 | 15:00 snow | 8.36 ms | 9.15 ms | 119.6 |
| 0.1.6 | 22:00 snow | 8.33 ms | 8.50 ms | 120.0 |
| 0.1.7 | 15:00 clear | 8.33 ms | 8.49 ms | 120.0 |
| 0.1.7 | 15:00 rain | 8.33 ms | 8.45 ms | 120.0 |
| 0.1.7 | 22:00 snow | 8.33 ms | 8.45 ms | 120.0 |
| 0.1.8 | 15:00 clear | 8.33 ms | 9.21 ms | 120.0 |
| 0.1.8 | 15:00 rain | 19.00 ms | 22.92 ms | 52.6 |
| 0.1.8 | 22:00 snow | 15.06 ms | 19.31 ms | 66.4 |
| 0.1.9 | 15:00 clear | 17.05 ms | 21.86 ms | 58.7 |
| 0.1.9 | 15:00 rain | 15.12 ms | 18.25 ms | 66.1 |
| 0.1.9 | 22:00 snow | 16.23 ms | 22.49 ms | 61.6 |
| 0.1.10 | 15:00 clear | 8.33 ms | 9.18 ms | 120.0 |
| 0.1.10 | 15:00 snow | 8.33 ms | 11.42 ms | 120.0 |
| 0.1.11 | 15:00 clear | 15.69 ms | 23.50 ms | 63.7 |
| 0.1.11 | 22:00 snow | 15.19 ms | 18.54 ms | 65.8 |
| 0.1.12 | 15:00 clear, sound disabled | 8.34 ms | 8.97 ms | 120.0 |
| 0.1.12 | 22:00 clear, offline mixer | 8.72 ms | 9.23 ms | 114.7 |
| 0.1.13 | 15:00 clear, sound disabled | 8.33 ms | 9.02 ms | 120.0 |
| 0.1.13 | 22:00 clear, offline mixer | 8.72 ms | 9.12 ms | 114.7 |
| 0.1.14 | 15:00 clear, sound disabled | 8.34 ms | 9.17 ms | 119.9 |
| 0.1.14 | 22:00 clear, offline mixer | 8.73 ms | 9.12 ms | 114.5 |
| 0.1.15 | 15:00 clear, Low, sound disabled | 22.08 ms | 30.54 ms | 45.3 |
| 0.1.15 | 15:00 clear, Medium, sound disabled | 24.77 ms | 32.61 ms | 40.4 |
| 0.1.15 | 15:00 clear, High, sound disabled | 32.69 ms | 45.34 ms | 30.6 |
| 0.1.16 | 15:00 clear, High, sound disabled | 27.00 ms | 33.81 ms | 37.0 |
| 0.1.16 | 22:00 clear, High, offline mixer | 27.63 ms | 32.79 ms | 36.2 |
| 0.1.17 | 15:00 clear, High, sound disabled | 9.46 ms | 10.96 ms | 105.8 |

All three 0.1.5 runs reached the same 120 FPS cadence, with 784 measured frames per run. The measurements show that these routes met the 16.67 ms budget at the 95th percentile. They do not measure performance with a crowd or the maximum rate the GPU can sustain. Repeat the tests for a populated square when multiplayer is available.

The separate 0.1.5 capture run checked 52 lamp and torch posts, all three bridge crossings and all five house designs at three levels of detail. The sampled torch intensity ranged from 69,800 to 79,682 around a nominal 75,200. Rain stopped before the pavement dried, and all 27 images were 2560 × 1440.

### Seasonal checks in 0.1.6

The packaged simulation with seed 4292 produced 19 weather events over eight game days. Precipitation was present for 2,200 seconds of rain and 745 seconds of snow, about 10.2% of the simulated play time. The loaded forecast matched the uninterrupted run through the next spring. Other seeds produce different intervals.

In 0.1.6 the rain layer used a gain of 0.54 outdoors, down from 1.22. The gain change alone is about −7.1 dB. An offline comparison of the 19-second procedural rain loops at full intensity with the default town seed gave about −9.4 dB RMS including the softer impacts. This measures the rain layer before mixing with other sounds.

The 0.1.6 map-travel tour reloaded MarketSquare during the change to winter. The same calendar continued from 15.027 to 15.053 decimal hours over the four seconds after travel, with full snowfall. The winter shop tour confirmed both roof states and a sheltered interior. All four timed walks met the 16.67 ms budget at the 95th percentile.

### Lake checks in 0.1.7

The packaged build measured 66,502 m² of connected navigation surface, 4.70 times the old 14,161 m² footprint. The lake itself contributes no area. The tour reached all five piers in path queries, checked the five bridge crossings and confirmed clearance for 216 street posts. The camera and Mira interaction checks passed in clear weather, rain and a snowy night.

The separate walking test clicked the route under the clock after speaking with Mira. The character reached the central pier in 20.8 seconds at the default running speed and returned to the market in 22.1 seconds. All thirteen waterfront test captures were 2560 × 1440. Two views from the same position show the cathedral cloth changing shape while both hoists remain on their poles.

The seasonal tour passed through all four seasons, full snowfall, darkness and thaw. The nine seasonal captures were 2560 × 1440. The independent calendar simulation matched after saving and loading midway through the year.

### Civic Square checks in 0.1.8

Eight packaged tours measured 68,888 m² of connected ground. They checked all four civic entrances, the five side arches, the bridges and the routes to all five piers. A night walk reached Priston National Bank in 28.8 seconds from Mira. Clicking the assembly took the player across the square in 4.3 seconds. In a separate rain test, the lake link reached the pier in 20.7 seconds and the return trip took 22.0 seconds.

The gate walk verified closed collision, clearance during opening and closure after walking through from either side. The tour counted 127 lamp posts, 55 torches, one court fire and 18 smoking chimneys. All 47 inspection captures from the lighting cycle, civic walks and night gate crossing measured 2560 × 1440. The frame times in the table come from separate walks with capture disabled.

In clear weather, the fire fade from 1% to 99% took 245 seconds in spring, 231 seconds in summer, 243 seconds in autumn, 220 seconds in winter. Each sunrise took the same time in reverse. The time preview passed through partial light levels at sunset and dawn and reached full output at night.

### University checks in 0.1.9

The packaged tour measured 72,127 m² of connected ground, 5.09 times the original town footprint. The route from Mira to the university took 52.8 seconds. The tour verified the paths to both desks, both ends of the wall and all five cross streets. The gate walk crossed in both directions and waited for the doors to close each time. The town had 127 lamp posts, 59 torches, one court fire and 18 smoking chimneys.

The clear walk averaged 58.7 FPS, below the 60 FPS target. Rain and night snow averaged over 60 FPS. All three runs exceeded the 16.67 ms frame budget at the 95th percentile. Use repeated walks under comparable system load before attributing differences to the weather.

### Snow and flag checks in 0.1.10

The seasonal tour measured a winter base of 0.480. Snow depth rose to 0.493 after four seconds of the shower, 0.736 after 46 seconds and 1.000 after 95 seconds. After pressing R again, the depth was 0.997 at four seconds, 0.741 at 196 seconds and back to 0.480 at 398 seconds. The switch to spring left the stones wet. These are normalised depth values. The test advances the clock between captures.

Two flurries separated by a pause passed the depth and rate checks with both one and 60 updates per second. The eight-day simulation retained the same forecast after loading and the travel test retained the winter calendar. The clear and snow timing runs each averaged 120 FPS. Treat the difference from the previous build as run-to-run variation until repeated under controlled load.

### Sunwell checks in 0.1.11

The signed arm64 Development package ran at 2560 × 1440. Both standalone timing samples used `-NoSound -RenderOffScreen`. Mean FPS exceeded 60 in each, but the 95th percentile exceeded 16.67 ms. These results describe two short walks through the market. The next profiling pass should measure frame pacing with normal audio and desktop presentation before adding crowds.

The nighttime snow tour entered and left all three rooms and restored the outdoor view. It walked from the market to the tavern in 7.4 seconds. The bank and university portions start at the outdoor steps. The connected outdoor navigation surface measured 72,127 m². All five skiffs and the inn were present with their three detail levels.

The seasonal run checked accumulation, settlement and thaw, including 0.997 cover just after the flakes stopped, 0.741 partway through settling and 0.480 at the winter base. The eight-day forecast matched across a save and reload. The map travel test now checks clock progress against elapsed game time while navigation loads. A 4.010-second sample advanced the calendar by the expected 0.026736 game hours.

The generator rendered six eight-second scenes. Both channels carried signal in each. The largest absolute sample was 18,270 out of 32,768 during the lake scene with a splash. The tour reached the pier in 20.7 seconds and walked back in 22.0 seconds. Unreal’s non-realtime mixer consumed 149.867 seconds of stereo audio during this test. Its audio clock runs independently of wall time. Listening through speakers and tuning the perceived balance remain playtest tasks.

### Starwater checks in 0.1.12

The signed arm64 package completed three portal walks at 2560 × 1440 in daylight, at night and during snowfall. Each walk reached the landing from the HUD, toggled the theme off and back on, checked the camera heading and collision, then walked away and clicked the seal to return. The approach and two close views showed the moving surface in each lighting condition.

The eight stereo scenes peaked at 12,098 out of 32,768 during the lake splash. In the isolated check, music measured 836.8 RMS before the chime, 269.2 while ducked and 0.0 after the mute fade. The bell alone measured 418.5 with music off. These are 16-bit sample levels before master gain. Both timing walks used offscreen Metal rendering. The offline mixer runs independently of wall time, so these measurements exclude desktop presentation and speaker playback.

### Resident checks in 0.1.13

The packaged 2560 × 1440 tours visited Mira and four other residents. The local outfits passed the day and night tours with the offline audio mixer. A separate package built with PRISTON_BASE_CAST=1 used the procedural models and passed the conversation route. All visits to the four new residents checked the selected line, voice playback, replay, dismissal and return to the street camera. After the visitor left, the four residents faced their work again. The ten original recordings run for 4.29–5.53 seconds apiece.

The ground portal route reached the centre, walked out of range and clicked back onto the seal in daylight, at night and during snowfall. Both timing samples used the detailed outfits with offscreen rendering and no screenshot capture. They measure the ordinary market route. The extended conversations and actual playback through a speaker are outside that sample.

The normal lake route still reaches the pier in 20.7 seconds and returns to the market in 22.0 seconds with Tobin beside the rail. The live editor also reported `/Game/Maps/MarketSquare` after the build.

### Sun Mill and Starwater Court in 0.1.14

The packaged character followed the mill shortcut, crossed the arch back to the west bank and returned to the mill yard. The tour measured 72,826.5 m² of connected navigation surface, checked six bridges and found all 194 posts clear of traffic. The lake walk took 20.7 seconds to the pier and 22.0 seconds back.

Simulated input passed at 2560 × 1440 and 3410 × 2130 in the arm64 package and at 1728 × 1117 in editor game mode. The tour tried both sides of the Farewell button edge, steered around a turn, paused over a button, resumed on the ground and stopped on release. An OS mouse and trackpad still need hands-on testing.

The day and night resident tours used the four detailed outfits, tested the voices and recorded each work pose and conversation. The timing samples above used offscreen Metal rendering with the same outfits. They exclude screenshot capture, desktop presentation and live speaker playback.

The compass returned to its resting state and lit again on re-entry during daylight, at night and in snow. The room walk entered the banking hall, library and inn and restored the street camera after each visit. The live editor reported `/Game/Maps/MarketSquare` after the rebuild.

### Alpine checks in 0.1.15

The Mac package registered the native pointer pair. During the 1440p sweep the navigation target changed on every sampled frame across Low (19), Medium (12) and High (14). The player moved 6.7, 3.8 and 4.6 cm respectively after release. A separate 30 FPS cap test at 1920 × 1080 included the click on Mira during orbit. The timing walk allows 380 ms of completed camera ticks for drag and zoom to settle.

The three preset runs were consecutive offscreen Metal walks. Each missed the 16.67 ms budget for 60 FPS. The Mac reported a low battery on a 30 W adapter. The same art ran much faster in earlier tests before the menu landed. Power and load were uncontrolled, so repeat these walks at a normal charge before estimating sustained performance. Injected input cannot measure hardware input latency or desktop presentation.

The packaged graphics walk passed at 2560 × 1440 in daylight and 3410 × 2130 at sunset. Both runs switched all three profiles, read back the saved test preferences and checked keyboard and mouse dismissal.

### Sunwell in colour in 0.1.16

The packaged lane and lake walks ran on High. The PNG files measured 2560 × 1440. The camera checks covered the inn doorway, cooper’s rack, curved fountain rim, quay, flags and both sides of the traveller. The evening walk also entered the bank, library and inn and returned to the street. The tour found 76 houses, three levels per craft model and all six bridge crossings.

The table records the final arm64 build. The same day and night tests before the small scarf and camera adjustment averaged 105.7 and 102.6 FPS. The Mac reported 5% charge and a 30 W adapter during the final tests. Neither power nor background load was controlled. The final tests missed the 16.67 ms target. Repeat on stable power before drawing conclusions about the cost of the new meshes.

### Upper River in 0.1.17

The packaged tour counted 113 lamp posts, 63 torches and one hearth. All six bridges passed the two-light check and path search. The night walk reached the mill and crossed the arch in both directions. The day and night river captures measured 2560 × 1440. The separate 15:00 run sampled 726 frames on High. Power conditions differed from the previous release, so the frame times do not isolate the effect of the lighting changes.
