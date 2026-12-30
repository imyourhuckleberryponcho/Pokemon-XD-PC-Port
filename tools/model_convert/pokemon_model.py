"""Build a Pokemon PKX locally from a matching glTF skin and optional actions."""
import argparse
import contextlib
import json
import math
import os
from pathlib import Path
import struct
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parent))
import gltf_to_pkx as io
import model as hsd
import numpy as np

LIMIT = 614400
MAX_SOURCE = 64 * 1024 * 1024


def read(path, meshes=False):
    if not path.is_file():
        raise ValueError(f"Cannot find {path}. Choose an existing Pokemon model.")
    if path.stat().st_size > MAX_SOURCE:
        raise ValueError("This base file is too large. Choose an unpacked Pokemon PKX.")
    try:
        pkx, model, _ = io.hsd_read.read_pkx(path.read_bytes(), meshes=meshes)
    except (ValueError, IndexError, KeyError, struct.error, RecursionError) as exc:
        raise ValueError(f"{path.name} is not a readable Pokemon PKX.") from exc
    if not model.joints or not model.animations:
        raise ValueError("The base needs a skeleton and battle animations.")
    return pkx, model


def duration(anim):
    return max((a.end for a in anim.joints.values()), default=0)


def describe(model):
    return dict(bones=len(model.joints), slots=[dict(slot=i, frames=duration(a))
                for i, a in enumerate(model.animations)])


def atomic(path, data):
    path.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.NamedTemporaryFile(dir=path.parent, delete=False) as f:
        tmp = Path(f.name)
        try:
            f.write(data)
            f.close()
            os.replace(tmp, path)
        finally:
            tmp.unlink(missing_ok=True)


def quat(r):
    x, y, z = np.array(r) / 2
    a, b, c = np.cos([x, y, z])
    u, v, w = np.sin([x, y, z])
    return [u*b*c-a*v*w, a*v*c+u*b*w, a*b*w-u*v*c, a*b*c+u*v*w]


def export_rig(model, path):
    """A skin needs a mesh in glTF. A tiny guide triangle carries it into Blender."""
    nodes = [dict(name=f"j{i}", translation=j.pos, rotation=quat(j.rot), scale=j.scale)
             for i, j in enumerate(model.joints)]
    roots = []
    for i, j in enumerate(model.joints):
        if j.parent < 0:
            roots.append(i)
        else:
            nodes[j.parent].setdefault('children', []).append(i)
    n = len(nodes)
    nodes.append(dict(name="Delete_this_guide", mesh=0, skin=0))
    views, accessors, binary = [], [], bytearray()

    def add(array, fmt, kind):
        a = np.asarray(array, dtype='<f4' if fmt == 5126 else '<u2')
        views.append(dict(buffer=0, byteOffset=len(binary), byteLength=a.nbytes))
        binary.extend(a.tobytes())
        accessors.append(dict(bufferView=len(views)-1, componentType=fmt, count=len(a), type=kind))
        return len(accessors)-1

    add([np.linalg.inv(np.array(list(m)+[0, 0, 0, 1]).reshape(4, 4)).T for m in model.world_static()], 5126, 'MAT4')
    add([[0, 0, 0], [.01, 0, 0], [0, .01, 0]], 5126, 'VEC3')
    accessors[1].update(min=[0, 0, 0], max=[.01, .01, 0])
    add([[0]*4]*3, 5123, 'VEC4')
    add([[1, 0, 0, 0]]*3, 5126, 'VEC4')
    doc = dict(asset=dict(version='2.0'), scene=0, scenes=[dict(nodes=roots+[n])], nodes=nodes,
               skins=[dict(joints=list(range(n)), inverseBindMatrices=0)],
               meshes=[dict(primitives=[dict(attributes=dict(POSITION=1, JOINTS_0=2, WEIGHTS_0=3))])],
               buffers=[dict(byteLength=len(binary))], bufferViews=views, accessors=accessors)
    data = json.dumps(doc).encode()
    data += b' ' * (-len(data) % 4)
    atomic(path, struct.pack('<5I', 0x46546c67, 2, 28+len(data)+len(binary), len(data), 0x4e4f534a)
           + data + struct.pack('<II', len(binary), 0x004e4942) + binary)


def source(path):
    if not path.is_file():
        raise ValueError(f"Cannot find {path}. Choose a GLB or glTF file.")
    if path.stat().st_size > MAX_SOURCE:
        raise ValueError("The source exceeds 64 MiB. Reduce texture and mesh sizes before exporting.")
    g = io.Gltf(str(path))
    if not hasattr(g, "doc"):
        raise ValueError("The GLB has no JSON section.")
    for a in g.doc.get("accessors", []):
        if a.get("count", 0) > 1000000 or "sparse" in a:
            raise ValueError("Export a smaller mesh with ordinary, non-sparse accessors.")
    return g


