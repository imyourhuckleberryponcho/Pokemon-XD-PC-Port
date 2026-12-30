# Build a room from scratch

New to Mod Tools? Open **Help > Getting started** to jump to a room, a model, the species wizard, a starter script or the package checker. The guide opens automatically for new profiles and can be dismissed without leaving a project.

Open **Mod Tools → Room Builder** with your game disc selected. For a first try, choose **Furnish a room**, click **Bookcase**, then click near the back wall on the grid. The preview updates as you place it. Press **Esc** to stop placing copies.

Choose **Start drawing** for a custom outline or **Edit example** to explore a furnished reading room. Each design gets a unique room ID in the top bar. You can change it before saving. Each saved room is a separate local mod.

1. Choose **Draw floor**. Click each corner in order, then click the first point or **Close outline**. The perimeter becomes walls. The outline must not cross itself. **Snap** sets grid spacing. Use **−** and **+** to change the scale.
2. Choose **Wall** and click two endpoints for each interior partition. For a passage, leave a gap between two partitions.
3. Choose **Door** and click an outside wall at least 18 units long. The first opening (marked by a gold ring inside the room) sets the starting position. Drag its center to move it. Select a door and use **Door destination** under the preview to keep the original Agate house exit, open the Orre world map, or search the disc catalog by room name or ID. Each opening can lead somewhere different. **Start player here** moves your starting point to the selected door. Both changes support Undo and Redo.
4. Pick a piece under **Furniture** and click to place copies. The plan shows approximate footprints. **Select / move** lets you drag corners, partitions and pieces. Pick overlapping objects from the list under the preview. **R** turns furniture by 90 degrees, **Delete** removes the selection, **Esc** cancels a tool. Use **Undo** and **Redo** to revisit edits.
5. Check the textured preview as you work. Enable **Live view** to render the room in game. Drag the preview to orbit. Choose **Walk** to check clearances. Click the plan to set your start and use WASD, the arrow keys or the left stick to move the blue marker. **Play** launches the game on a temporary card from that spot, even before saving. In **Build**, Play starts at the entrance. Press Esc to return from Walk to Build.

Turn on **Collision** to see the walkable floor, barriers in red and exits in blue. Walk uses a player-sized marker and the generated collision map. Furniture footprint warnings are approximate. Check tight passages with the actual character in Play.
6. **Save room** writes the room, floor and mod files. Return with **Back** and pick a room under **Saved rooms** to continue editing. Adding a route into the new room from an existing town is a separate [world connection](rooms.md) step.

## Arrange furniture in either view

- With a piece selected for placement, click the floor plan or the 3D preview. The ring in the preview marks the snapped floor position. Right-drag to orbit.
- Choose **Select / move** and move the pointer over the 3D preview. Drag a round marker to move a piece across the floor. With **Live view** active, the game moves existing furniture as you drag it. Turning and resizing also update in place. You can also place and delete furniture, change walls and doors, close a new outline, and undo or redo edits in the same preview. Finish both endpoints of a wall to see it. Invalid or incomplete layouts stay out of the running game until corrected. The editor checks collision locally as you build. Choose **Play** to test the new collision with the character.

  Live view sends large maps in chunks. Crossing 64 pieces or 16 MiB no longer triggers a restart. Very large rooms still depend on game memory, and map patches or models the game cannot match may require a reload.
- Shift-click additional pieces on the plan, their markers in the preview or their rows in the furniture list. Shift-click again to remove a piece from the selection. Drag any selected piece to move the group. **R** rotates around the active piece. **Delete** removes the group. **Duplicate** (Ctrl+D) makes a nearby copy and selects it. Undo restores the whole edit.
- **Smart snap** lines up the centers of nearby furniture while dragging. Turn it off to use just the grid. Check for overlaps before playing.
- **Eyedropper** (I) takes the active furniture piece as a brush. It keeps the original height, scale, rotation and collision settings. Click to stamp copies. Press **Esc** to finish.
- To reuse a texture, open **Asset browser**, select **Textures**, choose the source slot and use **Copy current surface**. Choose a destination to copy the crop, size, tint and orientation.

