# Playhouse Studio

Playhouse Studio is the offline desktop content editor for Ice Adventure Quest maintainers. Players can furnish their own rooms inside the game. The desktop editor changes the catalog shipped in the next build.

## Open the editor on Windows

1. Open a checkout of the game source.
2. Install Python 3 with its Tcl/Tk component if it is missing.
3. Double-click `edit-house.cmd` in the project root. On macOS or Linux, run `python3 tools/house/editor.py` with Tk installed.

## Add a room

Select **Rooms → Add new…**. Choose a display name, width, depth, bay corner size, hallway wing, and default finish. The plan updates while you work. Each new room gets an entrance on its hallway side. **Save to project** appends it to the house. Existing players get the new room on their next app update.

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

To try a new entry on Android, open **Design → House plan** and tap the new room. Select **All furniture** to find a new piece, place it, turn it using **Rotate**, compare the two corner views, and reopen the room to verify its save.
