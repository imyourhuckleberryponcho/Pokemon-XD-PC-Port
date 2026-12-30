# Local model converter

The desktop launcher uses the C++ target `pokemon_model` in `pbr_models/`. Follow the [native recipe guide](../../docs/modding-ai/pokemon-model.md) for distribution. Run `python tools/model_convert/test_model_convert.py --native path/to/pokemon_model` to compare local conversion with player reconstruction on synthetic inputs.

Keep converted PKX previews and exported rigs private. They contain material from your disc. Check and Pack reject loose PKX files.

These commands exercise the development prototype with Python 3, NumPy and Pillow. Use a separate work folder for previews and an uncompressed ISO or GCM file. Do not package the Python interpreter with the launcher. Desktop distribution requires the native converter and the disc-based rebuild step.

```
python tools/model_convert/pokemon_model.py catalog game.iso build/models/list.txt
python tools/model_convert/pokemon_model.py preview pkx_poppo.fsys build/models/base --disc game.iso
python tools/model_convert/pokemon_model.py inspect build/models/base/disc.pkx
python tools/model_convert/pokemon_model.py skeleton build/models/base/disc.pkx build/models/guide.glb
python tools/model_convert/pokemon_model.py convert build/models/base/disc.pkx pet.glb build/models/pet.pkx --clip 0=Bounce --texture-size 128
python tools/model_convert/pokemon_model.py edit build/models/pet.pkx build/models/edit.pkx --borrow 1 2 build/models/base/disc.pkx --swap 3:4
python tools/model_convert/pokemon_model.py preview build/models/edit.pkx build/models/look --slot 1
python tools/examples/pebble_pet.py build/models/base/disc.pkx build/pebble_pet
python tools/model_convert/test_model_convert.py
```

Run `python tools/model_convert/test_model_convert.py` with synthetic data. Keep local game files and generated output outside source control.

See the [author guide](../../docs/modding/pokemon-model.md) for rig and motion requirements.

## Export a GLB with Blender

With Blender installed, the optional local bridge accepts `.blend`, `.fbx`,
`.obj`, `.gltf` or `.glb` and writes a new, self-contained GLB. Keep external
textures, OBJ material files and glTF buffers beside the input where it expects
them. Use `--blender` with the executable path for a custom installation.

```sh
python tools/model_convert/blender_to_glb.py pet.blend build/models/pet.glb
```

The bridge exports Blender's skinning and animations and disables automatic
script execution. Review the exported bone names, bind pose and animation
names against the guide before converting to PKX. OBJ provides mesh geometry
and materials. For static or differently rigged characters, use
`pokemon_model preview base.pkx work --mesh character.glb --auto-rig 1`.
This generates a new skin for the base motions. For authored animation
clips, use a compatible guide rig and map each clip to a base slot.
