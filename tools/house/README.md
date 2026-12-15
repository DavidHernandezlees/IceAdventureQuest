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

The new 24 models use the custom PNG format. Their five views are already included. To rebake the artwork on a development machine, compile `tools/house/modern.cpp` with C++17 and optimization enabled, install Pillow for Python and run `python tools/house/bake_modern.py PATH_TO_RENDERER`. Review the generated catalog and images together before committing them.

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

Use orthographic projection for all pictures. Each diagonal uses a 35.264° elevation with camera up pointing toward world +Z. Keep the model fixed between renders. The game selects a picture based on the corner, rotation and mirror setting. Existing three-image custom entries use mirrored art for the two missing angles until you import all five pictures. Custom art gets palette tints for the two additional finishes. The built-in toy assets are rendered separately in all three finishes by `tools/render_interior.py`.

## Ship an update

Save the entry, review the changes to `content/house.json` and any new images in `Resources/interior/custom/`, then rebuild and test the APK. CMake regenerates the C++ catalog from the manifest during the usual build. Room and furniture IDs are append-only so saved layouts, purchases, and coin balances survive updates. The editor keeps published placement types fixed. Change the finish or geometry of an existing room with care because it also changes how saved furniture fits.

On Windows, build the playhouse preview with `gradlew.bat -PhousePreview :app:assembleDebug`. For an in-place update, Android requires the same signing key as the installed APK.

To try a new entry on Android, open **Pet home → House plan** and tap the new room. Select **All furniture** to find a new piece, place it, turn it using **Rotate**, compare the two corner views, and reopen the room to verify its save.
