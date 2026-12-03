# Ice Adventure Quest

The online game backend uses Node.js, Express and MySQL. [Backend setup and API](backend/README.md).

An editable Cocos2d-x 3.17.2 reconstruction of Ice Adventure Quest for Android and Windows. The penguin loading screen opens the animated title. Press **Play** to begin level 1. After your first win, Play opens the scrolling level map. Progress, stars and best scores are stored under the existing original-campaign keys.

## Screens and backgrounds

| Screen | Source from the supplied Android v2.3 game |
| --- | --- |
| Loading | `Resources/dialog/SplashScene.csb` uses `images/background/loading.jpg` and its own progress bar. |
| Title | `Classes/MainMenuScene.cpp` plays the Spine cover in `Resources/spine/fengmian_logo.*`. The Play button comes from `Resources/dialog/FirstScene_0.csb`. |
| Map | `Resources/dialog/LevelSelectScene.csb` supplies the base, four scrolling sections and their level-marker positions. |
| Board | `Classes/GameScene.cpp` loads `Resources/dialog/GameScene.csb`. `gameUI::boardBackground` selects the backdrop using the source level number. |
| Tutorial and results | The hand, instructions, pause, win and loss panels use the corresponding Cocos Studio files under `Resources/dialog/`. |

## Play the campaign

Swipe between adjacent gems or tap two neighboring gems. Level 1 opens with the authored 7 × 7 board, 18 moves and a goal of 20 blue pieces. The hand demonstrates the first swap. Follow the gesture or skip the instruction. The three star thresholds are 20,000, 30,000 and 40,000 points.

A valid swap can set off several matches. Four in a line produces a blue-and-yellow rocket pointing along the row or column it clears. The rocket still matches the color of the gems that formed it. A T or L produces a bomb, and five in a line produces a rainbow. Swapping adjacent special pieces combines their effects. Later boards introduce portals, boxes, jars, bears, ice and cages, covered items, floors to paint, and pieces to deliver to marked exits. Goal counters update as pieces are collected. The result is decided once the board settles, so a final-move cascade can win.

After a move-limited win, the penguin rides in as existing power-ups fire. Each unused move sends a star from the counter to the board and charges one new power-up. Rockets clear their lines, bombs clear their neighbors, and the resulting cascades add to the score. Skip opens the same result with the same rewards.

The Android debug build with `-PbonusPreview` installs as **Ice Adventure Quest - Rocket Preview** alongside the house preview. To copy the house preview's progress on Windows, install the new APK, connect the device with ADB, and run `transfer-interior-preview.cmd /bonus` before opening the new game.

The arc around the move counter fills with score. At each of the level’s three thresholds a star lights up. The victory screen collects the earned stars after the remaining-move bonus. Build the separate **Stars & Boosters** Android preview with `-PstarsPreview`. To bring a Rocket Preview save into it, install both APKs and run `transfer-interior-preview.cmd /stars` before starting the new preview.

The source archive includes all 3,380 numbered definitions from the supplied resources. The trail map unlocks the next **enabled** definition and displays its original number. Main levels 1–82 are playable in sequence. Level 39 introduces four flying planes. When a plane fires, it hits its neighbors and flies to a target.

| Original folder | Definitions included | Enabled in the map |
| --- | ---: | ---: |
| `Resources/level` | 3,000 | 945 |
| `Resources/level2` | 80 | 1 |
| `Resources/level3` | 300 | 5 |
| **Total** | **3,380** | **951** |

The enabled levels use the supplied layouts, goals, move limits, color weights and score thresholds. The 2,429 other definitions need additional piece behavior, secondary layers, directional or conveyor cells, or linked boards. The reference for the recovered rules was the supplied Android game version 2.3. The goal classifier, ordered collection, result ordering and star comparisons come from its compiled rules. Match combinations, plane target selection and combinations, refill, shuffle, obstacle damage and some score awards are reconstructed.

## Map rewards, shop and pets

Open the map from the pause menu or from the title after clearing level 1. The map keeps your scroll position when you close a feature.

| Button | What you can do |
| --- | --- |
| Design | Drag furniture from the catalog or tap it to preview a style. Room styles offers five backdrops and optional furnished layouts. Apply a backdrop alone to keep your arrangement. |
| Daily bonus | Starting at level 5, claim once per local calendar day. The seven days give 100 coins, a hammer, a stripe, 300 coins, a bomb, a rainbow and 500 coins. Missing a day restarts the sequence. |
| Watch Video | On Android, finish a rewarded ad to receive 100 coins. The next reward becomes available one hour later. |
| Shop | Buy food, soap and board boosters with earned coins under **Supplies**. The two one-time Play bundles include gold plus hammers, stripes and bombs. The coin counter’s **+** opens the six coin packs. |
| Pets | Open the pet room at level 6. The other four penguins open at map levels 31, 61, 91 and 121. Feed and wash them to earn smiles. Leveling up unlocks additional headwear. Tap the dress button to cycle accessories. |

