# Playing Priston

Choose **Play** or press **Enter**. The title shows the market before the first simulation tick. A direct launch with `-QuickPlay` skips the title. Every launch begins a new traveller session with your last confirmed class. The default with the local roster is the wand Cleric. Returning from the Vale during that session keeps your traveller, equipment, coins, supplies, lesson and hunt results.

## A first visit

1. Click the cobbles to walk. Hold the button to steer. Rotate with a right drag and scroll to zoom. Hover over a name to see the resident’s work. Select the name or the resident to approach.
2. Press **I** and use **Find Reto**. From a starting purse of 12 coins, boots, belt, clasp and bread together cost 8. Choose **Farewell** and equip each wearable under **Equipment**. The belt increases capacity from two to six of each potion. The clasp raises maximum mana. Equipment changes your stats.
3. **Find Lukas** from the bag. Review the clasp upgrade. Cancelling leaves 4 coins and both ingredients. Confirming once uses the original clasp, one sunstone and 2 coins. A worn clasp stays worn. Reto buys back unworn goods from his own stall for 1 coin each.
4. Press **Q** outside in Sunwell to find Master Anselm. Learn Waylight, then try **Practise**. The fountain or Sun Gate trail costs 1 mana, lasts up to a minute and leaves you in control of movement. Silvan sells draughts for 1 coin. When mana, draughts and coins all run out, Anselm restores a charge for free.
5. Press **J**, choose **Travel** and **Windbell cart**, inspect the route and select **Walk**. Beside the cart, choose **Enter Windbell Vale**. The trip can also start from the **L** shortcuts. Neither the cart nor a nearby door needs the list to stay open.
6. In the Vale, open **Routes** and try **Pear Rows**. Click a creature to hunt or an herb to gather. **Esc** stops a solo hunt. Packs defend their clearing until you run clear. **Q** casts the Cleric’s first equipped spell, initially Divine Rays, or Starfall for other classes. The counter shows the cooldown. The safe road and East Bell are places to recover.
7. **B** opens the guide. Select an entry for combat details and current drops. The **Materials** tab in the bag includes field goods and your sunstone. Hunt earnings are the total coins gained in this session. They already went into your spendable purse. Spending coins leaves that earnings total unchanged.
8. Use **Walk to East Bell**, then **Return to Sunwell**. Check your bag and XP in town. **P** opens pause. **Quit** asks before ending the session. The calendar and local settings survive an ordinary quit.

The optional player models, recorded speech and monster roster depend on the local cook. A quiet field can still be explored and harvested. Choosing a class requires the installed player appearances. The bank, library and tavern have working interiors. Use **Return outside** before choosing an outdoor route.

## Controls by context

| Context | Controls |
| --- | --- |
| Movement | Click or hold left mouse. Shift walks, E toggles sprint and held Space sprints. Releasing a held steer stops it. |
| Camera | A/D orbit, W/S tilt, right drag rotates and wheel or trackpad zooms. |
| Exploration | L or the watch opens routes. Tab or a compass click changes range. J opens the area map. C previews classes. |
| Quick slots | 1 life, 2 mana and 3 vigour. Q is Waylight in town. In the Vale it is the Cleric’s first spell or Starfall for other classes. Hover for costs, availability or the reason a slot is blocked. |
| Cleric | [Spellbook](CLERIC.md) on H, automatic Bellbolt on T, Q/4/5/6 and ultimate 7, Veil Step on X. Select the other key layout in H to use Z/X/4/5/6 with Y for Veil Step. |
| Traveller | I or V opens the bag. Click the portrait for traveller details. B opens the field guide in the Vale. |
| Area map | Drag or use WASD to pan. Wheel over the chart or use +/− to zoom. Home recentres. Filter by the symbols above the list. Select a pin or row to preview. Walk commits. Cancel closes the chart. Esc during the walk cancels movement. |
| Menus | Use the pointer or Tab, Shift + Tab and arrows. Enter activates. Left/right step a setting. Wheel over lists, use Page Up/Down or use the paging buttons. Esc returns one level. |
| Conversations | Hear again replays the current line. Farewell leaves. A forge preview takes priority on Esc. The buttons beside a long subtitle page through its text. |
| Class preview | 1–6 or up/down select. Left/right rotate. Space previews. Enter or Choose saves the class locally. C or Esc keeps your prior choice. |
| Session | P pauses or resumes. Idle Esc opens pause. F1 opens help. G opens settings. M toggles music and K toggles footsteps in the Vale. |
| Development preview | N changes light, F changes season, and R toggles precipitation. These are development controls. |

## Settings and interaction

Settings apply immediately. Graphics presets use 55%, 77% and 100% world rendering. The interface stays at viewport resolution. A display mode change has a 12-second revert timer. Text and subtitle sizes are independent, up to 200%. HUD size changes the exploration layout. High contrast darkens panel backing. Reduced motion removes selected UI pulses, floating damage movement and selected camera blends. It preserves walking, actors and combat animation. Reset defaults restores interface, graphics and mixer levels.