def validate(g, model):
    names = {f'j{i}': i for i in range(len(model.joints))}
    nodes = g.doc.get('nodes', [])
    parent = {c: i for i, n in enumerate(nodes) for c in n.get('children', [])}
    skins = g.doc.get('skins', [])
    if not skins:
        raise ValueError("No skin found. Bind the mesh to the exported armature and export skinning.")
    world = model.world_static()
    for mesh in g.doc.get('meshes', []):
        for prim in mesh.get('primitives', []):
            if 'WEIGHTS_1' in prim['attributes'] or 'JOINTS_1' in prim['attributes']:
                raise ValueError("Limit each vertex to four bone influences and normalize the weights.")
    for skin in skins:
        bones = [nodes[i].get('name', '') for i in skin['joints']]
        unknown = sorted(set(bones) - names.keys())
        if unknown:
            raise ValueError(f"Your model has {len(unknown)} bone(s) the skeleton does not have: " + ', '.join(unknown[:12]))
        if len(bones) != len(set(bones)):
            raise ValueError("Two bones have the same name. Use the names in the exported skeleton.")
        missing = sorted(names.keys() - set(bones))
        if missing:
            raise ValueError("Missing bones: " + ', '.join(missing[:12]) + ". Export the full armature.")
        if 'inverseBindMatrices' not in skin:
            raise ValueError("Export the skin with the inverse bind matrices from the guide.")
        bind = g.accessor(skin['inverseBindMatrices']).reshape(-1, 4, 4).transpose(0, 2, 1)
        if len(bind) != len(bones):
            raise ValueError("The skin needs one inverse bind matrix per bone.")
        for i, name, inverse in zip(skin['joints'], bones, bind):
            j = model.joints[names[name]]
            actual = parent.get(i)
            if j.parent >= 0 and (actual is None or nodes[actual].get('name') != f'j{j.parent}'):
                raise ValueError(f"Bone {name} needs parent j{j.parent}. Export the full skeleton.")
            rest = np.array(hsd.mat_srt(j.scale, j.rot, j.pos)).reshape(3, 4)
            if not np.allclose(io.node_matrix(nodes[i])[:3], rest, atol=0.001):
                raise ValueError(f"Bone {name} has a different rest pose. Restore the exported armature.")
            matrix = np.asarray(list(world[names[name]]) + [0, 0, 0, 1]).reshape(4, 4)
            if not np.allclose(matrix @ inverse, np.eye(4), atol=.001):
                raise ValueError(f"Bone {name} has a different bind pose. Apply mesh transforms before binding.")
    meshes = io.gltf_meshes(g)
    if not meshes:
        raise ValueError("No triangles to convert. Export the mesh and armature together.")
    for m in meshes:
        w, joints = m['weights'], m['joints']
        if w is None or joints is None or not m['joint_names']:
            raise ValueError(f"Mesh {m['name']} needs a skin with joint weights.")
        if w.ndim != 2 or w.shape[1] != 4 or len(w) != len(m['pos']) or w.shape != joints.shape or not np.isfinite(w).all() or (w < 0).any() or (w.sum(1) <= 0).any():
            raise ValueError(f"Mesh {m['name']} has invalid weights. Assign every vertex to a bone.")
        if (joints < 0).any() or (joints >= len(m['joint_names'])).any():
            raise ValueError("A vertex references a bone outside its skin.")
        if not np.isfinite(m['pos']).all() or (m['idx'] < 0).any() or (m['idx'] >= len(w)).any():
            raise ValueError("The mesh has invalid positions or triangle indices.")
    return names


def sample(times, values, t, mode, rotation):
    i = max(0, np.searchsorted(times, t, side='right') - 1)
    if i == len(times)-1 or mode == 'STEP' or t <= times[i]:
        return values[i]
    a, b = values[i], values[i+1]
    u = (t-times[i]) / (times[i+1]-times[i])
    if rotation:
        dot = np.dot(a, b)
        if dot < 0:
            b, dot = -b, -dot
        if dot < .9995:
            angle = math.acos(dot)
            return (a*math.sin((1-u)*angle) + b*math.sin(u*angle)) / math.sin(angle)
    v = a + (b-a)*u
    return v / np.linalg.norm(v) if rotation else v


