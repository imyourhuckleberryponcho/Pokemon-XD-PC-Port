"""Test of gltf_to_pkx.py with made-up data only (no game file): a three-joint donor, the block robot, the swap, and the result read back.

  python tools/model_convert/test_model_convert.py
"""
import math
import os
import struct
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(os.path.dirname(HERE), 'pbr_convert'))
sys.path.insert(0, HERE)

import hsd_read
import hsd_write
import make_test_model
import gltf_to_pkx
from model import (Model, Joint, Mesh, Vertex, Material, Animation, AnimObj, Track,
                   J_ROTZ, OP_LIN, mat_inv, mat_point, pose_at, skin_positions)

fails = 0


def check(ok, what):
    global fails
    print(('ok   ' if ok else 'FAIL ') + what)
    if not ok:
        fails += 1


def donor(spanning=False):
    m = Model()
    for i, (parent, pos) in enumerate([(-1, (0, 0, 0)), (0, (0, 1.0, 0)), (1, (0, 0.8, 0))]):
        j = Joint()
        j.parent = parent
        j.pos = pos
        m.joints.append(j)
    me = Mesh()
    me.joint = 2
    me.rigid = True
    me.verts = [Vertex((0, 0, 0), (0, 0, 1), (0, 0)), Vertex((0.1, 0, 0), (0, 0, 1), (1, 0)), Vertex((0, 0.1, 0), (0, 0, 1), (0, 1))]
    me.tris = [(0, 1, 2)]
    if spanning:

        for joint, world in zip(m.joints, m.world_static()):
            joint.inv_bind = mat_inv(world)
        me.joint = 0
        me.rigid = False
        me.verts = [Vertex((x, y, 0), (0, 0, 1), (0, 0), weights=((j, 1.0),))
                    for j, y in enumerate((0, 1, 1.8)) for x in (-.625, .625)]
        me.tris = [(0, 1, 2), (1, 3, 2), (2, 3, 4), (3, 5, 4)]
    m.meshes = [me]
    m.materials = [Material()]
    an = Animation()
    ao = AnimObj()
    ao.end = 10.0
    ao.tracks = [Track(6, [(OP_LIN, 0.0, 0.0, 5), (OP_LIN, 0.3, 0.0, 5)])]
    an.joints[1] = ao
    m.animations = [an]
    return model_pkx(m)


def model_pkx(m):
    archive, _ = hsd_write.write_archive(m)
    header = bytearray(0x84)
    struct.pack_into('>H', header, 0x1A, 0xC)
    p = hsd_read.Pkx()
    p.header = bytes(header)
    p.sections = [bytes(0xD0)]
    p.archive = archive
    return p.build()