## Recover a draft

After an edit, pause for about two seconds and look for **Draft backed up**. Room Builder keeps one local recovery file separate from your mods. It includes unfinished drawing strokes and imported parts. It does not keep the undo history. If the launcher closes unexpectedly, choose **Recover draft** on the room home screen. If the original room changed on disk, recovery uses a separate name.

Saving the recovered room or explicitly discarding it clears the draft. If an earlier draft is still waiting when you start another room, automatic backup pauses to protect it. Return to the home screen to recover or discard it. If backup fails, save your work manually.

## Test a connection

Start with entrance 0. The catalog includes scenery and special event rooms, and the editor cannot verify that every entrance is walkable. Use **Play** and walk through each opening. Verify that the player appears in a safe spot. A disc destination changes only the outgoing route.

### Reuse furniture groups

Shift-click the pieces in the floor plan, open **Furniture groups**, give your selection a name and choose **Save group**. The last selected piece anchors the group. The local library stores the arrangement and any imported models it uses. Pick a saved group in another room, press **R** to rotate and click to place copies. **Esc** ends placement. Each placement takes one undo step. Placed furniture stays editable independently. Saving another group requires a new name. Groups support up to 128 pieces and 64 MiB of imported models.

### Connect rooms and share the project

Save two standalone Room Builder projects. Open the first and choose **Room graph** beside **Play**. Drag a door from the left card onto a saved room on the right, or select the two in order. The line shows the proposed route. Use **Arrival door** to pick an opening by its coordinates. Leave **Return through this door** checked if you want to walk back. Choose **Create linked project** to save the connection as a new project. The originals stay available. You can also select a door in the floor plan and choose **Connect in room graph...**.

To connect two secondary rooms, choose the first under **Departure room**. Its doors appear on the left. Drag an unused door to the second room, choose an arrival door and confirm. A return route uses that arrival door for the trip back. Check for an existing exit before replacing one. Use the latest linked project for subsequent edits and exports. Saving a standalone destination updates its contents while preserving the project's extra routes.

For a second route, stay in the linked project. Select a different door in the primary room and repeat the steps with another saved project. Choose a separate arrival door for each return route. Walk out through each exit and back, checking that you arrive beside the door you used.

In **Check and pack**, filter the list by project name or ID and choose the most recent linked project. Run **Check this mod**, resolve any errors, then choose **Pack for sharing...**. To try the ZIP on another profile, open **Mods**, add the ZIP and enable the project. The original authoring folders are unnecessary for the linked layouts and imported materials.

Select a room problem in the report and choose **Show finding folder** to find its files. Missing imports, broken local entrances and conflicting edits to generated destinations block export. Missing or stale authoring sources produce warnings. A saved copy can still work on another computer. Unused or duplicate imports appear as notes. Review references before removing anything. For checks against built-in destinations, set up the game disc and play each route.

Edit the primary room in the linked project. To change a destination, open its standalone Room Builder project and choose **Save room**. The builder updates the layout, materials, furniture, effects and used imports in every connected project in this profile. Return routes stay connected when you move the arrival door or change the start door. Check the save message. If you remove the connected door, block the arrival or edit the generated room outside the builder, the last working version is kept. Restore the opening or link the door again. Reopen a project already open in another window before testing.

Link records live in the local settings folder under `room_builder_links`. Older projects and installed ZIPs have no authoring links. Link their doors again to follow local destination edits. Repack the ZIP to distribute changes. Scripts and independently authored objects stay with the original projects.

### Review unused imports

Choose **Check and pack** and **Check this mod**. Open **Review unused and duplicate imports**. Only unreferenced imports certified by the checker can be selected. A duplicate that is still used stays in place. Scripts, alternate layouts, unresolved problems and backup references can disable cleanup.

Choose **Move selected to backup**. The tool checks the files again before moving them to the profile's `room_cleanup_backups` folder outside the mod. Check the project again to see backed-up files. Select a backup and choose **Restore selected**. An existing destination is never overwritten.