def apply_clip(g, clip, model, slot, names):
    """Bake named local transforms into the base slot's existing frame window."""
    anim = model.animations[slot]
    end = round(duration(anim))
    if not 1 <= end <= 3600:
        raise ValueError(f"Slot {slot} has no usable playback length.")
    channels = []
    for ch in clip['channels']:
        target = ch['target']
        path = target['path']
        node = g.doc['nodes'][target['node']]
        name = node.get('name', '')
        if name not in names or path not in ('rotation', 'translation', 'scale'):
            raise ValueError(f"Unsupported animation target {name} / {path}. Export bone transforms only.")
        s = clip['samplers'][ch['sampler']]
        mode = s.get('interpolation', 'LINEAR')
        if mode not in ('LINEAR', 'STEP'):
            raise ValueError("Bake the clip with linear or stepped keyframes before exporting.")
        times = g.accessor(s['input']).reshape(-1)
        vals = g.accessor(s['output'])
        if (not len(times) or vals.shape != (len(times), 4 if path == 'rotation' else 3)
                or not np.isfinite(times).all() or not np.isfinite(vals).all() or (np.diff(times) <= 0).any()):
            raise ValueError(f"Invalid keyframes for {name}.")
        if path == 'rotation':
            lengths = np.linalg.norm(vals, axis=1)
            if (lengths < 1e-8).any():
                raise ValueError(f"Invalid rotation for {name}.")
            vals = vals / lengths[:, None]
        channels.append((names[name], path, mode, times, vals))
    if not channels:
        raise ValueError("This clip has no bone keyframes.")
    start, stop = min(c[3][0] for c in channels), max(c[3][-1] for c in channels)
    for a in anim.joints.values():
        a.tracks = []
    for joint, path, mode, times, values in channels:
        a = anim.joints.setdefault(joint, hsd.AnimObj())
        a.end = float(end)
        samples = [sample(times, values, t, mode, path == 'rotation') for t in np.linspace(start, stop, end+1)]
        if path == 'rotation':
            samples = np.unwrap([hsd.mat_decompose(np.array(io.node_matrix({'rotation': q}))[:3].flatten())[1]
                                 for q in samples], axis=0)
        first = {'rotation': 1, 'translation': 5, 'scale': 8}[path]
        for axis, v in enumerate(np.asarray(samples).T):
            if np.ptp(v) < 1e-6:
                v = v[:1]
            keys = [(2, float(x), 0., int(i+1 < len(v))) for i, x in enumerate(v)]
            a.tracks.append(hsd.Track(first+axis, keys))


def apply_actions(model, g, clips, swaps, borrow=()):
    for dest, index, path in borrow:
        _, other = read(Path(path))
        if len(model.joints) != len(other.joints):
            raise ValueError("The motion source has a different number of bones.")
        for i, (a, b) in enumerate(zip(model.joints, other.joints)):
            if a.parent != b.parent or not np.allclose(hsd.mat_srt(a.scale, a.rot, a.pos),
                                                       hsd.mat_srt(b.scale, b.rot, b.pos), atol=.001):
                raise ValueError(f"The motion source differs at bone j{i}. Choose the same base skeleton.")
        if not 0 <= int(dest) < len(model.animations) or not 0 <= int(index) < len(other.animations):
            raise ValueError("The selected slot does not exist in the model.")

        to, src = model.animations[int(dest)], other.animations[int(index)]
        to.joints, to.joint_flags, to.bounds = src.joints, src.joint_flags, src.bounds
    animations = g.doc.get('animations', []) if g else []
    def slot(x):
        n = int(x)
        if not 0 <= n < len(model.animations):
            raise ValueError(f"Slot {n} is not in this model.")
        return n
    for spec in clips:
        number, sep, name = spec.partition('=')
        choices = [a for a in animations if a.get('name') == name]
        if not sep or len(choices) != 1:
            raise ValueError(f"Choose one named animation for {spec}. Available clips: " +
                             ', '.join(a.get('name', '?') for a in animations))
        apply_clip(g, choices[0], model, slot(number), {f'j{i}': i for i in range(len(model.joints))})
    for spec in swaps:
        x, y = map(slot, spec.split(':'))
        a, b = model.animations[x], model.animations[y]
        for attr in ('joints', 'joint_flags', 'bounds'):
            left, right = getattr(a, attr), getattr(b, attr)
            setattr(a, attr, right)
            setattr(b, attr, left)