The **Pet home** button above Pets opens the penguin’s timber shelter. Your selected pet idles on the floor wearing its equipped hat. **Other corner** moves the camera to the diagonally opposite corner. **First corner** returns to the entrance view. The two views share the same layout and keep their own zoom and pan during the visit. **House plan** shows four rectangular rooms from above: the den, sleeping nook, fish kitchen and lookout. The fish kitchen and lookout share a short L-shaped passage. Maintainers can make detached or overlapping rooms, resize them, or author additional hallways in Playhouse Studio. Tap a room to enter it, or drag a toy from the shelf into it. Pinch, scroll the mouse wheel or use + and − to zoom from 75% to 250%. Drag empty space while zoomed in to pan. Tap the zoom percentage to fit the view.

**All furniture** includes 24 toys and furnishings, including a canvas tent, bear chair, rainbow bed, daisy rug, puppet theatre and penguin plush. Each room holds up to 24 pieces. Peach is free. Buying a Mint or Berry finish unlocks it across the house, and Berry opens at map level 5. The placement outline turns red when a piece overlaps furniture or blocks a door. Rugs go under furniture. Select a piece and tap **Rotate** to turn it clockwise in 90° steps. **Flip** mirrors it independently. A rug or freestanding piece turns about its floor anchor. A wall-mounted piece moves to the next wall and faces inward. If a turn would block a door or another piece, drag it into an open spot to finish. Both corners and the house plan share the saved orientation. **Room styles** previews five wallpapers using the winter paintings from the puzzle stages. Choose Snow Harbor, Aurora Watch, Sunset Trail, Frozen River or Snowy Pines. Each also has an optional furnished layout. The room saves offline. The 1.9.4 penguin home preview updates the earlier playhouse previews in place. Room IDs and saved purchases carry over. Furniture positions follow the new floor outlines.

Maintainers can add rooms, import furniture and set finish prices in the offline desktop editor. Open `edit-house.cmd` in the project folder. [Playhouse Studio guide](tools/house/README.md).

The distributed Winter Village preview installs alongside the 1.7.0 preview. On Windows, install both APKs on the same Android device or emulator, then run `transfer-interior-preview.cmd` before playing the new preview. It copies the level preferences and wallet (including all four layouts) over ADB and checks the copied bytes. It stops if the destination already has a save.

A new wallet starts with 1,000 coins, three hammers, one cross blast, three bombs and one rainbow. The four buttons beside the penguin show your saved counts. After the tutorial, tap a button and then a tile. The hammer hits a tile or breakable obstacle, the cross clears the row and column, the bomb hits a 3 × 3 area and the rainbow clears a color. Using one costs no move. Tap an empty slot to buy one use for 100 game coins. The purchase screen shows the price before you spend. Pet supplies, the smile meter and equipped headwear are saved between sessions. Supply prices and pet-care gains are reconstruction choices.

### Android store configuration

Debug builds use Google’s rewarded test ad. For a release, set `admobAppId` and `rewardedAdUnitId` in your local Gradle properties and configure privacy messages in AdMob. The video screen offers privacy options where required. The ad reward is delivered by the SDK’s earned-reward callback.

To test paid items on Google Play, configure the app package `com.iceadventurequest.frosttrail`, copy its base64 licensing public key into the Gradle property `playBillingPublicKey`, and activate these one-time products in Play Console. Provide a backwards-compatible **Buy** option for each. Prices come from Play in the player’s currency.

| Play products | Contents |
| --- | --- |
| `pay_gems500`, `pay_gems2800`, `pay_gems6000`, `pay_gems20000`, `pay_gems40000`, `pay_gems100000` | Repeatable coin packs in the amounts shown in their IDs |
| `pay_onetime_1` | 500 coins and one of each of the first three boosters |
| `pay_onetime_2` | 2,800 coins and five of each of the first three boosters |

This implementation verifies Play signatures locally and records the purchase token with its reward before acknowledging or consuming it. A publisher backend can add server-side verification and cross-device wallet sync. The coin-priced supplies shop works offline on Android and Windows.

## Edit and build for Android on Windows 11

