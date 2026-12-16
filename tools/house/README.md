# Playhouse Studio

Playhouse Studio is the offline desktop content editor for Ice Adventure Quest maintainers. Players furnish their pet penguin’s home inside the game. The desktop editor changes the catalog shipped in the next build.

## Open the editor on Windows

The Windows x64 portable ZIP includes Python 3.10 and Tcl/Tk. Extract it, run `edit-house.cmd`, and select the game source folder containing `content/house.json`.

To use the source launcher with your own interpreter instead, follow these steps.

1. Open a checkout of the game source.
2. Install Python 3 with its Tcl/Tk component if it is missing.
3. Double-click `edit-house.cmd` in the project root. On macOS or Linux, run `python3 tools/house/editor.py` with Tk installed.

## Campaign unlocks

The lounge is always open. For every other room, **Level to clear** sets the campaign level the player must win. Use 0 for immediate access. The editor supports the contiguous campaign levels 1 through 82. The shipped rooms open at 10, 20, 30, 40, 50 and 60. Change the values in the editor and rebuild the game to apply them. Keep the published IDs in place to protect saved furniture.

## Overhead artwork and editable scene

The app uses overhead images for the house plan only. The 24 original models in `bake_portrait.py` occupy IDs 24–47. Blender renders them into two transparent 2048 × 1536 textures. The app positions each piece independently. The source IDs in `Classes/PortraitModels.inc` let a replacement imported through the editor use its own overhead art. The Android and Windows builds already include the baked textures in `Resources/interior/portrait`.

To refresh furniture, run `blender -b --factory-startup --python-exit-code 1 -P tools/house/bake_portrait.py` with Blender 4.3 or later. To regenerate the floor, light and shadow textures, install `@napi-rs/canvas` for Node.js and run `node tools/house/bake_surfaces.cjs`. Run both commands from the repository root.

To build an editable Blender scene of the seven shipped rectangular rooms, use the native placement rules to export the starter positions. These commands assume a single-configuration CMake generator.

```sh
cmake -S tests -B build-house -G Ninja
cmake --build build-house --target export_house
build-house/export_house build-house/layout.csv
blender -b --factory-startup --python-exit-code 1 -P tools/house/bake_portrait.py -- --house build-house/layout.csv build-house/PetHome.blend
```

The scene packs its floor textures and uses linked collections for repeated furniture. Changes made in Blender stay in that scene. Edit the generator or import custom pictures in the desktop editor to change the game art.

## Front camera artwork

The front camera uses one empty room render per room. Each 2048 x 2048 texture covers a 3072 x 4096 area of the camera projection. The original 1536 x 1280 frame stays centered horizontally. The extra floor, ceiling and side walls fill the remaining display as the phone rotates or the player hides the landscape panel. Keep the camera in `bake_walls.py`, the projection in `Classes/RoomProjection.h` and the wallpaper masks in `Classes/InteriorWallpaper.h` aligned.

Blender renders all 48 pieces from four directions. The original pieces use 180 pixels per metre and the modern collection uses 240. The packer groups the renders by direction, limits each texture to 2048 pixels per side and prepares a smaller catalog for the shop. The app releases unused furniture pages after a room change. Custom items without front renders use the imported top artwork. Additional rooms use the lounge background.

To regenerate the shipped views directly from the model sources, run these commands with Blender 4.3 and Node.js with `@napi-rs/canvas` installed. Keep intermediate files outside the game resources.

```sh
blender -b --factory-startup --python-exit-code 1 -P tools/house/bake_front.py -- build-house/front --catalog
blender -b --factory-startup --python-exit-code 1 -P tools/house/bake_walls.py -- build-house/front
node tools/house/pack_front.cjs build-house/front
```

Rebuild the empty backgrounds if any door, window or room dimension changes. Keep `Resources/interior/front` and `Classes/FrontSprites.inc` together when updating the artwork. The runtime reads only the packed textures and crop table.

## Add a room

Select **Rooms** and **Add new**, then choose a finish and set the dimensions. The five finishes are Natural oak, Linen, Walnut, Travertine and Soft sage. Width and depth are independent, from 0.25 to 100 metres. You can also drag the small square at the lower-right corner of the selected room's bounding box to resize it.

**Free position** uses the exact center X and Y in metres. X increases toward the right, Y toward the top. Negative coordinates, detached rooms, deliberate overlaps and multiple independent buildings are supported. Drag the selected room anywhere on the plan or type its coordinates. Select a covered room from the list. In the game's **House plan**, **Next room** brings each unlocked room to the front, including rooms hidden behind another.

