# Priston asset terms

The [MIT license](LICENSE) covers original project code in Source and Scripts, build configuration and accompanying technical documentation. Code that generates meshes or audio is included.

`Scripts/hud_art.py` draws the original brass frames, enamel, gems, gauges and action symbols with vector paths and gradients. The imported asset is `Content/Trade/T_Astrolabe.uasset`. The HUD reuses Priston’s bottle illustrations. Unreal renders the traveller from the active pawn and draws the map from the town’s own layout. Neither image is saved as a project asset.

## Player interface · December 2026

The original Priston glyphs in `Source/Priston/AtlasCanvas.cpp` are editable line paths. The sun mark, door, bust, awning, signpost, warning, leaf, book, tick, map, pause, lock, box and settings marks use local coordinates scaled at draw time. Each of the ten named Windbell drops has a hand-drawn mark shared by its field-guide entry and the materials list. Sweetleaf and Silver rush each have their own plant silhouette. The welcome crest and light fall-off are defined in `AtlasMenus.cpp`. The title camera frames the existing Sunwell level. The two area charts use runtime survey data and actor positions. These drawings are part of this project's source and carry the same terms. They require no imported icon library, model generator or external artwork.

Type uses the Unreal Engine runtime medium font through its Slate font information. The packaged Mac build loads Roboto Regular and engine fallbacks. Fonts stay inside the engine distribution and retain their accompanying licences. No font files have been extracted or added. The traveller portraits, astrolabe, goods, cursor, voice and optional cast retain their existing terms below.

