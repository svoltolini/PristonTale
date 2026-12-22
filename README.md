# Priston

The lakeside city of Sunwell is the first playable area in an original free-to-play fantasy RPG. Circle the fountain, speak with Mira and follow the lanes past the Sun & Bell inn. Cross the canal to the Cathedral of the Tides, explore the pottery shop under its green roof or take the road past the clock tower to Sun Gate. This build runs locally on Apple Silicon. The [local multiplayer economy](Docs/GUILD.md) is an opt-in Development test. Full multiplayer and Windows are later [milestones](Docs/ROADMAP.md).

![Sunwell harbour, with the fir woods and snow line beyond the houses](Docs/Sunwell.png)

## Play on Mac

After packaging, double-click `Builds/Mac/Priston.app`. The app contains the game data and runs with the editor closed. This is a locally signed development build for playtesting.

Press **Enter** or click **Play** at the title. Use **P** to pause and resume, **F1** for help and **G** for settings. **Esc** backs out one step, stops a route or opens pause when idle. Quitting ends this session. The calendar, last confirmed class and local preferences persist. See [Interface and controls](Docs/INTERFACE.md) for the full route through town, the Vale and back.

### Hunt in Windbell Vale

Press **L** and choose **Windbell cart** in Sunwell, then **Enter Windbell Vale** at the west cart. In a build with the [local monster art](Docs/WINDBELL_VALE.md#local-monster-art), open **Routes** and choose **Pear Rows** for a Clover Knave and a Bell Thief. Click a monster to hunt. The red bar shows its health. Press **Esc** to disengage from a solo fight. Press **B** for the field guide. Hunt coins go straight into your purse. The guide also shows how many you earned this session.

**Scout a pack** leads to the edge of an occupied clearing. Step inside to face three to five opponents. Press **Q** when the pack closes in. The Cleric starts with Divine Rays. Other classes use Starfall. Run beyond the clearing to escape. Sweetleaf and Silver rush grow off the paths. **K** toggles footsteps and **M** toggles music.

Choose **Walk to East Bell** and then **Return to Sunwell** to get back. Your level, XP and bag stay with you until you quit. See the [route map, monster list and plan for 20 hunting maps](Docs/WINDBELL_VALE.md).

![The orchard road from East Bell in Windbell Vale](Docs/Views/Windbell.jpg)

### Graphics

Click the brass cog on the action bar or press **G** while exploring. Choose a preset to see the change immediately. The game remembers your choice on this device. Press **G**, **Esc** or click outside to close the menu.

| Preset | 3D render scale | Lighting |
| --- | --- | --- |
| Low | 55% | Simple lighting without dynamic shadows |
| Medium | 77% | Nearby shadows and lighter effects |
| High (default) | 100% | Full shadows and reflections |

Try **Medium** first if turning the camera feels uneven. The percentages apply to the 3D scene. The window, interface and compass pointer keep their original size.

### The traveller’s HUD

The portrait shows your character and level. Read health in red, mana in blue and stamina in green. The thin gold line tracks experience. Hover over the portrait to see the numbers or select it to inspect your traveller. Waylight charges start empty until Anselm teaches you. Cleric combat MP starts full.

The outdoor map points north. The ivory arrow shows your facing, the pale fan shows your camera direction and the trail follows your current path. Hover for names. Press **J** for the area map. Choose a destination to preview the route and distance, then select **Walk** to leave. You can drag, zoom, filter the list or cancel without moving. Indoors, choose **Return outside** to get back to the streets.

### Controls

| Control | Action |
| --- | --- |
| P | Pause or resume |
| F1 | Open or close controls and help |
| J | Area map. Drag or pan with WASD, zoom with the wheel or + / − and recentre with Home |
| Tab / Shift + Tab, arrows, Enter | Move between controls and activate the focused control. Use left and right to change a setting |
| C | Preview available classes and appearances |
| B in the Vale | Browse the field guide |
| Q in the Vale | Cast the first equipped Cleric spell, or Starfall for the other classes |
| K in the Vale | Toggle footsteps |
| Click the paving | Follow a route around obstacles. The native compass pointer marks the click and a ripple marks the destination |
| Hold the left button on the ground | Steer towards the pointer. Release to stop. Moving over a button pauses steering |
| Choose Sun Mill | Cross the stone arch to the Upper River mill yard |
| Click either door of Sun Gate | Approach the gate and cross to the opposite side |
| Choose Starwater Court or the portal itself | Approach Starwater Court on the eastern quay |
| Tab or click the compass | Switch between nearby streets and the wider district |
| L or click the clock | Hide or show the walking shortcuts |
| 1 / 2 / 3 | Drink a life, mana or vigour potion |
| Q in Sunwell | Find Anselm or choose a Waylight destination after your lesson |
| E or hold Space | Toggle sprint with E or sprint while holding Space |
| V / I | Open supplies, equipment, materials and traveller information |
| G | Open settings on the graphics page |
| M | Fade the current region’s music out or back in |
| Choose University | Follow the road to the reading court across town |
| Choose Sun & Bell | Find the Sun & Bell |
| Click Enter when you reach the door | Explore the bank, university library or tavern |
| Click Return outside | Leave a room and restore your previous camera |
| Choose National Bank or a civic building | Walk to the bank or the selected entrance |
| Choose Lake Sunwell or Market fountain | Follow the streets to the central pier or back to the market |
| A / D | Orbit left or right, including while following a click |
| W / S | Tilt toward an overhead view or back toward the horizon |
| Hold Shift | Walk instead of running |
| Hold the right mouse button and drag | Rotate and tilt the view |
| Scroll the mouse wheel or trackpad | Zoom |
| N (development preview) | Advance through sunset, dark night, dawn and noon |
| F (development preview) | Advance to the next season at the same time of day |
| R (development preview) | Start or stop a shower, or a flurry in winter |
| Click a resident or their name | Approach and start a conversation |
| Hear again | Replay the current line |
| Farewell or Escape | End the conversation |
| Escape while walking | Cancel the route |
| Esc | Step back, cancel a forge preview, retreat from a solo fight, or pause when idle |
| Command + Q | Quit using macOS |

### Explore Sunwell

Choose **Lake Sunwell** and turn towards [the silver firs](Docs/Views/AlpineLake.jpg) on the opposite bank. For a closer look at the materials, visit [the barrel rack](Docs/Views/Cooper.jpg) beside the door of the Sun & Bell and the [weathered houses](Docs/Views/Gallery.jpg) on the Upper River. The mountains, plaster and paving all respond to the same calendar. Look for Mira’s feathered burgundy hat beside the fountain.

Look along the [curved fountain stones](Docs/Views/Coping.jpg), then walk to the [Sun & Bell](Docs/Views/SunBell.jpg) to see the rounded arch and ironwork. The [art guide](Docs/ART_DIRECTION.md) follows this route to the water.

### Choose a class

With the [local player models](Docs/DEVELOPMENT.md#player-mage) installed, your first game starts as the **wand Cleric**. Press **C** to try another class. Choose **1** Mage, **2** Knight, **3** Archer, **4** Cleric, **5** Orc or **6** Berserker. Use **Left** and **Right** to turn and **Space** to preview an attack. **Enter** or **Choose** remembers your selection on this device for future launches. **Esc** cancels without changing it.

The six classes share movement, inventory, Waylight and level progression during the current session, including travel between Sunwell and Windbell Vale. Only the class choice carries into a new session. Finish an encounter before switching. Hold **Shift** while moving to walk and release it to run. The university lesson unlocks Waylight.

For a closer look outdoors, zoom all the way in, hold **S** to lower the camera, then use **A** or **D** to orbit. A checkout without the local player models uses the fallback traveller.

### Play the Cleric of the Sun Bell

To return to the Cleric after choosing another class, press **C**, **4**, **Enter**. Use **H** for the [wand spellbook and training guide](Docs/CLERIC_WAND.md). In the Vale, click a foe to fire Bellbolts and toggle automatic basics with **T**. **Q** brings lightning down on nearby enemies on every side. **4**, **5** and **6** add spells as you level. **7** is for an ultimate. Point and press **X** to dodge. Learn Waylight and practise combat magic separately with Master Anselm.

### Outfit your traveller

Press **V** or **I** to open the bag. The three buttons along the bottom walk you to the merchants. Choose an item in the bag to equip it, take it off or use it.

- **Reto** sells trail boots (3 coins, 10% faster travel), a leather belt (2 coins, room for six of each potion instead of two), a cloak clasp (2 coins, +1 maximum mana) and rye bread (1 coin). He pays 1 coin for each unworn item from his stall.
- **Lukas** can turn the clasp and your starting sunstone into a Sunwell clasp for 2 coins. Review the upgrade and confirm or cancel. The finished clasp gives +2 maximum mana in total when worn. If you wore the original, Lukas fastens the new one for you.
- **Silvan** sells life potions, mana draughts and vigour tonics for 1 coin each. Press **1** for HP, **2** for mana after learning Waylight or **3** for stamina. You can also click the bottles. Hold **Space** while moving to sprint. Stamina recovers when you stop sprinting.

Coins, equipment, supplies and the lesson carry between areas for the current play session. Quitting resets them. The initial purse covers all three wearables, forging, bread and two potions.

### Learn Waylight

1. Choose **University**. Click **Master Anselm** by the outdoor reading desk, then **Learn Waylight**.
2. Choose **Practise** and **Fountain**. Follow the sparks yourself or click **Find Silvan** to walk to the apothecary beside Oswin. The trail lasts up to a minute.
3. Buy a **small mana draught** for one coin. Choose **Farewell**, then press **2**. Press **Q** and try **Sun Gate**.

You start with twelve coins, a life potion, a vigour tonic and a sunstone. If your mana, bottles and coins all run out, choose **Rest with Anselm** and **Restore mana**. The lesson and supplies last until you quit.

### Meet the neighbours

Mira at the fountain knows the way to Oswin's pottery stall. Find Rowan beside the red fruit awning, Aldren by the compass and Tobin on the central pier. All twelve residents have British English greetings and contextual replies. Follow Rowan to the Sun & Bell at sunset, talk to him on the way and check Elsbet’s board the next morning. See the [cast](Docs/RESIDENTS.md) and [daily routines](Docs/RESIDENT_ROUTINES.md).

The public build uses Priston's original figures. A local installation of Quantum Assets’ Modular Fantasy NPC pack adds detailed character models and animations. The pack is optional and its files are excluded from the repository. [Setup and voice production](Docs/DEVELOPMENT.md#speaking-residents) cover both builds.

### Follow the Upper River

Choose **Sun Mill** to visit [Sun Mill](Docs/Views/SunMill.jpg). The road climbs a [stone arch](Docs/Views/SunMillArch.jpg) by the city wall. From the crest you can look over the stone parapet to the turning waterwheel. A striped awning marks the bread stall across the road. On the other bank, a bench overlooks the canal.

### Find the Starwater Portal

Choose **Starwater Court** under the clock to reach Starwater Court between the covered galleries on the eastern quay. The camera looks down as you approach. Step onto the brass compass to light the letters, step away to let them fade, then click the water to return. No cities are linked yet.

[Starwater by day](Docs/Views/Starwater.jpg) · [Starwater at night](Docs/Views/StarwaterNight.jpg)

### Listen to Sunwell

Open **Settings → Audio** to balance Master, Music, Environment, Effects, Footsteps, Dialogue and Interface. The seven levels and Quiet dynamics are saved locally. **M** and the Vale’s **K** preserve your levels. Visit the bank, library and Sun & Bell in the rain to compare the three rooms. See the [cue list and recording guide](Docs/AUDIO.md).

*Lanterns of Sunwell* is the town’s original theme for plucked and bowed strings. The melody thins after dusk and the music softens beside the lake. Listen for passing hoofbeats in the daytime market, the church bell on the hour from 07:00 to 21:00 and a low chord when you approach the portal. Press **M** to toggle music for this visit. The bell, street sounds, wildlife and water stay audible.

### Find the fire court

From the fountain, face away from the cathedral. Follow the curving road past the clock tower to the twin stone towers. Click the wooden doors from either side to cross. The gate also opens as you approach along a route and closes once you are clear. Two smaller, round towers mark the ends of the wall. You can walk around either one. Just inside Orchard Ward, the road circles a log fire with six benches. The fire settles to glowing coals in clear daylight. Press **N** to preview sunset and again to see the flames at night.

### Visit Civic Square

Click **National Bank** below the clock. The route ends at the steps of Priston National Bank. Orbit with A or D to see the copper dome of the Priston Assembly across the compass mosaic. The City Registry and Priston Treasury flank the road back to town. Click a building to walk to its doors. Choose **Enter bank** to walk past the counters and see the vault. The other civic buildings are exteriors. Banking and government services will come later.

At dusk, look for the bank’s illuminated stone arches and the single Zürich flag on its roof. Smoke rises from the bank, registry and selected town chimneys. It moves with the wind and becomes denser in winter.

### Visit Priston University

Click **University** to cross town from the waterfront. Look for the open book above the circular window. Orbit with **A** or **D** to see the shelves under the side galleries and zoom in on the two reading desks. Select **Enter library** in the court to walk among the bookshelves. As the Cleric, choose **Train spells** at Anselm’s desk to practise on projections. Click **Market fountain** for the return trip.

[University](Docs/Views/University.jpg) · [Reading desk](Docs/Views/Book.jpg) · [Bank at night](Docs/Views/Bank.jpg) · [Sun Gate and both paths](Docs/Views/Ramparts.jpg) · [Orchard fire](Docs/Views/Hearth.jpg)

### Step inside

Near the market, choose **Sun & Bell** to find the Sun & Bell under its little bell tower. Select **Enter tavern** by the door. The three interiors have a closer camera with a limited orbit so you can see through the open side of the room. Click the floor to explore, then choose **Return outside**. The clock keeps moving indoors.

[Sun & Bell](Docs/Views/SunBell.jpg) · [Taproom](Docs/Views/Taproom.jpg) · [Banking hall](Docs/Views/Till.jpg) · [Library](Docs/Views/Stacks.jpg)

### Find the waterfront

Click **Lake Sunwell** under the clock. You can turn the camera with A and D along the way. Click any patch of open ground to explore a side street. At the water, look for the green clock tower on the Linden Hill side and follow the stone promenade to the outer piers. Click **Market fountain** to head back from the shore. Look for the [fishing skiffs](Docs/Views/Skiff.jpg) beside the sailboats. The boats are scenery.

Pause at the end of a pier outside winter and look out across the lake. A [trout](Docs/Views/Leap.jpg) may break the surface, leaving a little splash and rings on the water. Listen as the fountain gives way to the river current and then to the softer sounds of the shore. The mix follows your character. Turning the camera changes the direction you hear the water from. Spring mornings favour birdsong, while summer nights bring crickets and occasional owls.

From the market, follow either towpath past the last bridge to reach the same landing. Look up at the cathedral from the bridge to see its two pennants catch the wind. Press **F** to cycle back to spring for the flowering trees in Orchard Ward.

[Meadow and wildflowers](Docs/Views/Verge.jpg) · [Quayside houses](Docs/Views/Gallery.jpg) · [Reeds](Docs/Views/Reeds.jpg) · [After snowfall](Docs/Views/AfterSnow.jpg)

Only the mouse sets a destination. For a close look at the new buildings, zoom in on the red shutters beside the pottery shop, then tilt toward an overhead view with W to see how the slate and clay tiles overlap. To visit the pottery shop, look to the right of the fountain from the starting view and find the sign with three jugs. Click the ground by the door and the roof lifts as you approach. Walk through the opening to see the shelves. The shop is for exploration. Trading comes later.

### A year in Priston

A day takes **60 minutes of play**. At sunset, the first windows light up, followed by the street lamps, fires and later households. The lights fade as the sun rises. The timing changes with the season. One game hour passes every two and a half minutes. A fresh calendar starts at 15:00 on the first day of spring. Each season covers two calendar days. Look at the clock above the market or the watch in the corner of the screen. The game remembers the date, time and weather between sessions.

Spring brings fruit blossom. Summer has the longest evenings and driest weather. Leaves turn copper in autumn. In winter the sun stays lower, the trees thin out and snow gathers on the roof tiles and bridge. The spring thaw leaves the streets wet. Rain and snow come at irregular intervals, usually with long spells of clear weather in between.

To see winter on a fresh start, press **F** three times, pausing three seconds between presses to see each transition. Press **R** for [snow in the market](Docs/Views/Snow.jpg). The flakes appear quickly. Watch the snow build up on [lanterns](Docs/Views/Lantern.jpg), [roofs](Docs/Views/Rooftops.jpg), paths and around trees over the next minute and a half. Press **R** again during the flurry to stop it. The extra snow recedes over several minutes, leaving a light winter covering. Press **N** for sunset and again for night. Watch the lanterns come on along the river. Each preview changes the current calendar and ordinary play continues from there.

## Build from source

Use Unreal Engine 5.9 from Epic Games Launcher with Mac support, full Xcode with its first launch complete, Apple's Metal toolchain and Git LFS. Tested on an M5 Max using Unreal 5.9.0 and Xcode 27.2. Set `UE_ROOT` to the directory containing Engine if Unreal is outside the standard Epic installation. The build helper selects full Xcode for its own processes.

```sh
git lfs install
git clone https://github.com/svoltolini/Priston.git
cd Priston
git lfs pull
git lfs fsck
./Scripts/mac.sh build
./Scripts/mac.sh package
open Builds/Mac/Priston.app
```

Use `./Scripts/mac.sh editor` to open the project with local Unreal MCP support. The build uses the project assets in Git LFS directly. A source-only checkout uses Blender to generate the gate, cathedral, five house designs, the inn, fishing skiff, pottery roof and textures. Unreal imports the art and creates the maps, materials and Blueprints. Tested with Blender 5.3.1. Set `BLENDER` to the executable if installed outside /Applications. See [development](Docs/DEVELOPMENT.md) for the upgrade path from older source-only builds.

Run `./Scripts/mac.sh tour` to test the standalone build and print frame times at 2560 × 1440. See [development notes](Docs/DEVELOPMENT.md) for instructions on editing the market and testing changes.

## Project

- [Roadmap](Docs/ROADMAP.md)
- [Changes](CHANGELOG.md)
- [Contributing](CONTRIBUTING.md)
- [Original code license](LICENSE) and [separate asset terms](ASSETS.md)

Priston is a working title. The project is independent and contains original prototype artwork. The Unreal Engine installation is supplied separately by Epic.