def check_articulated_rigs(root, native, read_model, options):


    shapes = {
        'quadruped': [
            (-1, (0, .9, 0), (0, .9, 0, .65, .6, 1.5)),
            (0, (.38, .75, .55), (.38, .6, .55, .18, .35, .2)),
            (1, (.38, .4, .55), (.44, .2, .67, .18, .4, .2)),
            (0, (-.4, .78, -.55), (-.4, .6, -.55, .2, .36, .2)),
            (3, (-.4, .41, -.55), (-.44, .2, -.69, .2, .4, .2)),
            (0, (0, .97, .8), (0, 1.08, .91, .42, .44, .35)),
        ],
        'winged': [
            (-1, (0, .7, 0), (0, .65, 0, .34, 1.3, .44)),
            (0, (.23, .98, 0), (.52, 1.08, 0, .55, .16, .52)),
            (1, (.84, 1.13, 0), (1.16, 1.18, .06, .58, .11, .3)),
            (0, (-.23, .83, 0), (-.5, .83, -.15, .5, .18, .44)),
            (3, (-.79, .8, -.15), (-.98, .75, -.27, .36, .12, .31)),
            (0, (0, .75, -.25), (0, .69, -.57, .19, .2, .6)),
        ],
    }
    for name, layout in shapes.items():
        model = Model()
        model.materials = [Material()]
        parts = []
        for i, (parent, center, bounds) in enumerate(layout):
            joint = Joint()
            joint.parent = parent
            joint.pos = tuple(x - y for x, y in zip(center, layout[parent][1])) if parent >= 0 else center

            joint.rot = (.14, -.19, .21) if i == 1 else (0, 0, 0)
            joint.scale = (1.2, .8, 1.1) if i == 3 else (1, 1, 1)
            model.joints.append(joint)
            parts.append(make_test_model.box(*bounds, i % 4))
        bind_world = model.world_static()
        body_weights = ((0, .49), (1, .27), (3, .16), (5, .08))
        for joint, world in zip(model.joints, bind_world):
            joint.inv_bind = mat_inv(world)
        for i, (pos, normals, uv, tris) in enumerate(parts):
            mesh = Mesh()
            mesh.joint = i
            mesh.rigid = i != 0
            inverse = mat_inv(bind_world[i])
            mesh.verts = [Vertex(mat_point(inverse, p), n, u) if mesh.rigid else
                          Vertex(p, n, u, weights=body_weights) for p, n, u in zip(pos, normals, uv)]
            mesh.tris = tris
            model.meshes.append(mesh)
        hidden = Joint()
        hidden.parent = 0
        hidden.hidden = True
        model.joints.append(hidden)


        for index in (1, 3):
            clip = Animation()
            motion = AnimObj()
            motion.end = 15
            start = model.joints[index].rot[2]
            angle = start + (.8 if index == 1 else -.72)
            motion.tracks = [Track(J_ROTZ, [(OP_LIN, start, 0, 5), (OP_LIN, angle, 0, 5),
                                           (OP_LIN, angle, 0, 5), (OP_LIN, start, 0, 0)])]
            clip.joints[index] = motion
            model.animations.append(clip)
        base = root / (name + '-donor.pkx')
        base.write_bytes(model_pkx(model))
        paths = []
        expected = {tuple(round(a, 4) for a in p): i for i, (points, *_) in enumerate(parts) for p in points}
        base_parsed = read_model(base, True)[1]


        for source_kind in ('static', 'foreign'):
            stem = f'{name}-{source_kind}'
            source = root / (stem + '.glb')
            make_test_model.main(source, skinned=source_kind == 'foreign', parts=parts)
            skin, result = root / (stem + '.skin'), root / (stem + '.pkx')
            native('export', base, source, skin, *options)
            native('apply', base, skin, result)
            if result.is_file():
                paths.append(result)
        if len(paths) != 2:
            check(False, name + ' auto-rig writes both model variants')
            continue
        check(paths[0].read_bytes() == paths[1].read_bytes(), name + ' retargets unrelated foreign weights')
        rig = read_model(paths[0], True)[1]
        check(sum(len(m.tris) for m in rig.meshes) == 72, name + ' retains all triangles')
        check([j.parent for j in rig.joints] == [j.parent for j in model.joints] and len(rig.animations) == 2,
              name + ' retains branched skeleton and both motions')
        if len(rig.animations) != 2:
            continue
        rest = skin_positions(rig, pose_at(rig, None, 0))
        regions = [[] for _ in parts]
        for mesh_id, mesh in enumerate(rig.meshes):
            for v_id, (vertex, point) in enumerate(zip(mesh.verts, rest[mesh_id])):
                region = expected.get(tuple(round(a, 4) for a in point))
                if region is not None:
                    regions[region].append((mesh_id, v_id))
        check(all(len(region) >= 8 for region in regions), name + ' preserves every bind-space region')
        check(bool(regions[0]) and all(
            len(rig.meshes[m].verts[v].weights) == len(body_weights) and
            all(math.isclose(dict(rig.meshes[m].verts[v].weights).get(j, 0), w, abs_tol=.02)
                for j, w in body_weights) for m, v in regions[0]),
            name + ' transfers four uneven body influences')
        for clip, (moving, stationary) in enumerate(((2, 4), (4, 2))):
            frames = (0, 5, 10, 15)
            check(all(pose_at(rig, rig.animations[clip], f) == pose_at(base_parsed, base_parsed.animations[clip], f)
                      for f in frames), f'{name} clip {clip} keeps the original joint poses')
            posed = [skin_positions(rig, pose_at(rig, rig.animations[clip], f)) for f in frames]
            if not regions[moving] or not regions[stationary]:
                continue


            animated_world = pose_at(base_parsed, base_parsed.animations[clip], 5)
            inverse = mat_inv(base_parsed.world_static()[moving])
            check(all(math.dist(posed[1][m][v], mat_point(animated_world[moving], mat_point(inverse, rest[m][v]))) < .03
                      for m, v in regions[moving]) and
                  all(math.dist(posed[1][m][v], rest[m][v]) < .005 for m, v in regions[stationary]) and
                  max(math.dist(posed[1][m][v], rest[m][v]) for m, v in regions[moving]) > .1,
                  f'{name} clip {clip} deforms the intended branch in isolation')
            check(posed[1] == posed[2] and all(math.dist(a, b) < .005 for p, q in zip(posed[3], rest)
                                               for a, b in zip(p, q)),
                  f'{name} clip {clip} holds and returns to bind pose')

        hidden_mesh = Mesh()
        hidden_mesh.joint = len(model.joints) - 1
        hidden_mesh.rigid = True
        pos, normals, uv, tris = make_test_model.box(*layout[2][2], 2)
        outlying = (10, 8, -12, 1, 1, 1)
        far_pos, far_normals, far_uv, far_tris = make_test_model.box(*outlying, 2)
        hidden_mesh.verts = [Vertex(mat_point(mat_inv(bind_world[0]), p), n, u)
                             for p, n, u in zip(pos + far_pos, normals + far_normals, uv + far_uv)]
        hidden_mesh.tris = tris + [tuple(i + len(pos) for i in t) for t in far_tris]
        model.meshes.append(hidden_mesh)
        hidden_base = root / (name + '-hidden-donor.pkx')
        hidden_base.write_bytes(model_pkx(model))
        hidden_skin = root / (name + '-hidden.skin')
        native('export', hidden_base, root / (name + '-static.glb'), hidden_skin, *options)
        check(hidden_skin.is_file() and hidden_skin.read_bytes() == (root / (name + '-static.skin')).read_bytes(),
              name + ' ignores invisible donor geometry for fitting and weighting')