**Attach to wall** connects to a chosen neighbor. Select the neighbor, its wall and the slide distance. Alternatively drag until the green outline previews a valid doorway. Moving a parent carries its attached rooms along. Switching to **Free position** keeps the current center. **Save to project** commits each change to the game catalog.

## Place windows and doors

Select a room and open **Windows and doors…**. Choose **Window** or **Exterior door**. Click near a wall on the room diagram, or enter a wall and an offset from its center in metres. Positive offsets go east on north and south walls and north on east and west walls. Click **Add** to create an opening. To move or remove one, first select its row. Click **Done**, then **Save to project**. Several openings can share a wall when their frames fit.

For two attached rooms, select the child room and set **Shared door shift (m)**. Zero centers the door on the shared section. Both sides move together. For a hallway, select **Hallways** and edit its **From wall**, **To wall**, and corresponding offsets. The diagrams show windows in blue and connecting doors in brown or cream. Exterior doors need clear space outdoors. The game shows the saved positions in both corner views and on the house plan, and keeps wall decorations clear of the windows and doors.

## Add a hallway

Select **Hallways → Add new…**. Choose the two rooms, a wall at each end, and a width. Door offsets are measured from the midpoint of the straight part of each wall. Positive offsets run east along north/south walls and north along east/west walls. The preview shows the passage and both door openings. **Automatic** finds a clear straight or bent route among the available options. **Straight** requires aligned, facing doors. **Horizontal first** and **Vertical first** choose the direction after leaving the first door. Width ranges from 1.02 to 10 metres and must fit both walls. Length follows the positions of the rooms. The route recalculates when a room moves.

For a working example, select **Study passage**. It connects the fish kitchen’s north wall to the lookout’s west wall. If a passage cannot clear a room or reach both doors, adjust the walls, offsets or room positions. **Delete hallway** removes just the passage and its doorways. Rooms can also share a doorway directly or stand alone.

Use the editor and game source from the same update. Earlier catalogs keep room IDs and furniture when opened. Save once, then rebuild. Furniture positions follow the new room outline, and a piece must fit the available floor before it can be placed.

## Add furniture

Select **Furniture → Add new…**. Enter a display name, floor footprint and height in metres, placement type, and prices for the Mint and Berry finishes. The Peach finish is free. Reuse a model from the artwork list, or select **Import 5 PNG views…** for a new design. The editor accepts a translation key in place of a display name. Add that key to the files in `Resources/text/` for localized labels.

For custom artwork, export the same model at the same scale to five transparent 320 × 320 PNGs. Each square spans 3.36 metres. Leave a transparent margin around the silhouette. Measure pixel coordinates from the top left.

| File prompt | Camera position | Floor-center anchor |
| --- | --- | --- |
| iso | Camera at (+1, −1, +1), looking at the origin | (160, 217) |
| top | Directly overhead, world +Y at the top | (160, 160) |
| reverse | Camera at (−1, +1, +1), looking at the origin | (160, 217) |
| ne | Camera at (+1, +1, +1), looking at the origin | (160, 217) |
| sw | Camera at (−1, −1, +1), looking at the origin | (160, 217) |

The editor retains its five-image import format for compatibility. The mobile game displays only the **top** picture, rotated and mirrored to match the saved placement. Keep the furniture centered on the same anchor when exporting a replacement. The two additional finish colors use tints for custom artwork.

## Ship an update

Save the entry, review the changes to `content/house.json` and any new images in `Resources/interior/custom/`, then rebuild and test the APK. CMake regenerates the C++ catalog from the manifest during the usual build. Room and furniture IDs are append-only so saved layouts, purchases, and coin balances survive updates. The editor keeps published placement types fixed. Change the finish or geometry of an existing room with care because it also changes how saved furniture fits.

On Windows, build the playhouse preview with `gradlew.bat -PhousePreview :app:assembleDebug`. Copy the matching OBB from `proj.android/app/build/outputs/obb/debug` to `Android/obb/com.iceadventurequest.frosttrail.chalet/` on the device before opening the preview. For an in-place update, Android requires the same signing key as the installed APK.

To try a new entry on Android, open **Pet home**, swipe to the new room and tap its center. Select **Furniture shop** and **All furniture** to find a new piece, place it, turn it using **Rotate**, check its placement on the plan, and reopen the room to verify its save.