## Bring in a 3D model

Drop a GLB into an open room and click the floor to place it. For a .blend, FBX, OBJ or separate glTF file, install Blender first. The launcher runs Blender in the background with automatic script execution disabled. Use trusted files and keep external textures beside the source. Conversion exports the scene, so keep only the intended prop in it. Set BLENDER_EXECUTABLE to the full Blender executable path if automatic detection fails.

In **Models**, choose a base first. Use **Export Blender skeleton** to rig the custom mesh to that base, then choose **Choose mesh...** or drop the mesh. Match joint names, hierarchy and bind pose. Keep at most four weights per vertex. Map animation clips to base slots and check the preview before testing in battle. A static OBJ works as a prop. In Models, choose **Automatic rigging** to use a static mesh as an animated character with base motions.

## Place animated effects

Choose **Particle effects** in the building tools or asset browser. Search by effect, room, archive, particle file, or generator number. Try **Rising steam** from `M2_out`. Click a result to watch it, choose **Place effect**, then click inside the floor plan. Adjust **Height** and press **R** to turn the emitter. Click **Done** or press **Esc** when finished.

Purple markers show emitter positions. Use **Select / move** to drag them. You can also select an entry under **Placed effects** to adjust its height, rotate it, or delete it. Undo and redo include these edits. Saving stores references to the original disc files.

You can mix effects from different rooms. Place rising steam from `M2_out`, then search for smoke and place it beside the steam. Both stay in the room when you save and reopen it. **Browse effects** on a scene guide opens a linked generator when the archive contains one. The browser matches cutscene layouts to their original room when the generator IDs and positions agree. The crater arena also refers to IDs 8 and 9, which are absent from its particle file. The inspector flags those IDs.

Select an effect to preview it alone in the room. **End preview** brings back your placed effects. **Place effect** lets you click on the plan to put the emitter in the room. Previewing alone never changes the saved room.

With **Live view** on, the large viewport uses the game's particle renderer. Wait for the frame counter to start. Move or turn an emitter to update it in place. **Replay** restarts the generators, including one-shot effects. **Slow motion** restarts playback at quarter speed to inspect short flashes. It does not change the saved room. Some single bursts, such as `ending_seinaru` #31, use a random emission rate and can need several replays. Changing particle banks, furniture or walls keeps the session running. **End preview** restores the placed effects.

**Placed effects** shows the total number of emitters. You can continue placing effects past 256 and combine more than 31 banks. Room Builder adds another bank automatically for every 64 placements from the same source. For example, 65 steam emitters from one file and smoke from a second file use three banks. Each bank needs memory for its particle file. Dense effects such as smoke plumes can use extra graphics memory automatically. Check the busiest part of the room in **Play** from the player's camera. Long-lived particles can take several seconds to build up and slow the game down.

