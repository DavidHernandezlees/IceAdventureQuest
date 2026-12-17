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

A valid swap can set off several matches. Four in a line produces a rocket in the color of those gems. Match the rocket with its color to clear the row or column it points along. Tap it to see which direction it clears. A T or L produces a bomb, and five in a line produces a rainbow. Swapping adjacent special pieces combines their effects. Later boards introduce portals, boxes, jars, bears, ice and cages, covered items, floors to paint, and pieces to deliver to marked exits. Goal counters update as pieces are collected. The result is decided once the board settles, so a final-move cascade can win.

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
| Pet home | Swipe through the circular room previews and tap the center to enter. Locked rooms show the level to clear. |
| Daily bonus | Starting at level 5, claim once per local calendar day. The seven days give 100 coins, a hammer, a stripe, 300 coins, a bomb, a rainbow and 500 coins. Today’s prize is visible while future gifts stay wrapped. After collection a check appears and the button counts down to local midnight. Missing a day restarts the sequence. |
| Watch Video | In the Android AdMob build, finish a rewarded ad to receive 100 coins. The next reward becomes available one hour later. |
| Shop | Buy food, soap and board boosters with earned coins under **Supplies**. The two one-time Play bundles include gold plus hammers, stripes and bombs. The coin counter’s **+** opens the six coin packs. |
| Pets | Open the pet room at level 6. The other four penguins open at map levels 31, 61, 91 and 121. Feed and wash them to earn smiles. Leveling up unlocks additional headwear. Tap the dress button to cycle accessories. |

### Pet Home 1.11.0

Select **Pet home** above Pets on the campaign map. The House Plan centers the selected room on the screen. The color previews show each room’s saved furniture against a blurred grayscale front view of the starter Lounge in Natural oak. The backdrop stays separate from your saved rooms. A gold rim marks the selected room. Swipe horizontally or tap the arrows to center a room. Tap the center or **Enter room** to open it. The lounge opens first. Each padlock shows the level to clear.

| Room | Opens after | Starter furniture |
| --- | --- | --- |
| Lounge | Available immediately | Cloud sofa, stone coffee table, fireplace |
| My Bedroom | Level 10 | Linen bed, nightstands, oak wardrobe |
| Right Lounge | Level 20 | TV console, sofa and reading chair |
| Kitchen | Level 30 | Island, oven, sink and refrigerator |
| Bathroom | Level 40 | Soaking tub, vanity and toilet |
| Dining Room | Level 50 | Six chairs and an oak table |
| Study Room | Level 60 | Bookshelf, workstation and reading chair |

Complete the listed level to open its room. Existing campaign wins count. No purchase is required. The house uses the next playable campaign level already stored by the game. Replays and losses cannot advance it. The separate Pets button still has its own level requirement.

The room opens in a fixed front view. Rugs, wall art, furniture surfaces and floor shadows follow the room camera as you move, turn or resize them. The floor, ceiling and side walls extend to fill the display around your furniture. The penguin stays in Pets.

Tap a piece to highlight its outline and open a small popup next to it. Tap a finish to preview it. Choose **Arrange** to resize, flip, rotate, copy or put away the piece, or select **Recommended** for matching furniture. Drag a piece to move it. The popup hides during the drag and reappears at the new position. Valid moves and adjustments to an existing piece save immediately. Close the popup and tap **Undo** to reverse one.

Tap a different piece to switch directly to it. Tap empty space, the close button or Android Back to dismiss the popup and discard an unconfirmed preview. Turning the phone keeps the selection and preview, repositions the popup and cancels any unfinished drag. Leaving Pet Home restores portrait mode.

Tap an empty wall or floor to see four suggestions and six wall finishes. **Wallpaper** lets you preview five free patterns or return to the original wall. **Room styles** lets you keep your layout or preview a furnished one. Opening a popup leaves the camera in place.

The **Furniture shop** has 48 pieces. Browse **All furniture** or choose **Recommended** for suggestions based on the room or the last spot you tapped. Pick a finish to see prices, ownership and level requirements. Peach is free. Berry becomes available at map level 5. Previewing a piece costs nothing. **Buy & use** spends coins once for that piece and finish, then unlocks it across the house. Undoing placement keeps the purchase.

To upgrade the starter Lounge with all eight Luxe finishes, keep the original layout. Choose **Gold silk** in **Wallpaper** and use **Luxe** on the sofa, both reading chairs, wool rug, stone table, lamp, both olive trees, print and fireplace. The eight finishes cost 160 coins each, or 1,280 coins in total. You can earn these coins through play. Applying a finish to a second copy is free.

Tap a card to preview a piece or drag it into the room. Move it up the floor to place it farther away, or down to bring it closer. Rugs fit under furniture. Drag artwork onto the back or side walls. A red highlight indicates a blocked position. Drop outside the picture to cancel. Each room holds up to 24 pieces.

The front camera cuts away the near wall and objects within 0.91 m of it. Choose **In room** in the shop and use **Next** to reach hidden pieces. Items outside the frame appear as translucent previews while selected. Drag one into the room to move it.

In **Room styles**, choose **Keep my layout** to change only the finish. **Furnished layout** stages the selected room again. Both keep your wallpaper. Review the preview before replacing your layout. The first four save IDs still represent the lounge, bedroom, kitchen and study. Unedited 1.9.9 and 1.10.0 layouts receive the new furniture. Customized layouts retain their pieces, finishes and saved coordinates, although changing the dimensions can move their physical positions.