def convert(base, mesh, out, clips=(), swaps=(), size=128, borrow=()):
    if out.suffix.lower() != '.pkx' or out.resolve() in (base.resolve(), mesh.resolve() if mesh else None):
        raise ValueError("Choose a different output .pkx file. The source stays untouched.")
    pkx, model = read(base, meshes=not mesh)
    with tempfile.TemporaryDirectory() as temp:
        path = Path(temp) / 'candidate.pkx'
        if mesh:
            g = source(mesh)
            mapping = validate(g, model)
            with contextlib.redirect_stdout(sys.stderr):
                io.swap(str(base), str(mesh), str(path), joint_map=mapping, tex_size=size, rig_space=True, source=g,
                        prepare=lambda m: apply_actions(m, g, clips, swaps, borrow))
        else:
            apply_actions(model, None, clips, swaps, borrow)
            pkx.archive, _ = io.hsd_write.write_archive(model)
            path.write_bytes(pkx.build())
        data = path.read_bytes()
        if len(data) > LIMIT:
            raise ValueError(f"Converted model is {len(data):,} bytes. The limit is 614,400. Reduce triangles or texture size.")
        _, check = read(path, meshes=True)
        if len(check.animations) != len(model.animations) or not check.meshes:
            raise ValueError("The converted model could not be verified. Nothing was saved.")
        report = describe(check)
        report.update(bytes=len(data), triangles=sum(len(m.tris) for m in check.meshes))
        atomic(out, data)
        return report


def require_iso(disc):
    if disc.suffix.lower() not in ('.iso', '.gcm'):
        raise ValueError("This preview needs an uncompressed .iso or .gcm disc image.")


def catalog(disc, out):
    require_iso(disc)
    with disc.open('rb') as f:
        f.seek(0x424)
        offset, size = struct.unpack('>II', f.read(8))
        if size > MAX_SOURCE:
            raise ValueError("Invalid disc directory")
        f.seek(offset)
        table = f.read(size)
    count = io._be32(table, 8)
    if count * 12 > len(table):
        raise ValueError("Invalid disc directory")
    names = table[count * 12:]
    files = set()
    for i in range(1, count):
        entry = io._be32(table, i * 12)
        if entry >> 24:
            continue
        name = names[entry:names.index(b'\0', entry)].decode('latin1').lower()
        if name.startswith('pkx_') and name.endswith('.fsys') and name.isprintable():
            files.add(name)
    atomic(out, '\n'.join(sorted(files)).encode())
    return dict(models=len(files))


def colors(model, mesh, tris):
    textures = model.materials[mesh.material].textures
    if textures and all(v.uv is not None for v in mesh.verts):
        im = model.images[textures[0].image]
        try:
            pixels = io.gx_tex.decode(im.format, im.width, im.height, im.data)
            uv = np.array([v.uv for v in mesh.verts])[tris].mean(axis=1) % 1
            x, y = (uv * [im.width, im.height]).astype(int).T
            return pixels[y, x, :3]
        except (KeyError, ValueError, NotImplementedError):
            pass
    return np.full((len(tris), 3), [156, 201, 227])


