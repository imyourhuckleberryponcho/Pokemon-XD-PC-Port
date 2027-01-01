# Your own Pokemon model

The model library looks up names on the selected disc. Search for the displayed species name or the archive filename. Other archives keep their internal names. Use **Create or edit Pokémon** if you only need to change stats, moves or encounters.

**Share the recipe and your own artwork.** A converted PKX can include the original skeleton and animation data. Never upload it or the exported rig. Check and Pack reject loose PKX files. The player builds the model from their own disc.

Experimental desktop tool. You can fit your own creature to an existing skeleton, preview its movements and save it to a local mod. Start with your game disc set up in the launcher and a mod folder from [Add Pokemon, moves and items](add-pokemon-moves-items.md).

## Automatic rigging

1. Open **Mods → Mod Tools → Models** and choose a disc base with a similar stance and proportions. Start with a biped for a biped. The base supplies the skeleton, animation slots and battle motions.
2. Choose **Import → Mesh and rig → Automatic rigging** and drop your mesh, or choose **Choose mesh...**. You can also switch to automatic after a skeleton mismatch. GLB opens directly. An installed Blender handles .blend, OBJ, FBX and separate glTF files. Export only the intended character, in a neutral pose, without a floor, scene props or alternate bodies.
3. Review the result in **Fit and materials**. The tool stands the mesh on the ground at the middle of the base's body (a long tail does not count), fits its height, and gives every point up to four joints from the base surface and bones. A part of the base your creature does not have, such as a tail, is left out. From port 0.10.1: a skin made with an older version keeps its old weights until you convert the model again. For an existing skin, the tool uses the mesh in bind space and replaces the original weights. Your source file stays unchanged.
4. Inspect the skeleton using **Bones** and check several animation slots, especially attacks. To correct the facing direction or size, change yaw, pitch or scale. The tool calculates new weights when you apply the fit. Use **Test in battle** to check the result. Save with **Review and convert**.
5. If limbs fold together or parts stretch, try a closer base, spread overlapping limbs in the source, or use the manual workflow below for precise weights. Automatic mode uses base motions. To use your own clips with a compatible rig, choose **Match base skeleton**.

### Choosing and checking a skeleton

Choose **Find similar bases** to compare the proportions of your fitted mesh against animated Pokémon on the disc. The list uses archive names. A close shape can have a very different stance. Choose **Compare motions**, try a different suggestion, then compare again to see the current and previous bases together. The four columns show the same point in each motion cycle, sampled at 16 poses. An unavailable motion has no matching role on that base.

Use **Weight review** to select a joint and see which parts of the mesh it moves. Choose another joint as the destination, set the percentage of the selected influence to move, and apply the correction. For a local correction, turn on **Paint weights**, set the brush radius and drag on the mesh. Right-drag to rotate. The preview updates after each stroke. **Undo paint stroke** removes the last gesture. Finish fitting before painting. Reset painted weights before changing the fit.

Inspect **Deformation check** for each important motion. **Show flagged pose** jumps to the worst sampled frame. An edge that more than doubles in length or shrinks below 40% of its rest length triggers a warning. Inspect the result visually even when there are no warnings. The saved recipe includes the corrected weights.

Use **Create Pokémon** with a valid disc-based conversion selected to attach it to a [new species](add-pokemon-moves-items.md).

## Fit the mesh manually

1. Open **Mods → Mod Tools**. In the separate desktop window, choose **Models**. You can resize this window, move it to another monitor or close the launcher while you work. Search by archive or file name. Try **poppo** for Pidgey or **eievui** for Eevee. Choose a base with a body like yours. **Open PKX** also accepts a loose local model.
2. Choose **Import model**, then **Export Blender skeleton**. The launcher opens a folder with `skeleton.glb`. Copy it to your project. This guide contains the armature and one tiny triangle.
3. In Blender, import the guide as glTF 2.0. Choose **Blender** for bone direction. Leave the rest pose, scale, parents and names alone. Fit your mesh in the same space. Bind it to the armature, paint the weights and remove the guide triangle. Give every vertex one to four influences. Use an embedded PNG base colour image for each material.
4. To add motion, give each action a unique name and bake it with linear or stepped keys. Export the mesh and complete armature as GLB with skinning enabled. Include animations if you made any.
5. Drop your GLB onto **Models** or use **Choose mesh...**. Check the pose and byte count. **Reload mesh** reads that GLB again. You can also drop a trusted .blend, FBX, OBJ or separate glTF file with Blender installed. The launcher converts the scene to a cached GLB in the background. Drop the original again after editing it. Keep linked textures beside the source. This mode preserves compatible rigs. Choose **Automatic rigging** for a static mesh. For furniture, drop the model into an open Room Builder design.

6. In **Fit and materials**, use **Fit height to base model** to match the vertical extent of the rotated mesh to the base in its rest pose. Scale is a multiplier. Pitch rotates around X before yaw rotates around Y. These controls change the mesh and its normals. They leave the rig and weights alone. Watch the joints as the animation plays and adjust the original rig in Blender if it bends poorly. Use **Reset fit** to restore the imported mesh.
7. **Review and convert** checks the preview and size limit. Select a disc base and a writable local mod to save the recipe. A loose PKX is suitable for preview only.

