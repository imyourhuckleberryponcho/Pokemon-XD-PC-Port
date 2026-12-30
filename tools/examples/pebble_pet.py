"""Make a small geometric pet from your local base. Run with BASE.pkx NEW_FOLDER."""
import json
from pathlib import Path
import struct
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'model_convert'))
import pokemon_model as pm
import numpy as np


def make_glb(model, path):
    pm.export_rig(model, path)
    rig = pm.source(path)
    doc, binary = rig.doc, bytearray(rig.bin)
    doc['meshes'][0]['primitives'] = []
    doc['nodes'][-1]['name'] = 'Pebble'
    doc['materials'] = []

    def add(values, kind, short=False):
        binary.extend(b'\0' * (-len(binary) % 4))
        a = np.asarray(values, dtype='<u2' if short else '<f4')
        doc['bufferViews'].append(dict(buffer=0, byteOffset=len(binary), byteLength=a.nbytes))
        binary.extend(a.tobytes())
        entry = dict(bufferView=len(doc['bufferViews']) - 1, componentType=5123 if short else 5126,
                     count=len(a), type=kind)
        if not short:
            entry.update(min=a.min(axis=0).reshape(-1).tolist(), max=a.max(axis=0).reshape(-1).tolist())
        doc['accessors'].append(entry)
        return len(doc['accessors']) - 1

    def gem(center, radius, color):
        axes = np.eye(3) * radius
        points = np.vstack((axes, -axes)) + center
        triangles = []
        for x in (0, 3):
            for y in (1, 4):
                for z in (2, 5):
                    triangles.extend((x, y, z) if (x+y+z) % 2 else (x, z, y))
        doc['materials'].append(dict(pbrMetallicRoughness=dict(baseColorFactor=[*color, 1])))
        attrs = dict(POSITION=add(points, 'VEC3'), JOINTS_0=add([[1, 0, 0, 0]]*6, 'VEC4', True),
                     WEIGHTS_0=add([[1, 0, 0, 0]]*6, 'VEC4'), TEXCOORD_0=add([[.5, .5]]*6, 'VEC2'))
        doc['meshes'][0]['primitives'].append(dict(attributes=attrs, indices=add(triangles, 'SCALAR', True),
                                                   material=len(doc['materials']) - 1))

    gem((0, 1.5, 0), (1.5, 1.35, 1.2), (.1, .8, .67))
    for side in (-1, 1):
        gem((side*.45, 1.65, .75), (.16, .24, .18), (.02, .04, .09))
        gem((side*.72, .28, .2), (.62, .28, .66), (1, .54, .12))
        gem((side*.83, 2.38, 0), (.43, .82, .34), (.14, .53, .48))
    keys = add([0, .5, 1], 'SCALAR')
    poses = add([np.asarray(model.joints[1].pos) + [0, y, 0] for y in (0, .24, 0)], 'VEC3')
    doc['animations'] = [dict(name='Bounce', samplers=[dict(input=keys, output=poses)],
                              channels=[dict(sampler=0, target=dict(node=1, path='translation'))])]
    doc['buffers'][0]['byteLength'] = len(binary)
    data = json.dumps(doc).encode()
    data += b' ' * (-len(data) % 4)
    path.write_bytes(struct.pack('<5I', 0x46546c67, 2, 28+len(data)+len(binary), len(data), 0x4e4f534a)
                     + data + struct.pack('<II', len(binary), 0x004e4942) + binary)


def build(base, folder):
    if folder.exists():
        raise ValueError("Choose an unused output folder.")
    _, model = pm.read(base)
    with tempfile.TemporaryDirectory() as temp:
        mesh = Path(temp) / 'pebble.glb'
        make_glb(model, mesh)
        pm.convert(base, mesh, folder / 'models/pebble.pkx', ['0=Bounce'], size=32)
    manifest = dict(id='pebble_pet', name='Pebble Pet', version='0.1.0', author='Example', game='GXXE01',
                    description='A bouncing stone pet.', applies='new_playthrough', label_namespace='mods.pebble_pet')
    species = dict(copy='Pidgey', model='models/pebble.pkx', text=dict(name='PEBBLE'), height=10)
    pm.atomic(folder / 'mod.json', json.dumps(manifest, indent=2).encode())
    pm.atomic(folder / 'data/pebble.json', json.dumps(dict(add=dict(pokemon=dict(Pebble=species))), indent=2).encode())


if __name__ == '__main__':
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    build(Path(sys.argv[1]), Path(sys.argv[2]))
