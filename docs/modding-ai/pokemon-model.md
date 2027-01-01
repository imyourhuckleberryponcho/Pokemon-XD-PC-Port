# Pokémon model recipes

Use the desktop converter in `game/pbr_models/`. Keep all guide and preview files outside the source mod. Run each example from the same working directory with the converter on PATH. Use an empty output directory. Replace the sample archive with a name from the catalog.

```
pokemon_model catalog game.iso list.txt
pokemon_model preview pkx_poppo.fsys work --disc game.iso --slot 0
pokemon_model skeleton work/disc.pkx guide.glb
pokemon_model preview pkx_poppo.fsys work --disc game.iso --mesh pet.glb --texture-size 128 --clip 0=Bounce
pokemon_model export work/disc.pkx pet.glb source/make/pebble.skin --texture-size 128 --clip 0=Bounce
pokemon_model apply work/disc.pkx source/make/pebble.skin work/check.pkx
```

Use this `source/mod.json` for XD. Keep the mod ID and version consistent when adapting it. One generated recipe supports one skin.

```json
{"id":"pebble","name":"Pebble","version":"1.0","game":"GXXE01","applies":"new_playthrough","make":{"label":"Build local model","provides":"Pokemon model","script":"make/model.luau","make_api":6,"needs_game_disc":true,"required":true}}
```

Save this as `source/make/model.luau`. Use the same archive as the guide. The first type 15 entry provides the local skeleton and unmodified motions.

```lua
-- Mod Tools model: pebble
need_make_api(6)
local file = "pkx_poppo.fsys"
for _, entry in ipairs(disc.entries(file)) do
  if entry.type == 15 then
    local base = disc.extract(file, entry.index)
    out.write("models/pebble.pkx", model.apply_skin(base, mod.read("make/pebble.skin")))
    return
  end
end
fail("Missing base model")
```

Check and Pack the source before installing. They reject loose PKX files anywhere in the mod. Never distribute the local output, disc archive, exported guide, or borrowed clips. The .skin contains authored geometry, weights, material data, textures and selected motion tracks. Use only artwork you can distribute.

## Blender export

Import the skeleton GLB with Blender's glTF 2.0 importer. Exporter labels vary by Blender version. Keep joint names `j0` through `jN`, hierarchy, rest transforms and bind poses. Bind the new mesh with at most four influences per vertex. Use finite, nonnegative weights with a positive total. Export the mesh and armature together. Use ordinary accessors. Embed all buffers and PNG textures in the GLB.

Use named actions on the same rig. Slots are zero based. The converter stretches a clip to the base slot's length. Bones the clip does not key stay at rest. Use translation, rotation and scale tracks with LINEAR or STEP interpolation. Bake unsupported curves first. Borrowed motions and slot swaps are private preview options. Verify slot meanings on the chosen model.

## Local species entry

Save this as `source/data/pebble.json`. The model path is relative to the generated content root.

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

## Errors

- Missing joint or bind pose mismatch means the hierarchy or rest pose differs. Start with a fresh skeleton export.
- For invalid weights, assign every vertex and limit it to four influences.
- Reduce the mesh or texture resolution when the result exceeds 614,400 bytes. Use at most 2,000 animation channels, 64 MiB of source data and 16 megapixels per texture.
- If a slot is missing, inspect the base and choose an existing slot. Never assume all species share the same slot layout.

See [the author guide](../modding/pokemon-model.md).

## Model file drops

In Models, select the base before dropping a rigged GLB. For trusted .blend, FBX, OBJ or separate glTF input, the launcher uses installed Blender with automatic script execution disabled. Set BLENDER_EXECUTABLE to an absolute executable path if needed. The generated GLB is cached locally. Drop the source again after edits. Blender converts the scene to GLB. Automatic rigging in Models then adds skin weights using a disc base. Never distribute the cached scene or a donor PKX in place of the shareable recipe.

The native converter accepts `--fit-height 1 --scale 1.25 --pitch -90 --yaw 90` on preview, convert and export with a mesh. Scale ranges from 0.01 to 100. Pitch and yaw take whole degrees from -360 to 360. The skin stores the adjusted geometry, so apply takes no fit arguments.

The native converter supports `bone-map base.pkx mesh.glb review.txt`. The first line is the joint count, followed by the target parent indices and one source row per skin slot with its parent, suggested target and quoted name. Review proposals and supply a separate text file with one unique zero-based base joint per source slot using `--bone-map`. An unresolved suggestion requires an explicit choice. Bind pose, weights and hierarchy validation still apply.

## Automatic rigging

Pass `--auto-rig 1` with a mesh to preview, convert or export. For example, `pokemon_model preview base.pkx work --mesh character.glb --auto-rig 1 --yaw 90`. This mode accepts an unskinned model or replaces foreign weights. The active scene supplies static node transforms, while skinned primitives use bind coordinates. The converter applies pitch, yaw, height fitting and the scale multiplier before computing weights. Use a neutral pose and similar base proportions. From port 0.10.1 the mesh is centered on the middle of the base's surface area (a long tail does not move it), base parts with no counterpart in the mesh (less than 40% of their surface lies within 5% of the model's size and belongs to a joint inside the new body) hand their influence to the joint above them, and weights are smoothed along the mesh, at most four joints per vertex; a mesh that would exceed the size limit gets three or two in coarser steps. An existing `.skin` keeps the weights it was exported with. Omit `--clip` and `--bone-map` in this mode. The resulting skin uses the existing player rebuild format.