The audio page accepts the M and K shortcuts. It controls Master, Music, Environment, Effects, Footsteps, Dialogue and Interface. Quiet dynamics reduces level differences. M and K are current-session switches independent of the stored mix. A zero level stays silent when its session switch is enabled.

The title, pause, settings, confirmation, help, area map, inventory and guide suspend simulation. The navigation system can finish generating its road data while paused. Dialogue, class previews, the compass and the Waylight selector use live gameplay rules. **P** can suspend a conversation or preview. Closing a menu returns to its previous layer. Esc clears an approach, route or selected foe before it opens pause. Leaving a pack requires movement.

## Implementation and tests

The editable interface lives in `Source/Priston`. `Atlas.h` stores presentation state. `AtlasInput.cpp` owns the modal stack and `AtlasOptions.cpp` validates versioned preferences. `AtlasCanvas.cpp` draws and measures the same runtime typeface at display size. The hit list is rebuilt from the rectangles that the current Canvas draws. Pointer coordinates go through `LocalPixel` once. The retained UCanvas path draws both world labels and panels, with SlateCore supplying the font data. There is no second widget tree or scene capture for menus.

`MarketHUD.cpp` draws the street. `Astrolabe.cpp` draws the ribbon and portrait. `TownChart.cpp` shares a terrain survey between the round compass and area chart. World centimetres project to east on screen X and north on negative screen Y. A leader line keeps the true survey coordinate when pins collide. `TradeHUD.cpp`, `WindbellHUD.cpp` and `PlayerPicker.cpp` read the gameplay owners. The purse, supplies, clothes and sunstone stay in `UWaylightSession`. Hunt XP, earnings and field counts stay in `UWindbellHunt`. The audio subsystem owns volume preferences. Artwork credits and regeneration details are in [ASSETS.md](../ASSETS.md).

Run the normal [development checks](DEVELOPMENT.md#verify-a-change) as well as these commands from the project root. Each additional check uses a fresh user directory inside the macOS app container. Logs, captures, settings and calendar data remain separate from normal play. Set `PRISTON_APP` to test an alternative local bundle.

```sh
./Scripts/mac.sh build
./Scripts/mac.sh package
./Scripts/mac.sh tour -RenderOffScreen -NoSound
./Scripts/test_interface.sh controls
PRISTON_TOUR_SIZE=1280x720 ./Scripts/test_interface.sh maximum
PRISTON_TOUR_SIZE=1600x900 ./Scripts/test_interface.sh journey
./Scripts/test_interface.sh quick
./Scripts/test_interface.sh viewport
./Scripts/test_interface.sh retina
./Scripts/test_interface.sh pointerjourney
./Scripts/test_interface.sh cycles
./Scripts/test_interface.sh malformed
./Scripts/test_interface.sh unwritable
./Scripts/test_interface.sh edge
./Scripts/test_interface.sh window
PRISTON_TOUR_SIZE=2560x1440 ./Scripts/test_interface.sh profile
```

The development-only `AtlasCheck.cpp` driver runs outside `-PristonTour`. It exercises the controller while world timers are stopped. The controls check covers page bounds, pause, focus, settings persistence, preview, cancellation, purse and overflow guards. The journey walks to the services, crosses the cart boundary, hunts and checks the return. Quick starts a fresh direct-entry session. Minimal is for a separate cook without local characters, speech or monster models. Window takes in-game captures and logs keys while you operate the actual window. Close that window through Quit. The observer is off in ordinary play.

Viewport injects button and wheel events into the packaged Slate scene viewport at its current geometry. It clears the controller cursor override so coordinate conversion, hit-testing and scroll routing run together. Retina repeats that test in a visible window at the screen’s actual backing scale. Pointerjourney routes the full shopping trip through the same viewport calls. Neither test drives a hardware mouse or trackpad. Use window for a hands-on run. Cycles opens and closes pause, bag, settings and map forty times. Malformed supplies an invalid preference record. Unwritable blocks a settings write inside the temporary directory to exercise the warning.

Edge starts with the ordinary quick journey, then stages a retreat, both harvests, Starfall going out of range and East Bell recovery. It changes test positions and sets health to one for the defeat check. Use journey or quick to assess the unassisted trip. Edge uses a fixed simulation step for the short charge window.

Film records game-only BGRA frames, sample positions and the master mix in the isolated Saved folder. Profile skips capture. `AtlasTime` records context, elapsed frame interval, game thread, render thread, GPU, Canvas submission in milliseconds and RHI draw calls. GPU samples can be delayed or unavailable. `AtlasMemory` periodically reports object count, textures and process memory. Compare equal hardware, scene, resolution, graphics and power state with other builds and recorders stopped.