The small browser sample and the view shown while loading or with Live view off are approximations. Use **Play** to check the player camera and room entry. See [room effects](room-format.md#effects).

## Browse the disc

Choose **Asset browser** in a new or reopened design. The first visit indexes room maps in the background. **Starter picks** shows a small selection of named pieces. Clear it, select a source room or search to see the wider library. The browser reads the selected disc locally and saves references to game assets. The original furniture shortcuts remain under **Back to building**.

- **Props** lists model joint trees. A card may show one object, a whole room, an effect or several connected parts. Hover over it to see the original disc IDs. Use **All categories** to narrow results, then combine search terms in any order. Try `agate chair`, `couch`, or **Textures** → **Wood** with `floor`. Category counts follow the room, tab and search. Selecting a category opens the full catalogue for that category. Repeated variants remain available on later pages.
- The US disc catalogue uses English labels inferred from previews and geometry, with selected items checked by hand. Shared parts, effects and packed sheets can be ambiguous. Check the preview before placing a piece. Choose **Rename** in the preview to give any entry a searchable local name. **Reset** restores the default. Choose a room or search by archive name and ID, for example `M3_houseD_1F M0 J32`. The page number is editable. The game has no descriptive name for most joints.
- Click a card to inspect it, drag its large preview to orbit, then click the plan to place copies. Alternatively drag the card directly onto the plan. **R** rotates. Set **Scale** and **Collision** before placing, or select a placed object to change it. **Box** blocks a bounding rectangle, **Mesh** uses triangles, and **None** leaves the piece decorative. The plan shows approximate footprints. Check actual size and clearance in game.
- **Textures** offers the original material and UV region of each compatible mesh. **Full images** shows the source pictures, including separate layers of animated and multi-textured meshes. Repeated references to the same image and palette are grouped within a room. Use this view when an original material cannot be tiled. Drag a rectangle in the large image preview to crop a sheet. Double-click to reset.
- Choose floor, wall, trim, exterior, ceiling or doorstep and click **Apply texture**. Dragging a swatch to the plan applies it to the chosen slot throughout the room. **Show ceiling** toggles the editor cutaway. **Remove ceiling** deletes it from the design.
- **Browse source room** filters the current type of asset to its room of origin. **Find similar** searches for the catalog name across rooms. Similar names can include different models. Choose **Clear filters** to remove the search, category and room filters.
- Right-click a card to toggle **Favorites**. **Recent** remembers the last 32 choices. These lists are local to your settings. Imported entries are available when the design holds the corresponding file.
- **Import asset...** or a file drop into an open room adds an embedded triangle model or a PNG up to 1024 × 1024 (16 MiB per file). Only used files are required in the saved room's `parts` folder. Give the game time to test large designs. A room still has the game's model and memory limits. Unsupported pieces can be undone or deleted.

# Give the visitor a gift

Open **Mod Tools → Room Builder → Edit a game room**. Pick **Create gift mod** once. This makes a local visitor-gift folder with a Super Potion script. If it already exists, select it from **Local mod**.

1. Load `M3_out` (Agate Village) from your disc. Turn on **Walkable floor**. Use the view sliders, or rotate with the right mouse button, pan with the middle button and zoom with the wheel. Move the center onto a path.
2. **Add person**, select the visitor and drag the marker to the path. With a controller, change x and z under Properties and use **Snap to floor**. **Focus** centers on the selection. The visitor uses `visitor_gift`. **Add chest** makes a separate gift with its own flag.
3. **Save** writes the room's objects and adds required gift and chest flags to the mod. A backup of each replaced file goes beside the mod folder. If you change a file elsewhere, revert and reload before saving again.
4. Switch to **Script Lab** with a shoulder button. Choose `gift`, **Open or create**, then **Run all** (F5 or the controller button shown on the command). Select a test case to inspect its message, changed values and call history. A normal visit adds one Super Potion and sets the flag. A full bag leaves the gift available. Returning after taking it displays a reminder and gives no second item. Open **API reference** beside **Test result** to search the supported functions and copy an example. Edit the message, run again, and save the script. Use **Check and pack** before playing.

The preview uses static disc geometry and approximate materials. It omits live effects, animated water and modded map geometry. The lab exercises a small set of item and flag calls with temporary data. Check the actual placement and dialogue in game. See [room objects](story-objects.md) and [scripts](story-scripts.md).

## Build a visual event in Script Lab

Select a local project. Enter a new script name and choose **Open or create**. The gift example also opens in **Visual event**. Use **Add step** to insert dialogue, set or check a mod flag, start a battle, check the last battle's result, or give an item. Select a card and use **Step** to change its fields or choose where each connection goes. Use **Set as start** to choose the first step. A connection marked **End** returns from the story function.

Choose **Run all** to test with temporary data. Click a line number in **Run history** to highlight its step. For a battle result branch, choose the simulated previous battle in the test setup. A start battle step queues the battle when the function returns. Use a separate event to check the result after the battle ends.

**Save** writes the visual event and its generated Luau to the same `.luau` file, enables project scripts, and declares the mod flags used by the graph. Use the `story_function` name for a person's `talk_lua` or a zone's `run_lua`. **Luau source** shows the generated script. Editing the generated source by hand makes it a custom script that you can continue editing in the source view.