with tempfile.TemporaryDirectory() as d:
    donor_path = os.path.join(d, 'donor.pkx')
    open(donor_path, 'wb').write(donor())
    glb = os.path.join(d, 'robot.glb')
    make_test_model.main(glb)
    out = os.path.join(d, 'out.pkx')
    check(gltf_to_pkx.swap(donor_path, glb, out) == 0, 'the swap writes a model')
    pkx, model, warnings = hsd_read.read_pkx(open(out, 'rb').read())
    check(len(model.joints) == 3 and len(model.animations) == 1, "the donor's skeleton and animation are kept")
    check(len(model.meshes) >= 1 and sum(len(m.tris) for m in model.meshes) == 72, 'all 72 triangles of the robot are in the model')
    check(len(model.images) == 1 and model.images[0].format == 14, 'its picture is in the model (CMPR)')
    pts = hsd_read.__dict__ and None
    world = pose_at(model, None, 0)
    drawn = skin_positions(model, world)
    ys = [p[1] for piece in drawn for p in piece]
    check(abs(min(ys) - 0.0) < 0.05 and abs(max(ys) - 1.8) < 0.1, 'it stands on the donor\'s lowest joint and is as tall as the donor (%.2f to %.2f)' % (min(ys), max(ys)))
    world2 = pose_at(model, model.animations[0], 5.0)
    drawn2 = skin_positions(model, world2)
    moved = max(abs(a[1] - b[1]) for pa, pb in zip(drawn, drawn2) for a, b in zip(pa, pb))
    check(moved > 0.05, 'the donor\'s animation moves the new mesh (largest move %.2f)' % moved)
    out2 = os.path.join(d, 'attach.pkx')
    check(gltf_to_pkx.swap(donor_path, glb, out2, attach=1) == 0 and len(hsd_read.read_pkx(open(out2, 'rb').read())[1].meshes) == 1, '--attach puts the whole mesh on one joint')

    skinned = os.path.join(d, 'skinned.glb')
    make_test_model.main(skinned, skinned=True)
    out3 = os.path.join(d, 'skin.pkx')
    check(gltf_to_pkx.swap(donor_path, skinned, out3, joint_map={'a': 1, 'b': 2}) == 0, '--joint-map: a skinned glTF is written with weights on the donor joints')
    _, m3, _ = hsd_read.read_pkx(open(out3, 'rb').read())
    wj = set(j for me in m3.meshes for v in me.verts if v.weights for j, w in v.weights)
    check(len(m3.meshes) == 1 and not m3.meshes[0].rigid and wj <= {1, 2} and len(wj) >= 1, 'its vertices are weighted to joints 1 and 2 of the donor (%s)' % sorted(wj))

    from pathlib import Path
    import pokemon_model as pm
    sys.path.insert(0, os.path.join(os.path.dirname(HERE), 'examples'))
    import pebble_pet

    root, base = Path(d), Path(donor_path)
    pebble_pet.build(base, root / 'pet')
    pet = root / 'pet/models/pebble.pkx'
    _, bounced = pm.read(pet, True)
    check(sum(len(m.tris) for m in bounced.meshes) == 56, 'sample pet has seven gems')
    motion = bounced.animations[0]
    heights = [pm.hsd.pose_at(bounced, motion, i)[1][7] for i in (0, 5, 10)]
    check(heights[1] > heights[0] + .2 and abs(heights[2] - heights[0]) < .01, 'Bounce plays and returns')
    pm.sheet(bounced, 0, root / 'sheet.png')
    check((root / 'sheet.png').is_file(), 'animated preview')
    edited = root / 'edited.pkx'
    pm.convert(pet, None, edited, borrow=[('0', '0', str(base))])
    check(pm.duration(pm.read(edited)[1].animations[0]) == 10, 'matching motion reused')

    def fails_with(fn, expected):
        before = edited.read_bytes()
        try:
            fn()
        except ValueError as error:
            check(expected.lower() in str(error).lower() and before == edited.read_bytes(), expected)
        else:
            check(False, 'should fail: ' + expected)

    mesh = root / 'pet.glb'
    pebble_pet.make_glb(bounced, mesh)
    if '--native' in sys.argv:
        import json
        import subprocess
        exe = sys.argv[sys.argv.index('--native') + 1]
        def native(*args, ok=True):
            result = subprocess.run([exe, *args], capture_output=True, text=True)
            check((result.returncode == 0) == ok, str(args[0]) + ': ' + result.stderr)
            return result
        skin, fresh, made = root / 'gem.skin', root / 'fresh.pkx', root / 'made.pkx'
        opts = ['--texture-size', '32', '--clip', '0=Bounce']
        native('export', base, mesh, skin, *opts)
        native('convert', base, mesh, fresh, *opts)
        native('apply', base, skin, made)
        check(made.read_bytes() == fresh.read_bytes(), 'player rebuild matches private conversion')
        renamed = root / 'renamed.glb'

        def write_glb(path, source):
            data = json.dumps(source.doc).encode()
            data += b' ' * (-len(data) % 4)
            binary = source.bin + bytes(-len(source.bin) % 4)
            path.write_bytes(struct.pack('<5I', 0x46546c67, 2, 28 + len(data) + len(binary), len(data), 0x4e4f534a)
                             + data + struct.pack('<2I', len(binary), 0x004e4942) + binary)

        renamed_source = pm.source(mesh)
        for node, name in zip(renamed_source.doc['skins'][0]['joints'], ('Root', 'Middle', 'Tip')):
            renamed_source.doc['nodes'][node]['name'] = name
        write_glb(renamed, renamed_source)
        native('convert', base, renamed, root / 'unreviewed.pkx', *opts, ok=False)
        check(not (root / 'unreviewed.pkx').exists(), 'renamed joints require explicit mapping')
        report = root / 'suggestions.txt'
        native('bone-map', base, renamed, report)
        check(report.read_text().splitlines() == ['3', '-1', '0', '1',
              '-1 0 "Root"', '0 1 "Middle"', '1 2 "Tip"'], 'suggestions identify compatible renamed bones')
        mapping = root / 'map.txt'
        mapping.write_text('0\n1\n2\n')
        native('preview', base, root / 'mapped', '--mesh', renamed, '--bone-map', mapping, *opts)
        check((root / 'mapped/preview.pkx').read_bytes() == fresh.read_bytes() and
              (root / 'mapped/preview.skin').read_bytes() == skin.read_bytes(),
              'reviewed mapping preserves animation and weighted geometry')
        shuffled = pm.source(renamed)
        order = [1, 2, 0]
        source_skin = shuffled.doc['skins'][0]
        source_skin['joints'] = [source_skin['joints'][i] for i in order]
        binary = bytearray(shuffled.bin)

        def accessor_offset(index):
            accessor = shuffled.doc['accessors'][index]
            view = shuffled.doc['bufferViews'][accessor['bufferView']]
            return view.get('byteOffset', 0) + accessor.get('byteOffset', 0), accessor['count']

        start, count = accessor_offset(source_skin['inverseBindMatrices'])
        binary[start:start+64*count] = b''.join(shuffled.bin[start+64*i:start+64*(i+1)] for i in order)
        for part in shuffled.doc['meshes'][0]['primitives']:
            start, count = accessor_offset(part['attributes']['JOINTS_0'])
            for offset in range(start, start + count*8, 2):
                old_index, = struct.unpack_from('<H', binary, offset)
                struct.pack_into('<H', binary, offset, order.index(old_index))
        shuffled.bin = bytes(binary)
        shuffled_path = root / 'shuffled.glb'
        write_glb(shuffled_path, shuffled)
        mapping.write_text('1\n2\n0\n')
        native('convert', base, shuffled_path, root / 'shuffled.pkx', '--bone-map', mapping, *opts)
        check((root / 'shuffled.pkx').read_bytes() == fresh.read_bytes(), 'mapping follows skin slots and animation nodes independently')
        for invalid in ('0\n1\n', '0\n1\n1\n', '0\n2\n1\n'):
            mapping.write_text(invalid)
            native('convert', base, renamed, root / 'invalid-map.pkx', '--bone-map', mapping, ok=False)
            check(not (root / 'invalid-map.pkx').exists(), 'invalid mapping has no output')
        mapping.write_text('0\n1\n2\n')
        for key, dimension, expected in [('translation', 0, 'rest pose'),
                                         ('inverseBindMatrices', 64, 'bind pose'),
                                         ('WEIGHTS_0', 0, 'unweighted vertex')]:
            broken = pm.source(renamed)
            if key == 'translation':
                broken.doc['nodes'][1][key][dimension] += 1
            else:
                idx = (broken.doc['skins'][0][key] if key == 'inverseBindMatrices' else
                       broken.doc['meshes'][0]['primitives'][0]['attributes'][key])
                accessor = broken.doc['accessors'][idx]
                offset = broken.doc['bufferViews'][accessor['bufferView']]['byteOffset'] + dimension
                broken.bin = broken.bin[:offset] + bytes(16) + broken.bin[offset+16:]
            broken_path = root / 'broken.glb'
            write_glb(broken_path, broken)
            result = native('convert', base, broken_path, root / 'invalid-map.pkx', '--bone-map', mapping, ok=False)
            check(expected in result.stderr.lower(), 'explicit mapping still rejects invalid ' + expected)
        fit = ['--fit-height', '1', '--scale', '1.5', '--pitch', '-90', '--yaw', '90']
        native('preview', base, root / 'fitted', '--mesh', mesh, *opts, *fit)
        adjusted = root / 'fitted/preview.pkx'
        native('apply', base, root / 'fitted/preview.skin', root / 'rebuilt_fit.pkx')
        check(adjusted.read_bytes() != fresh.read_bytes() and
              adjusted.read_bytes() == (root / 'rebuilt_fit.pkx').read_bytes(), 'fitted mesh survives player rebuild')
        heights = [v.pos[1] for part in pm.read(adjusted, True)[1].meshes for v in part.verts]
        check(abs(max(heights) - min(heights) - .15) < .005, 'height fit uses rotated bounds and manual multiplier')
        for key, bad in [('--scale', 'nan'), ('--pitch', '90.2'), ('--yaw', '-361'), ('--fit-height', '2')]:
            native('convert', base, mesh, root / 'invalid.pkx', key, bad, ok=False)
            check(not (root / 'invalid.pkx').exists(), 'bad fit option leaves output untouched')
        glb, skinned = Path(glb), Path(skinned)
        auto = ['--auto-rig', '1', '--texture-size', '32']
        check_articulated_rigs(root, native, pm.read, auto)
        layered = pm.source(glb)
        layered.doc['nodes'] = [
            {'mesh': 0},
            {'translation': [2, 0, 0], 'children': [2]},
            {'mesh': 0, 'translation': [0.5, 0, 0], 'scale': [0.5, 0.5, 0.5]},
            {'mesh': 0, 'translation': [100, 0, 0]},
        ]
        layered.doc['scenes'][0]['nodes'] = [0, 1]
        layered_path = root / 'layered.glb'
        write_glb(layered_path, layered)
        auto_base = root / 'auto-donor.pkx'
        auto_base.write_bytes(donor(spanning=True))
        base_model = pm.read(auto_base, True)[1]
        for source_path, triangle_count in ((glb, 72), (skinned, 72), (layered_path, 144)):
            label = source_path.stem
            auto_view = root / (label + '-auto')
            auto_model = root / (label + '-auto.pkx')
            auto_skin = root / (label + '-auto.skin')
            rebuilt = root / (label + '-rebuilt.pkx')
            native('convert', auto_base, source_path, auto_model, *auto)
            native('export', auto_base, source_path, auto_skin, *auto)
            native('preview', auto_base, auto_view, '--mesh', source_path, *auto)
            native('apply', auto_base, auto_skin, rebuilt)
            if not all(path.is_file() for path in (auto_model, auto_skin, rebuilt,
                                                   auto_view / 'preview.pkx', auto_view / 'preview.skin')):
                check(False, label + ' auto-rig outputs exist')
                continue
            check(auto_model.read_bytes() == rebuilt.read_bytes() == (auto_view / 'preview.pkx').read_bytes()
                  and auto_skin.read_bytes() == (auto_view / 'preview.skin').read_bytes(),
                  label + ' auto-rig is identical in conversion, preview and player rebuild')
            model = pm.read(auto_model, True)[1]
            check(sum(len(part.tris) for part in model.meshes) == triangle_count,
                  label + ' auto-rig keeps all active scene geometry')
            vertices = [v for part in model.meshes for v in part.verts]
            check(bool(vertices) and all(not part.rigid for part in model.meshes) and
                  all(v.weights and 1 <= len(v.weights) <= 4 and
                      all(0 <= j < len(model.joints) and math.isfinite(w) and w > 0 for j, w in v.weights) and
                      math.isclose(sum(w for _, w in v.weights), 1.0, abs_tol=.001) for v in vertices)
                  and len({j for v in vertices for j, _ in (v.weights or [])}) > 1,
                  label + ' auto-rig writes normalized weights across base joints')
            check(bool(vertices) and all(v.nrm and math.isclose(math.hypot(*v.nrm), 1, abs_tol=.03)
                                         for v in vertices), label + ' auto-rig writes unit normals')
            if len(model.animations) != 1:
                check(False, label + ' auto-rig keeps the base animation')
                continue
            check([j.parent for j in model.joints] == [-1, 0, 1] and
                  all(pose_at(model, model.animations[0], frame) ==
                      pose_at(base_model, base_model.animations[0], frame) for frame in (0, 5, 10)),
                  label + ' auto-rig keeps base joints and sampled animation poses')
            rest = skin_positions(model, pose_at(model, None, 0))
            animated = skin_positions(model, pose_at(model, model.animations[0], 5))
            check(any(math.dist(a, b) > .05 for p, q in zip(rest, animated) for a, b in zip(p, q)),
                  label + ' auto-rig mesh moves with the base animation')
            if source_path == layered_path and vertices:
                xs = [x for part in rest for x, _, _ in part]
                ys = [y for part in rest for _, y, _ in part]


                check(math.isclose(max(xs) - min(xs), (max(ys) - min(ys)) * 3.4375 / 1.8,
                                   rel_tol=.005),
                      'auto-rig composes parent and local transforms')

                left = whole = 0
                for part, points in zip(model.meshes, rest):
                    for tri in part.tris:
                        a, b, c = (points[i] for i in tri)
                        u, v = [q - p for p, q in zip(a, b)], [q - p for p, q in zip(a, c)]
                        area = math.hypot(u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0])
                        low, mid, high = sorted(p[0] for p in (a, b, c))
                        whole += area
                        if high <= 0:
                            left += area
                        elif low < 0:
                            left += area * (low * low / ((mid - low) * (high - low)) if mid > 0 else
                                            1 - high * high / ((high - low) * (high - mid)))
                check(whole > 0 and abs(left / whole - .5) < .01,
                      'auto-rig stands the middle of the surface on the middle of the base')

        edits = root / 'weight-edits.txt'
        edits.write_text('0 2 100\n')
        corrected = root / 'corrected-auto'
        native('preview', auto_base, corrected, '--mesh', glb, *auto, '--weight-edits', edits)
        native('apply', auto_base, corrected / 'preview.skin', root / 'corrected-rebuilt.pkx')
        edited_model = pm.read(corrected / 'preview.pkx', True)[1]
        automatic_model = pm.read(root / (glb.stem + '-auto.pkx'), True)[1]
        automatic_joints = {j for part in automatic_model.meshes for vertex in part.verts for j, _ in vertex.weights}
        edited_joints = {j for part in edited_model.meshes for vertex in part.verts for j, _ in vertex.weights}
        check(0 in automatic_joints and 0 not in edited_joints and 2 in edited_joints,
              '100% correction transfers all source weight to the target joint')
        check((corrected / 'preview.pkx').read_bytes() == (root / 'corrected-rebuilt.pkx').read_bytes(),
              'weight corrections survive player rebuild')
        check(b'WGT1' in (corrected / 'orbit.bin').read_bytes(), 'auto-rig preview includes weight review cache')
        edits.write_text('0 3 100\n')
        native('convert', auto_base, glb, root / 'invalid-weight-edit.pkx', *auto, '--weight-edits', edits, ok=False)
        check(not (root / 'invalid-weight-edit.pkx').exists(), 'invalid weight correction leaves no conversion output')
        lower = next(v.pos for part in automatic_model.meshes for v in part.verts if dict(v.weights).get(0, 0) > .75)
        strokes = root / 'weight-strokes.txt'
        strokes.write_text('0 2 100 .12 1\n' + ' '.join(map(str, lower)) + '\n')
        painted = root / 'painted-auto'
        native('preview', auto_base, painted, '--mesh', glb, *auto, '--weight-strokes', strokes)
        native('apply', auto_base, painted / 'preview.skin', root / 'painted-rebuilt.pkx')
        painted_model = pm.read(painted / 'preview.pkx', True)[1]
        painted_vertices = [v for part in painted_model.meshes for v in part.verts]
        check(min(math.dist(v.pos, lower) for v in painted_vertices if dict(v.weights).get(2,0) > .75) < .001 and
              any(dict(v.weights).get(0,0) > .75 for v in painted_vertices),
              'weight brush moves the local vertex and preserves other source influences')
        check((painted / 'preview.pkx').read_bytes() == (root / 'painted-rebuilt.pkx').read_bytes(),
              'painted weights survive player rebuild')

        scaled_auto = root / 'scaled-auto.pkx'
        native('convert', auto_base, glb, scaled_auto, *auto, '--scale', '1.25', '--yaw', '90')
        if scaled_auto.is_file():
            model = pm.read(scaled_auto, True)[1]
            points = [p for part in skin_positions(model, pose_at(model, None, 0)) for p in part]
            ys = [p[1] for p in points]
            zs = [p[2] for p in points]
            check(abs(min(ys)) < .005 and abs(max(ys) - 2.25) < .005 and
                  abs(max(zs) - min(zs) - 1.5625) < .005,
                  'auto-rig accepts scale and yaw while keeping feet at the donor floor')

        empty = pm.source(glb)
        empty.doc['nodes'] = [{}]
        empty_path = root / 'no-mesh.glb'
        write_glb(empty_path, empty)
        for invalid_mesh, invalid_options in ((glb, ['--auto-rig', '2']),
                                              (glb, ['--auto-rig', '0']),
                                              (empty_path, auto),
                                              (mesh, [*auto, '--clip', '0=Bounce']),
                                              (skinned, [*auto, '--bone-map', mapping])):
            bad_path = root / 'invalid-auto.pkx'
            native('convert', auto_base, invalid_mesh, bad_path, *invalid_options, ok=False)
            check(not bad_path.exists(), 'invalid auto-rig input leaves no conversion output')

        native('skeleton', base, root / 'guide.glb')
        native('preview', base, root / 'view', '--mesh', mesh, *opts)
        info = (root / 'view/info.txt').read_text().split()
        check(info[4:6] == ['56', 'Bounce'], 'native animated mesh and action list')
        orbit = root / 'view/orbit.bin'
        check(orbit.is_file() and orbit.stat().st_size > 20, 'private orbit cache')
        if '--studio' in sys.argv:
            studio = sys.argv[sys.argv.index('--studio') + 1]
            command = [studio, '--orbit', str(orbit), info[1]]
            check(subprocess.run(command).returncode == 0, 'rotate preview, evaluate poses and check slots')
            orbit.write_bytes(orbit.read_bytes()[:20])
            check(subprocess.run(command, capture_output=True).returncode != 0, 'reject a truncated orbit cache')
        keys = root / 'motion.txt'
        keys.write_text('0 0 2 3 45\n')
        view = root / 'keyed'
        native('preview', base, view, '--mesh', mesh, '--keys', keys, *opts)
        native('apply', base, view / 'preview.skin', root / 'rebuilt.pkx')
        keyed = (view / 'preview.pkx').read_bytes()
        check(keyed != made.read_bytes() and keyed == (root / 'rebuilt.pkx').read_bytes(),
              'authored motion persists in player rebuild')
        def posed(file, frame):
            obj = hsd_read.read_pkx(file.read_bytes())[1]
            return skin_positions(obj, pose_at(obj, obj.animations[0], frame))

        def difference(frame):
            original = posed(made, frame)
            changed = posed(view / 'preview.pkx', frame)
            return max(abs(x - y) for a, b in zip(original, changed)
                       for va, vb in zip(a, b) for x, y in zip(va, vb))
        check(difference(3) > .01 and difference(0) < .001,
              'authored key moves mesh at frame 3 and preserves start')
        native('preview', base, view, '--keys', keys)
        check((view / 'preview.pkx').read_bytes() != base.read_bytes(), 'PKX motion edit')
        native('apply', base, view / 'preview.skin', root / 'motion.pkx')
        check((view / 'preview.skin').stat().st_size == 36 and
              (view / 'preview.pkx').read_bytes() == (root / 'motion.pkx').read_bytes(),
              'motion-only recipe carries one key and no mesh')
        for bad in ('0 0 4 3 1', '0 0 2 99999 1', '0 0 2 3 nan', '0 0 2 3 1\n0 0 2 3 2'):
            keys.write_text(bad)
            native('preview', base, view, '--keys', keys, ok=False)
        native('apply', base, skin, fresh, ok=False)
        skin.write_bytes(skin.read_bytes()[:-1])
        native('apply', base, skin, root / 'invalid.pkx', ok=False)
        check(not (root / 'invalid.pkx').exists(), 'truncated skin has no output')

    fails_with(lambda: pm.convert(base, root / 'missing.glb', edited), 'Cannot find')
    fails_with(lambda: pm.convert(base, mesh, edited, ['0=Unknown']), 'Available clips')
    fails_with(lambda: pm.convert(base, None, edited, swaps=['0:2']), 'Slot 2')
    limit, pm.LIMIT = pm.LIMIT, 100
    try:
        fails_with(lambda: pm.convert(base, mesh, edited, size=256), 'Reduce triangles')
    finally:
        pm.LIMIT = limit
    import json
    tiny = root / 'uri.gltf'
    (root / 'my data.bin').write_bytes(b'mesh')
    tiny.write_text(json.dumps({'buffers': [{'uri': 'my%20data.bin'}], 'images': [{'uri': 'my%20data.bin'}]}))
    loaded = pm.source(tiny)
    check(loaded.buffer(0) == b'mesh' and loaded.image_bytes(0) == b'mesh', 'decoded local buffer and texture')
    tiny.write_text(json.dumps({'images': [{'uri': '%2e%2e%2foutside.png'}]}))
    fails_with(lambda: pm.source(tiny), 'model folder')
    tiny.write_text(json.dumps({'animations': [{'channels': [{}] * 2001}]}))
    fails_with(lambda: pm.source(tiny), '2000 animation channels')
    fails_with(lambda: pm.require_iso(root / 'game.rvz'), 'uncompressed')
    with (root / 'big.glb').open('wb') as f:
        f.truncate(pm.MAX_SOURCE + 1)
    fails_with(lambda: pm.convert(base, root / 'big.glb', edited), '64 MiB')
    source = pm.source(mesh)
    source.doc['nodes'][1]['name'] = 'wrong'
    fails_with(lambda: pm.validate(source, bounced), 'wrong')
    source.doc['nodes'][1]['name'] = 'j1'
    source.doc['nodes'][1]['translation'][0] += 1
    fails_with(lambda: pm.validate(source, bounced), 'rest pose')
    source = pm.source(mesh)
    index = source.doc['skins'][0]['inverseBindMatrices']
    start = source.doc['bufferViews'][source.doc['accessors'][index]['bufferView']]['byteOffset']
    source.bin = source.bin[:start] + bytes(64) + source.bin[start+64:]
    fails_with(lambda: pm.validate(source, bounced), 'bind pose')
    source = pm.source(mesh)
    weights = source.doc['meshes'][0]['primitives'][0]['attributes']['WEIGHTS_0']
    start = source.doc['bufferViews'][source.doc['accessors'][weights]['bufferView']]['byteOffset']
    source.bin = source.bin[:start] + bytes(16) + source.bin[start+16:]
    fails_with(lambda: pm.validate(source, bounced), 'invalid weights')

print('ALL OK' if fails == 0 else 'FAILURES: %d' % fails)
sys.exit(1 if fails else 0)