Maintainers can add rooms, import furniture and set finish prices in the offline desktop editor. Open `edit-house.cmd` in the project folder. [Playhouse Studio guide](tools/house/README.md).

The distributed Winter Village preview installs alongside the 1.7.0 preview. On Windows, install both APKs on the same Android device or emulator, then run `transfer-interior-preview.cmd` before playing the new preview. It copies the level preferences and wallet (including all four layouts) over ADB and checks the copied bytes. It stops if the destination already has a save.

A new wallet starts with 1,000 coins, three hammers, one cross blast, three bombs and one rainbow. The four buttons beside the penguin show your saved counts. After the tutorial, tap a button and then a tile. The hammer hits a tile or breakable obstacle, the cross clears the row and column, the bomb hits a 3 × 3 area and the rainbow clears a color. Using one costs no move. Tap an empty slot to buy one use for 100 game coins. The purchase screen shows the price before you spend. Pet supplies, the smile meter and equipped headwear are saved between sessions. Supply prices and pet-care gains are reconstruction choices.

### Android store configuration

The standard Android build uses API 29 and keeps Play Billing. It hides **Watch Video** because the current Google Mobile Ads libraries require a newer compile SDK. To include rewarded ads, install Android SDK Platform 35 alongside Platform 29 and run `.\gradlew.bat :app:assembleDebug -PwithAdMob=true`. You can also set `withAdMob=true` in your local Gradle properties for Android Studio and `run-android.cmd`. This option compiles the app against API 35. Both builds keep minSdk 23 and targetSdk 28.

AdMob debug builds use Google’s rewarded test ad. For a release, set `admobAppId` and `rewardedAdUnitId` in your local Gradle properties and configure privacy messages in AdMob. The video screen offers privacy options where required. The ad reward is delivered by the SDK’s earned-reward callback.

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
4. Connect one unlocked Android phone with USB debugging enabled and authorize the computer. Run `.\run-android.cmd` in the terminal. It selects the device ABI, builds the standard debug APK (`com.iceadventurequest.frosttrail`) and checks the OBB name, size and SHA-256 against the APK. It then installs the APK, copies the matching OBB and starts the game. Any existing `.resources` preview stays separate. If several devices are connected, set `ANDROID_SERIAL` first.

| Component | Version used |
| --- | --- |
| Cocos2d-x | 3.17.2, engine source and platform libraries bundled |
| Gradle wrapper / Android Gradle Plugin | 8.9 / 8.7.3 |
| Android compile SDK / Build Tools | 29 / 34.0.0 |
| Android NDK / CMake | 19.2.5345600 (r19c) / 3.22.1 |
| Android minimum / target API | 23 / 28 |

### Android APK and game data

The normal Android build produces an APK with the program and a matching OBB with the contents of `Resources`. Install both files from the same build. To build for ARM64 without a connected device, run the following command.

```powershell
.\gradlew.bat :app:assembleDebug -PgameAbi=arm64-v8a
```

| File | Default debug output |
| --- | --- |
| Program | `proj.android\app\build\outputs\apk\debug\app-debug.apk` |
| Game data | `proj.android\app\build\outputs\obb\debug\main.27.com.iceadventurequest.frosttrail.obb` |

Omit `-PgameAbi=arm64-v8a` to include all supported ABIs. The OBB name uses the APK's version code and full application ID. For example, `-PresourcePreview` adds `.resources` to the app ID. Other previews also have their own IDs. Keep the OBB filename generated by Gradle.

Android Studio's **Run** button installs the APK only. To install the default pair manually with platform-tools on PATH, run these commands from the project folder.

```powershell
$out = "proj.android\app\build\outputs"
$id = "com.iceadventurequest.frosttrail"
$file = "main.27.$id.obb"
adb install -r "$out\apk\debug\app-debug.apk"
adb shell mkdir -p "/sdcard/Android/obb/$id"
adb push "$out\obb\debug\$file" "/sdcard/Android/obb/$id/$file"
```

Open the game after copying the OBB. The game checks its name, length and SHA-256 against the signed APK before Cocos starts. If verification fails, copy the matching file to the displayed folder and tap **Retry**. The game reads the archive directly without extracting it. Player saves stay in app storage. Use the same signing key for updates to an existing installation.

For a standalone APK or a self-contained app bundle, build with `-PembedGameAssets`. In this mode the APK contains the resources and ignores any installed OBB. The Windows build continues to use `Resources` directly.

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

The original-campaign test checks the opening tutorial swap, scoring, duplicate goal order, last-turn and timed outcomes, obstacle hits, drops, layered floors, portals and the victory bonus. It runs two seeded attempts per enabled definition through a win or loss. The custom-campaign test runs six attempts per stage. The tests exercise game rules independently of the graphical client. To check the APK and its OBB against every file in the project resource tree, run `python tests/check_resource_apk.py proj.android/app/build/outputs/apk/debug/app-debug.apk`. It finds the OBB beside the APK or in Gradle's OBB output. You can also pass the OBB path as the second argument. The same check supports standalone APKs. Windows desktop execution still requires testing on Windows.

Bundled engine and component notices are in `engine/licenses/`.