1. Extract the ZIP to a short path, for example `C:\src\IceAdventureQuest`. Open the folder containing `settings.gradle` in **Android Studio**. You can edit the same folder in VS Code.
2. Install a 64-bit **JDK 21** and select it as the Gradle JDK in Android Studio. For the terminal scripts, set `JAVA_HOME` to the JDK folder or put its `bin` directory on PATH.
3. From a PowerShell terminal in the project folder, run `.\setup-android.cmd`. It locates or installs the Android SDK command-line tools and requests the components below. Accept the SDK licenses when prompted. The first setup and dependency download need an internet connection.
4. Connect an unlocked Android phone with USB debugging enabled, and authorize the computer on the phone. Click **Run** with the **app** configuration in Android Studio, or run `.\run-android.cmd` in the terminal. The script chooses the connected device's ABI, builds, installs and starts the game.

| Component | Version used |
| --- | --- |
| Cocos2d-x | 3.17.2, engine source and platform libraries bundled |
| Gradle wrapper / Android Gradle Plugin | 8.9 / 8.7.3 |
| Android compile SDK / Build Tools | 35 / 34.0.0 |
| Android NDK / CMake | 19.2.5345600 (r19c) / 3.22.1 |
| Android minimum / target API | 23 / 28 |

Build a multi-ABI APK without a connected device with this command.

```powershell
.\gradlew.bat :app:assembleDebug -PresourcePreview
```

The result is `proj.android\app\build\outputs\apk\debug\app-debug.apk`. Add `-PgameAbi=arm64-v8a` for a smaller ARM64-only build. For an emulator, select a system image that advertises ARM64, ARMv7 or 32-bit x86. A 64-bit x86-only image needs different native libraries. For multiple connected devices, set `ANDROID_SERIAL` to the desired serial before running the script.

## Build the Windows desktop version

Install **Visual Studio 2022** with **Desktop development with C++**, MSVC v143 x86/x64 build tools, a Windows SDK and **C++ CMake tools for Windows**. Then launch the project from its root folder.

```powershell
.\run-windows.cmd
```

The script configures the **Win32** target, builds Release, copies the resources and runtime DLLs, and launches the game. Use the mouse to click two neighboring gems or drag between them. The generated solution is in `build-win32\`.

## Edit the game

| File or directory | Purpose |
| --- | --- |
| `Classes/LevelRules.cpp` | Original target classifier, ordered goal credit, turn limits, end conditions and star thresholds |
| `Classes/OriginalLevel.cpp` | Decode the original packed level files and identify supported mechanics |
| `Classes/OriginalBoard.cpp` | Opening layouts, blockers, floor layers, gravity, portals and deliveries |
| `Classes/Puzzle.cpp` | Legal swaps, match grouping, combinations, cascades, refills, shuffling and score |
| `Resources/original-index.txt` | Enabled paths in campaign order. A path identifies a stage across folders with overlapping numbers. |
| `Resources/campaign.json` | Prototype board data retained for the standalone regression tests |
| `Classes/GameScene.cpp` | Board drawing, controls, hints, animations and result display |
| `Classes/MainMenuScene.cpp` and `Classes/Interface.cpp` | Animated title, scrolling level map, progress storage, fonts, audio and translations |
| `Resources/art`, `Resources/music` and `Resources/text` | Individual assets and English, Japanese, Simplified Chinese and Traditional Chinese UI strings |

After adding a mechanic, update the decoder and gameplay together. The `index_original` tool reads one asset path per line from standard input and prints the enabled paths to standard output. Run it from the project root. Order the input by folder and then numeric level number. Omission reasons are printed to standard error. The game loads the index at startup.

## Run the rules tests

From the project root on Windows with Visual Studio C++ and CMake installed, or on Linux with a C++14 compiler and CMake, run the following commands.

```sh
cmake -S tests -B build-rules
cmake --build build-rules --config Release
ctest --test-dir build-rules -C Release --output-on-failure
```

The original-campaign test checks the opening tutorial swap, scoring, duplicate goal order, last-turn and timed outcomes, obstacle hits, drops, layered floors, portals and the victory bonus. It runs two seeded attempts per enabled definition through a win or loss. The custom-campaign test runs six attempts per stage. The tests exercise game rules independently of the graphical client. To check a generated APK against every file in the project resource tree, run `python tests/check_resource_apk.py proj.android/app/build/outputs/apk/debug/app-debug.apk` from the project root. Windows desktop execution still requires testing on Windows.

Bundled engine and component notices are in `engine/licenses/`.