def sheet(model, slot, out):
    """Sixteen evenly spaced poses. Keep the camera still as the bounds change."""
    from PIL import Image, ImageDraw
    anim = model.animations[slot]
    faces, palette, offset = [], [], 0
    for mesh in model.meshes:
        if model.joints[mesh.joint].hidden:
            continue
        if mesh.tris:
            indices = np.asarray(mesh.tris)
            faces.append(indices + offset)
            palette.append(colors(model, mesh, indices))
        offset += len(mesh.verts)
    if not faces or offset > 150000 or sum(map(len, faces)) > 60000:
        raise ValueError("Preview needs a visible mesh of up to 60,000 triangles.")
    faces, palette = np.concatenate(faces), np.concatenate(palette)
    view = np.array([[.82, .10, -.56], [0, -.985, -.173], [.57, -.14, .81]])
    poses = []
    for i in range(16):
        world = hsd.pose_at(model, anim, i * duration(anim) / 16)
        poses.append(np.concatenate([p for p in hsd.skin_positions(model, world) if p]) @ view)
    low, high = np.min(poses, axis=(0, 1)), np.max(poses, axis=(0, 1))
    scale = 284 / max(.001, max((high - low)[:2]))
    image = Image.new("RGB", (1280, 1280), "#182433")
    draw = ImageDraw.Draw(image)
    for i, pose in enumerate(poses):
        triangles = ((pose - (high + low) / 2) * scale)[faces]
        normals = np.cross(triangles[:, 1] - triangles[:, 0], triangles[:, 2] - triangles[:, 0])
        light = abs(normals @ [-.35, -.68, .64]) / np.maximum(.0001, np.linalg.norm(normals, axis=1))
        rgb = np.clip(palette * (.54 + light[:, None] * .58), 0, 255).astype(int).tolist()
        xy = (triangles[:, :, :2] + [160 + 320 * (i % 4), 160 + 320 * (i // 4)]).reshape(-1, 6).tolist()
        for j in triangles[:, :, 2].mean(axis=1).argsort():
            draw.polygon(xy[j], tuple(rgb[j]))
    image.save(out)


def preview(args):
    work = args.out
    work.mkdir(parents=True, exist_ok=True)
    base = args.base
    if args.disc:
        require_iso(args.disc)
        if not base.name.lower().startswith('pkx_') or base.suffix.lower() != '.fsys':
            raise ValueError("Choose a Pokemon archive.")
        data = io.disc_file(args.disc, base.name)
        entry = next((e for e in io.fsys_entries(data) if e['type'] == 15), None)
        if not entry or entry['size'] > MAX_SOURCE:
            raise ValueError("This archive does not contain a Pokemon model.")
        base = work / 'disc.pkx'
        atomic(base, io.fsys_extract(data, entry))
    target = work / 'preview.pkx'
    if target.resolve() == base.resolve() or (args.mesh and args.mesh.resolve() == target.resolve()):
        raise ValueError("Choose a separate preview folder.")
    if args.mesh or args.swap or args.clip or args.borrow:
        convert(base, args.mesh, target, args.clip, args.swap, args.texture_size, args.borrow)
    else:
        read(base)
        atomic(target, base.read_bytes())
    _, model = read(target, True)
    if not 0 <= args.slot < len(model.animations):
        raise ValueError("Choose a slot in this model.")
    sheet(model, args.slot, work / 'sheet.png')
    names = [a.get('name', '') for a in source(args.mesh).doc.get('animations', [])] if args.mesh else []
    meta = [len(model.joints), len(model.animations), target.stat().st_size,
            duration(model.animations[args.slot]), sum(len(m.tris) for m in model.meshes)]
    atomic(work / 'info.txt', (' '.join(map(str, meta)) + '\n' +
           '\n'.join(n for n in names if n and n.isprintable())).encode())
    return describe(model)


def main():
    p = argparse.ArgumentParser(description=__doc__)
    sub = p.add_subparsers(dest='command', required=True)
    for cmd in ('inspect', 'skeleton', 'convert', 'edit', 'preview', 'catalog'):
        s = sub.add_parser(cmd)
        s.add_argument('base', type=Path)
        if cmd == 'convert':
            s.add_argument('mesh', type=Path)
        if cmd == 'preview':
            s.add_argument('--disc', type=Path)
            s.add_argument('--mesh', type=Path)
            s.add_argument('--slot', type=int, default=0)
        if cmd in ('convert', 'preview'):
            s.add_argument('--clip', action='append', default=[], metavar='SLOT=NAME')
            s.add_argument('--texture-size', type=int, choices=(32, 64, 128, 256), default=128)
        if cmd in ('convert', 'edit', 'preview'):
            s.add_argument('--borrow', nargs=3, action='append', default=[], metavar=('DEST', 'SOURCE', 'PKX'))
            s.add_argument('--swap', action='append', default=[], metavar='SLOT:SLOT')
        if cmd != 'inspect':
            s.add_argument('out', type=Path)
    args = p.parse_args()
    if args.command == 'preview':
        info = preview(args)
    elif args.command == 'catalog':
        info = catalog(args.base, args.out)
    elif args.command == 'inspect':
        info = describe(read(args.base)[1])
        info['bytes'] = args.base.stat().st_size
    elif args.command == 'skeleton':
        if args.out.suffix.lower() != '.glb' or args.out.resolve() == args.base.resolve():
            raise ValueError("Choose a new .glb file for the Blender rig.")
        model = read(args.base)[1]
        export_rig(model, args.out)
        info = describe(model)
    else:
        info = convert(args.base, getattr(args, 'mesh', None), args.out, getattr(args, 'clip', []),
                       args.swap, getattr(args, 'texture_size', 128), args.borrow)
    print(json.dumps(info))


if __name__ == '__main__':
    try:
        main()
    except (OSError, ValueError, KeyError, TypeError, AttributeError, IndexError, struct.error, OverflowError,
            RecursionError, np.linalg.LinAlgError) as error:
        sys.exit(f"Model import: {error}")

    except Exception as error:
        sys.exit(f"Model import: could not read this file ({type(error).__name__}).")