For this review, regenerating `Scripts/hud_art.py` with resvg-py 0.5.0 in an isolated folder reproduced the approved PNG byte for byte (SHA-256 `a4d56aeaaa72556a6019cb5968ff04807d2ec0fbe87ed4e66076d5f815cef160`). The existing cooked artwork was reused. No import or change to filtering, transparency or texture settings was required. See [interface notes](Docs/INTERFACE.md) and [development](Docs/DEVELOPMENT.md#the-travellers-hud).

## Windbell monsters

The user supplied the following static Tripo meshes and their textures. Each checksum identifies the original GLB. Meshes, UVs and base colour come from these files. All nine were unrigged and had no animation tracks.

| Monster | Original file | SHA-256 |
| --- | --- | --- |
| Orchard Guard | `goblin character 3d model.glb` | `ca1b4a81cca334427acfb8d6bc9ae35e31aa8e57afe19867a5abb7905c7417a1` |
| Thornshot | `fantasy goblin 3d model-2.glb` | `2af13bdd00ee5f9ca62e219a8b4d09ce6b6a7dec331f0dcb17617492e047c27c` |
| Briar Watch | `fantasy goblin 3d model.glb` | `13aa14e25da83ccb557b28d4605b8002f3f3723d3e6d5f4e1e47705f850296a9` |
| Bellscar Orc | `orc warrior 3d model.glb` | `6513b95bbc3eebb2bfe640b68d673d8777f9dfccd2a0f46c66d49649a8bb6a46` |
| Reed Hexer | `tribal mask creature 3d model.glb` | `81642f1dccc717fb20df681c7425c753a7165fc9d10b86d64ef724c0bfdb31b4` |
| Vale Wyrm | `dragon 3d model.glb` | `278b5c17bc12a7827852b908062e6a97e2afe429ac2e2031d1df1a913f092134` |
| Brook Seer | `lizard adventurer 3d model.glb` | `4043c59575ce3fb561b4fead613657b58a7c5cc7455fac43990bc6ce628e70a3` |
| Scale Warden | `fantasy dragon 3d model.glb` | `698efed56f3780690166b5f3a257434969024d49d555fb42ffd859f07e4dae4a` |
| Clover Knave | `goblin 3d model.glb` | `c5252c01ce249d8dd641efb5c38c2587ce9f6e983875aa44023584ddc10ee29e` |

`Scripts/vale_reduce.py` simplifies each mesh. `Scripts/vale_rig.py` adds the original skeleton, skin weights, animated poses and enamel wind rose. `Scripts/import_vale_monsters.py` builds the local Unreal materials and animation assets. The coloured spells, gold, hit effects and synthesised monster and reward cues were made for Priston. See the [local monster setup](Docs/WINDBELL_VALE.md#local-monster-art).

Redistribution terms for the supplied art have not been verified. The working files, imports in `Content/Vale/Monsters` and packages containing these models stay local.

### Clover Knave motion

The [refined Knave](Docs/WINDBELL_VALE.md#clover-knave-animation) uses the same supplied `goblin 3d model.glb`, local materials and Priston skeleton. Four animation-only takes came from [Adobe Mixamo](https://www.mixamo.com/) on 15 December 2026. The downloads used X Bot, FBX Binary, Without Skin, 30 fps, full length and no keyframe reduction. No character was uploaded.

| Local take | Use | SHA-256 |
|---|---|---|
| `Sneaking Forward.fbx` | Patrol upper body | `6aa93737a350f2ad0c231cb968e2b2cf041a69ed394fe4d357f7aadae6e6e39c` |
| `Zombie Attack.fbx` | Rake | `8e6b9cabaf29dc9aa728ca9ecb40a9316fc868c1a5a1055acc2618745a26e65a` |
| `Mutant Swiping.fbx` | Scoop | `7b06aa8e50113573f2fd09384299e668ff08fdfa20a386c58a2e5df81184799f` |
| `Falling Back Death.fbx` | Fall | `98971fa3f7766ec2f9bedad032d46e2be8e0094a65b4fe3752563f63d8cf3622` |

`Scripts/clover_knave.py` adjusts the sleeve weights and blends retimed joint directions with poses authored for the Knave. Foot placement, turns, jumps, contact poses, settling, idle, guard and stagger were made for Priston. The sound cues are synthesised in game. Keep the source takes, Blender file, exports, `Content/Vale/Knave` and review build local.

## Bell Thief in Windbell Vale

The local Bell Thief is an adaptation of the user-supplied Tripo export `fantasy goblin.glb` (SHA-256 `b9341269e80881a97bdfe0485d01e3bd6c039ca587cb593d6be3456409f2b471`). Its base mesh, UVs, colour texture, skin weights and 65-joint rig come from that file. The bell, binding, pear blossoms, extra swinging joint and five motions are original Priston additions in `Scripts/bell_thief.py`. The source model supplied no animation clips.

`Scripts/import_bell_thief.py` creates the two Unreal materials with a daylight response. `PristonFoley.cpp` synthesizes the belt bell with two strikes and three partials per strike. The review turntable uses a separate original Blender display stand. The orchard footage comes from the packaged game.

The original GLB and adapted art stay local. The Tripo export's redistribution terms have not been established. The working files in `Saved/Goblin` and the Unreal imports in `Content/Vale/BellThief` are excluded from Git. Packages built with the local art include it. For a build without that art, leave the BellThief folder out before cooking. See [the Windbell setup](Docs/WINDBELL_VALE.md#bell-thief).

### Local monster revision 2

The 15 December 2026 Windbell update derives its ten models, textures, rigs and clips from the local masters and motion sources above. It preserves the original Clover Knave fallback and adapts the existing retargeted Knave performance and Bell Thief poses. The other actions, support solves, weights, mesh refinements, vertex masks, procedural sound and effects are original work for Priston. The new tiled detail uses the locally authored ValeHide Designer graph and Adobe's installed noise nodes. No additional Tripo or Mixamo files were obtained.

Keep all source art, adapted models, generated surfaces, Unreal imports, review footage and builds local. See [monster production](Docs/WINDBELL_MONSTERS.md) for the animation layout, regeneration, reimport and rollback instructions.

### Windbell combat · 17 December 2026

The [combat revision](Docs/WINDBELL_COMBAT.md) reuses those ten local rigs, clips, painted surfaces and attachment bones. Pose offsets, attack geometry, transient 3D effects and nonmusical contact sounds were authored in the game for this pass. It adds no downloaded assets, external audio or new animation takes. Keep the gameplay recordings, masters, cooked content and local app private.

## Player Mage and class models

The local Sunwell Mage started as a full-body Priston game capture of the bespoke mantle and orrery on the licensed Quantum Assets Modular Fantasy NPC preset 24. Tripo Studio HD v2.5 reconstructed it on 15 December 2026. The refined GLB uses a face projection from a second in-game view, a rebuilt waystone and brass meridians, and new compass detail. The project owner supplied the six additional models and their embedded textures. `Mage.glb` supplies the Court Mage, `knight.glb` the Knight, `archer.glb` the Archer, `Clerico.glb` the Cleric, `Orco.glb` the Orc and `Terroncito,.glb` the Berserker.

The second pass reuses the owner's seven original bound Blender scenes and their matching GLBs. `Scripts/refine_players.py` reads the embedded textures directly. `Scripts/player_fit.py` adjusts weights, small surface irregularities and hem clearance. On the five dense reductions it joins nearby open cheek and collar edges, closes small slivers and assigns each new patch a local sample from its neighbouring UV island. Original maps and the 21-joint rigs are retained. The new actions in `Scripts/player_motion.py`, foot placement, player contact sounds and short target accents are original project work. The local renders, films, exports and playable build inherit the same private status as the source models.

The fitting, skin weights, wool collars, clasps, gait and casting actions are original Priston work in `Scripts/rig_mage.py`, `rig_company.py` and `player_motion.py`. The local class portraits are original Blender renders of these bound characters from `Scripts/player_portrait.py`. The archer uses the submitted pose with a replacement skeleton. The remaining five reference meshes were reduced before binding. Keep the GLBs, Blender scenes and derived Unreal packages local. Redistribution rights for the supplied models and generated reconstruction have not been established. `Content/Characters/Players/` is excluded from Git. A local package includes these assets if installed.

The fallback Mage uses the optional Quantum Assets **Modular Fantasy NPC** preset 24, blue hood and belt, and compatible male idle, walk and run clips from `Content/Fantacy_NPC`. The cook lists in `Scripts/mage.txt` and `Scripts/sunwell_cast.txt` contain paths only. The travelling mantle, compass, brass orrery, waystone, procedural casting pose and hooded fallback are original work in `Source/Priston/Mage.cpp`.

## World and residents

### Sunwell architecture and surfaces • 15 December 2026

The Sun & Bell, Guildhall, Weaver, Malthouse, Counting House, Dyers, kiln roof and fishing skiff revisions are original Priston geometry built locally in Blender 5.3.1. `Scripts/craft_models.py`, `blender_parts.py` and `sunwell_joinery.py` produce the three levels per model. The other structures, furnishings, market goods, metalwork, wheel fittings, planted areas and landscape changes are generated by the C++ builders listed in [Sunwell environment](Docs/SUNWELL_ART.md).

`T_BellJoinery`, `T_BellRender`, `T_BellPaving` and `T_BellWater` combine Priston's own seeded surfaces, a locally authored Substance 3D Designer graph using the installed procedural noise nodes, and a Blender Cycles relief bake. `Scripts/sunwell_substance.py` builds the graph and `sunwell_surfaces.py` bakes and packs the masks. `M_Craft`, `M_Cobbles` and `M_River` use these new sources. No scanned or marketplace material was added. Local editable sources live under `~/Documents/PristonArt/Sunwell/{Masters,Materials}`, with the old originals under `Archive` and the approved FBXs under `Exports`. The existing distinction between code and project artwork applies. Studio images are local Blender renders. Gameplay captures can show licensed characters and remain local.

Windbell Vale is an original Priston landscape. `Scripts/build_vale.py` creates its level with the existing Sunwell palette. `Scripts/pasture.py` creates `M_Pasture` from Priston’s own `T_Sett` texture. `WindbellLandscape.cpp` builds the terrain, paths, flowers, bell posts, brook and bridges with the project's trees and scenery. `WindbellAnimals.cpp` animates the local roster and builds two plants with procedural geometry. The route drawing in `Docs/WindbellVale.svg` uses the original den coordinates and the hand-authored outline in `WindbellRim.h`. The same outline shapes the slopes, firs, rocks and map colours at the edge of the vale. The campfires use Priston’s flame animation and new rings of stone and split logs. `WindbellMusic.cpp` synthesizes the original melody and percussion. `WindbellSound.cpp` adds field sounds to the shared procedural stereo generator. Starfall’s compass rose, star trails, hand pose and HUD icon are original procedural work. The rising chimes and landing chord are generated by the field synthesizer. `WindbellMagic.cpp` draws the original spell trails, sparks and contact marks from geometry in code. The new hand motion is a procedural pose layered on the Mage’s movement. The steps, cast, impact and bite sounds use filtered noise and oscillators in the game. The Windbell documentation images are captures of the packaged Mac game. The earlier wildlife portraits document the previous procedural roster.

The 0.1.17 lake uses the original `T_Current` wave texture and the earlier Priston lake palette, blended at the river mouth in `Scripts/weather_art.py`. The bridge lanterns reuse Priston’s procedural fixtures. The updated harbour, lake and Sun Mill views are captures of the Mac game.

The 0.1.16 meshes reuse Priston’s original Blender designs and palettes. `Scripts/craft_models.py` generates the edge bevels, stone arches and door fittings. `Facets.h`, `MarketSquare.cpp` and the town builders generate the curved street furniture, fountain stones and clothing. The refreshed harbour, lake, inn, barrel and fountain views are in-game captures. No new external artwork or textures were added.

The 0.1.15 fir sprays and limewash relief are original numerical textures from `Scripts/alpine_maps.py`. The reference screenshots informed the art direction. All surface fields, terrain and casks were generated from project code. `Scripts/compass_cursor.py` renders Priston’s compass design into the two PNGs in `Content/Cursors`. The new documentation views are captures from the Mac game. The licensed wardrobe remains local.

The needle pointer and ground ripple, the stone galleries and compass inlays, the arch and waterwheel at Sun Mill, the new tree forms and the five work gestures are original Priston designs. They are generated by the C++ code in `MarketHUD.cpp`, `MarketPortal.cpp`, `MarketMill.cpp`, `MarketStreets.cpp`, `TownFigure.cpp` and `ResidentWork.cpp`. The hand props use original geometry. The optional pose adjustments run locally on the existing licensed outfits. No vendor files or new recordings are included in this update.

The market's lanterns, torches, flames and sparks are original procedural geometry from `MarketSquare.cpp` and `MarketLighting.cpp`. The emissive effect extends the original `M_Sunwell` vertex paint material using the graph in `Scripts/build_market.py`. These additions use no imported models, textures or effects.

Sun Gate and the Cathedral of the Tides are original models created for Priston in Blender using `Scripts/sun_gate.py`, `Scripts/cathedral.py` and `Scripts/blender_parts.py`. The game uses the imported `SM_SunGate` and `SM_Cathedral` static meshes. The canal, bridges, pottery interior and ceramics are original geometry in `MarketQuays.cpp`.

The guildhall, weaver's house, malthouse, counting house, dyer’s house and pottery roof are original Blender models generated by `Scripts/craft_models.py` with the shared Blender exporter. The game assets `SM_Guildhall`, `SM_Weaver`, `SM_Malthouse`, `SM_CountingHouse`, `SM_Dyers` and `SM_KilnRoof` each contain three versions of the geometry for different viewing distances. `Scripts/craft_maps.py` generates the surface texture `T_CraftDetail` from mathematical height fields and draws the twigs and leaves in `T_LeafSpray`. `Scripts/build_market.py` creates the materials `M_Craft` and `M_Leaves`.

The animated fountain jets, spray, falling rain, wind-blown pennants and sky geometry come from `MarketWeather.cpp`. `MarketHills.cpp` builds the mountains and forest. `MarketSound.cpp` streams the output of `SunwellSound.cpp`, which synthesizes the rain, rustling, water and birds from noise and oscillators. `Scripts/craft_maps.py` generates `T_Current` and `T_Sett` numerically. `Scripts/weather_art.py` builds the original `M_Cobbles`, `M_Rain`, `M_River`, `M_Sky` and `M_Spray` graphs and adds wind and rain effects to `M_Leaves` and `M_Craft`.

For 0.1.19, the reading folio, flask, bottle shelves, work gestures, Waylight sparks and interface symbols are original procedural artwork in the Priston source. The two new residents use the same optional wardrobe and fallback approach as the other market traders.

For 0.1.13, the ground compass, scales, fruit, jugs and loaves are original game geometry. The source checkout uses Priston’s own procedural figures. A local installation can load Quantum Assets’ **Modular Fantasy NPC** from Fab. The package uses the vendor’s spelling `Fantacy_NPC`. The licensed meshes, skeleton, idle animation, materials and dependencies remain outside this repository. Do not stage the vendor directory or publish an exported source bundle.

For 0.1.20, the nine textures in `Content/Trade` are original Blender Cycles renders. `Scripts/trade_icons.py` constructs the miniatures, glass, liquids, fittings, emblems and lighting. `Scripts/import_trade.py` imports the transparent renders. The panels, shop props and smithy are drawn or built from source. The [potion list](https://www.priston.net/en/items/potion/) and [interface guide](https://www.priston.net/en/guides/interface/) informed the resource categories and key layout. No artwork was taken from either guide.

Reto blends Kokoro's British Daniel and George voices. Lukas blends Lewis and Daniel. Their scripted English greetings are in `SunwellCast.cpp`.

The eighteen readings under `Content/Speech/en_GB` are synthetic performances of Priston’s original dialogue. They were rendered offline with [Kokoro-82M](https://huggingface.co/hexgrad/Kokoro-82M) via [kokoro-onnx](https://github.com/thewh1teagle/kokoro-onnx), using its standard British voices. The casting and blends for Rowan, Anselm and Silvan are in `Scripts/make_voices.py`. No voice cloning, external recordings or purchased dialogue were used. The model, voice bank and Python environment are excluded from the game and repository.

For 0.1.12, `MarketPortal.cpp` builds the original Starwater Portal in code. `Scripts/weather_art.py` creates M_Starwater from mathematical patterns and the existing T_Current water texture. `SunwellMusic.cpp` contains the original score and string synthesis for *Lanterns of Sunwell*. The portal tones and hoofbeats in `SunwellSound.cpp` are also synthesized. No music, models, samples or artwork were imported from other games.

For 0.1.11, `Scripts/craft_models.py` builds the Sun & Bell inn and fishing skiff from original Blender geometry, including two lower detail levels for each. The three interiors, meadow, reeds, trout and splash are original procedural geometry in `MarketInteriors.cpp`, `MarketMeadow.cpp`, `MarketLake.cpp` and `MarketFish.cpp`. The new turf and snow shading reuse Priston’s generated textures. All ambience, including bird calls, insects, the bell, water and fire, is synthesized in code. No sampled calls, sound libraries or marketplace models were used.

For 0.1.10, `MarketStreets.cpp` builds original wind-shaped snowbanks from concentric rings. `Scripts/weather_art.py` shades fresh powder over the existing T_Sett texture in M_Cobbles. No new textures or external assets were added.

The snowfall mesh, wind-driven river standards, enamel clock faces, moving hands and HUD watch are original procedural work in `MarketWeather.cpp`, `MarketQuays.cpp`, `MarketArchitecture.cpp`, `MarketLighting.cpp` and `MarketHUD.cpp`. `Scripts/weather_art.py` creates `M_Snow` and uses the project's existing textures to shade snow, meltwater, blossom and changing foliage. The blue and ivory bridge colours and verdigris spire draw on Zürich’s old town. No city scans, photos or external asset packs were imported.

The lake basin, quays, rope-railed piers, sailboats and rendered masonry houses are original procedural designs in `MarketLake.cpp`. The houses use the project's own window, door and lighting details. The twin pennants use a new moving cloth mesh in `MarketWeather.cpp` on the original Blender finials. `MarketStreets.cpp` and `Scripts/weather_art.py` generate the spring flower clusters from geometry and mathematical petal masks. The neighbourhoods are fictional, inspired by Zürich's lake and painted façades.

For 0.1.8, `Scripts/sun_gate.py` rebuilds the original arch and towers with a clear passage and gilded roof tips in place of flagpoles. `MarketGate.cpp` builds the hinged doors, joining walls, side arches and stone fire court. `MarketLighting.cpp` animates the flames and sparks. The town cloth in `MarketWeather.cpp` draws the [Zürich flag’s diagonal](https://www.stadt-zuerich.ch/dam/web/de/politik-verwaltung/politik-recht/amtliche-sammlung/700/230/700.230_Beflaggungsreglement13%20V3.pdf#page=3) with coloured triangles. No third-party flag image is embedded. The lakeside roofs and façades share the original T_CraftDetail atlas. The cobbles reuse T_Sett throughout the town.

`MarketCivic.cpp` builds four original façades, a ribbed dome, a compass mosaic and lettering from geometric strokes. The Priston National Bank takes architectural cues from the [Zurich headquarters at Bürkliplatz](https://arc-architekten.ch/content/uploads/226_SNB_A4.pdf#page=1). The bank sign, stonework and roof are original geometry. The chimney wisps come from `MarketWeather.cpp` and the translucent shader in `Scripts/weather_art.py`. No photographs, external textures or government insignia were imported.

For 0.1.9, `MarketUniversity.cpp` builds the sandstone hall, rose window, cloisters, books, quills and desks from original geometry using Sunwell’s existing material palette. `MarketGate.cpp` replaces the long side walls and arches with short stone sections and two slate-roofed end towers. The images in `Docs/Views` are captures from the packaged game.

The clock tower, streets, trees, window lights and props use original geometry in `MarketArchitecture.cpp` and `MarketStreets.cpp`. The project screenshot is a capture of the game. No marketplace characters or third-party environment packs are included.

The Priston name and branding, artistic designs, story, dialogue, images and Unreal assets in Content are reserved separately from that code license. You may download and build the project with its included assets for personal playtesting and development of contributions to Priston. Please obtain permission from the project owner before redistributing these assets or using them in other projects.

The Unreal Engine installation, engine tools and third-party content remain subject to their own licenses. See the [Unreal Engine EULA](https://www.unrealengine.com/eula/unreal). This project has no affiliation with the publishers or developers of other RPGs.

## Windbell Vale scenery • 15 December 2026

All thirteen packages under `/Game/Vale/Scenery` are original Priston environment work. They belong to the existing WindbellVale level. No third-party art was acquired for this pass. The local character and creature restrictions elsewhere in this document still apply to the playable bundle and captures.

- `SM_Refuge`, `SM_Waybell`, `SM_Haycart`, `SM_Cartspan`, `SM_Hazelspan`, `SM_Rushspan`, `SM_PaleFork` and `SM_GreatBell` come from Blender 5.3.1. The construction script in `Scripts/Windbell/workshop.py` extends Priston's own `blender_parts.py`. Each model has three authored meshes, fibre UVs, linear vertex colour, a local contact bake and editable component groups. Models contain no collision. LOD 1 and 2 are embedded.
- `T_Bellwood` combines SplitOak, Oxide, Scree and Silt in RGBA. The sources are a new procedural Designer graph built with the installed Adobe noise nodes, exported locally with sbscooker and sbsrender. No photographic input or external service was used. Weathering comes from Blender attributes, unique geometry, masks and material code. No Painter or Sampler project is required.
- `M_Joinery`, `M_Headland`, `M_Spate` and `M_Cinder` are new Unreal materials in `Scripts/Windbell/import_vale.py`. They use the game's climate inputs and original shader helpers in `Scripts/weather_art.py`. The other vegetation and stone passes reuse Priston's foliage and seasonal stone materials. `Source/Priston/WindbellLandscape.cpp` and `WindbellDressing.inl` place the scenery at runtime.
- The editable local masters are in `~/PristonArt/WindbellVale/Blender/East01`, `Blender/Crossing02` and `Design` under the same authoring root. Follow [the scenery reimport notes](Scripts/Windbell/README.md) in a separate workspace. Keep the art masters, raw intermediate files and review builds outside version control. The thirteen Unreal packages use Git LFS.

## Sunwell residents and the pear delivery

The twelve models under `Content/Residents` are original Priston artwork generated locally with `Scripts/resident_models.py` in Blender 5.3.1. The construction script defines the silhouettes, colour palettes, facial contours and controls, hair, headwear, fingers, cuffs, clothes, UVs, skin weights and breathing animation. The designs use the town's existing roles, colours and Mira's original hat as references. They contain no geometry or textures from a licensed character. `Scripts/import_residents.py` builds their Unreal material from vertex pigment, a procedural weave and the Oxide mask rendered locally in Substance 3D Designer with the project's `sunwell_substance.py` graph. The graph and raw exports stay local.

The detailed local cast adds unmodified Quantum Assets presets 11 and 14 for Ulrich and Matthias to the previous eight. The commercial wardrobe, dependencies and any package containing it stay local. Mira and Elsbet use original meshes in both configurations. The optional player and monster licence restrictions still apply to a build without the vendor wardrobe.

`ResidentWork.cpp`, `ResidentBoard.cpp` and `ResidentRoutine.cpp` supply original poses, hand targets, delivery basket, pottery, bell rope, flour sack, pastry, outdoor work surfaces and pie. They reuse the game's facet and prop helpers. The nineteen additional English SoundWaves are offline Kokoro-82M readings of Priston dialogue in `SunwellCast.cpp`. Elsbet blends Alice and Isabella, Ulrich blends Daniel and Lewis, and Matthias blends George and Fable. No human voice samples were used as prompts. `Scripts/resident_speech.py` derives the timing data for the original faces from the approved local recordings. See the [resident workshop](Docs/RESIDENT_ROUTINES.md) for reconstruction and verification.

## Regional audio mix · 16 December 2026

Priston project audio pass by Codex for the local owner, using UE 5.9 and portable C++. The [audio inventory](Docs/AUDIO.md) lists the source, trigger, bus and reproduction steps for each family. Original project code and the accompanying tools are covered by this repository’s MIT licence.

- The score sources are the project’s existing *Lanterns of Sunwell* and Windbell reed theme. `SunwellMusic.cpp` and `WindbellMusic.cpp` retain the supplied note and rhythm tables. The new work separates and mixes those parts, varies loop playback and tempo, and adds fades and quiet intervals. No outside score, recording, instrument samples or new composition was added.
- `PristonFoley.cpp` synthesises contact, equipment, residents, ten creature palettes, class actions, effects and interface sounds from local noise, damped resonances, pitch envelopes and filters. `SunwellSound.cpp` and `WindbellSound.cpp` extend the existing project environment generators. `PristonAudio.cpp` routes them through Unreal procedural SoundWaves. No sample library, network service or additional audio plug-in is required.
- The existing en_GB clips retain their original provenance and terms. No voice was generated, cloned or replaced in this pass. `Scripts/audio_trim.py` measures the local WAVs with FFmpeg 7.1 EBU R128 and writes gain coefficients only. `VoiceTrim.inl` holds the result. The optional capture, analysis and review outputs stay local in ignored storage. They include licensed project material and are not distribution assets.

## Spindrift · 16 December 2026

Original Priston lighting and visual effects work made locally by Codex for this project. The editable sources, texture channels, dependencies and build instructions are in [Visual effects](Docs/VISUAL_EFFECTS.md). The Blender study uses original analytic water trajectories and paddle geometry. The Substance 3D Designer graph combines four built-in procedural fields using the project’s Windbell graph helper. Only the packed linear mask T_Spindrift and ten refreshed project materials enter game content. No packaged external graph, third-party mesh, purchased effect, new score or new recording is included in this pass. Existing textures, models, sound and optional licensed content retain their original provenance and terms.

## Cleric of the Sun Bell · private local assets

The two focus variants use the owner's existing fitted Cleric, original robe textures and 21-bone performance from the local player set above. The working copy removes the low mace below the fist. `Scripts/cleric_rig.py` builds new staff and wand geometry, a brass double corona with inlaid stone, two attachment bones and distinct grip, arm, spine and cloth curves. The sun on the back remains part of the supplied surface. The new variants reuse the installed Garb and Inlay materials. Keep the scenes, FBX files, player packages, captured footage and build private with the original models.

`Scripts/import_cleric.py` saves separate local packages under `Content/Characters/Players`. NS_IonDust is derived from Epic's UE 5.9 Niagara DirectionalBurstLightweight template. It supplies secondary impact dust. The bolt filaments, broken circles, glass fan, bell and projections are original procedural geometry in BellLight.cpp. BellBook.cpp draws the interface with the project's existing canvas and glyphs. PristonFoley.cpp synthesises nonmusical friction, impact and crackle effects. No downloaded recordings or external generation services were used.

## Varinha · wand-only combat

The user supplied the Stage B Varinha model, grip and tip joints, performance strip and 17 December wand study. The study guides the pose, branching and contact brightness. No video textures enter the game. The live wrist adjustment, all scripted trajectories and surface shapes, M_SunSilk and M_SunThread were authored locally for this project. NS_SunThread uses an embedded instance of the engine-provided UE 5.9 Niagara StaticBeam emitter as a starting point for its simulation. Its local endpoint, spawn count, custom material, parameter binding and timed presentation are project edits. See [editable sources and generation steps](Docs/CLERIC_WAND.md). The effects use the existing Priston action mixer and session data. The original Mage assets and Cajado remain unchanged.

## Cleric lightning and High Tempest

The original Varinha preview supplies the approved white and blue lightning, hand trail, procedural sound and updated M_SunThread material. The existing Niagara system retains its local fork ribbon. The storm adds the original M_TempestCloud translucent shader authored in Scripts/tempest_light.py. Its four layers of value noise supply cloud edges and internal light. Tempest.cpp positions the billows, paints their ground shadow and constructs world-space lightning, rain, ground arcs and sparks. The effect uses the existing SunSilk shader for the luminous geometry. PristonFoley.cpp creates stereo wind and thunder from filtered noise with separate envelopes. No recordings, third-party cloud textures or video overlays were imported. All sources are local.