## Match renamed bones

When a GLB has the same rig with different joint names or a different joint order, choose **Mesh and rig** and **Review bone mapping**. Review the suggested base joints, fill in unmapped entries and check each parent. Each base joint can be used once. **Apply bone mapping and preview** verifies the hierarchy, rest pose, inverse bind matrices and skin weights. The mapping follows the mesh weights and animation channels. The original file stays unchanged. Missing joints, unweighted vertices and incompatible skeletons require editing the rig in your 3D application.

## Check the motions

Choose an animation slot, then pause and scrub or change the speed. On Windows, Linux and macOS with a disc selected, **Live view** starts an isolated copy of the game. Keep editing while it starts. When **Game renderer** appears, the viewport uses the game's model, animation and lighting. Drag to orbit and scroll to zoom. Switching the base or mesh starts a new session.

In **Animations**, drag an offset to try the pose immediately. **Unsaved offset** means the change lasts until you move away from that frame, joint or axis, or resume playback. Click **Add key** or **Update key** to keep the edit before you scrub or play.

Turn off **Live view** to use the grid and bone overlay. This local preview samples 16 poses and approximates colours. Some original disc textures appear in a neutral colour. The editor also uses it for borrowed or swapped motions, when a skeleton or animation cannot be matched, and on platforms without live rendering. Use **Test in battle** to check effects and battle lighting.

Slots depend on the base. On the Pidgey test base, start with 0 for idle and 1 for an attack. Use **Motion** to assign a named action from your file. Leave other slots on **Base motion**. For another local model with the same skeleton, set **Other slot** to the source slot and choose **Borrow other slot from PKX**. **Swap slots** applies after these assignments. **Restore base motions** clears assignments, swaps and authored keys. Save your keys first.

### Edit a motion

In **Animations**, pause playback, click a joint row and scrub to the desired frame. In **Motion keys**, select an axis and drag the offset, then choose **Add key**. For example, setting RY to 15 adds 15 degrees around the joint’s local Y axis. X, Y and Z adjust position. SX, SY and SZ add to the scale. Offsets vary linearly between the gold keys and return to zero at either end unless you place a key there.

Select a saved row under the controls to jump to the key. Use the arrows beside the frame number to step between keys on the selected joint and axis. Pause on a key and choose **Copy key**, then move to another frame and choose **Paste key**. **Replace key** overwrites an existing offset. Copy between axes of the same kind (rotation, position or scale). Choose **Update key**, **Delete** or enter a free destination frame and choose **Move key**. Ctrl+Z and Ctrl+Y undo and redo key edits. **Save keys** (Ctrl+S) keeps a local version under `motion_keys` for that base filename. **Load keys** restores the offsets. Reopen the matching mesh and clip assignments separately.

**Test in battle** starts a new game on a temporary card. Wait through the automated opening. Your current model appears as PREVIEW in a practice battle with a fixed species template. You can select moves once the battle menu appears. Close the game to return to editing. The test uses the motions the game calls for each action, so the selected slot might not play immediately.

For a shareable model, select a disc archive. You can save just your motion edits or include your own embedded GLB with named actions. Use a matching version of the game and converter for recipes with keys. Loose PKX files support local key saves and battle tests. Clear borrowed motions and swaps before testing or packaging.

Select a local mod without a make step. Enter a name such as `pebble` and choose **Convert model**. The tool adds a make step to `mod.json` and writes `make/model.luau` and `make/pebble.skin`. It backs up the manifest beside the mod. Re-convert with the same base and name to replace the skin and back up its previous version. A different base or a custom script needs a separate mod or a [manual recipe](../modding-ai/pokemon-model.md).

Pack the source folder before installation. Use a separate test copy to build the mod. Keep the entire generated `made/` folder out of the source.

## Connect the species

The make step creates `models/pebble.pkx` locally. In your mod's `data/pebble.json`, use this complete entry.

```json
{
  "add": {
    "pokemon": {
      "Pebble": {
        "copy": "Pidgey",
        "model": "models/pebble.pkx",
        "text": { "name": "PEBBLE" },
        "height": 10
      }
    }
  }
}
```

Keep the mod's name and ID in `mod.json`. Try the private copy in a test playthrough. Check the summary, follower, attacks, hit, faint and switching. Icons and cries are separate.

## Common problems

- **Missing bones or a different pose**. Import a fresh guide and export every bone, including unused ones. Choose **Automatic rigging** to replace a different skeleton, or rebind manually to preserve precise control.
- **Too large**. The maximum is 614,400 bytes. Try a smaller texture size, fewer materials or a simpler mesh.
- **No motions listed**. Check that the actions have distinct names and that Blender exported them.
- **Missing converter**. The desktop build needs the companion tool beside the launcher. See [converter setup](../../tools/model_convert/README.md).

Keep the generated PKX, guides and borrowed motions private. Share only your own or licensed work and instructions to rebuild locally.

Back to the [modding guide](README.md).
