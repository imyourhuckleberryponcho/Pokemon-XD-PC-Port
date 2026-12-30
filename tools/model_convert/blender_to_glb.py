"""Export a local Blender, FBX, OBJ or glTF model as a self-contained GLB."""

import argparse
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile


def export_scene(source, target):
    import bpy

    suffix = source.suffix.lower()
    if suffix == ".blend":
        result = bpy.ops.wm.open_mainfile(filepath=str(source), load_ui=False, use_scripts=False)
    else:
        bpy.ops.wm.read_factory_settings(use_empty=True)
        if suffix == ".fbx":
            result = bpy.ops.import_scene.fbx(filepath=str(source))
        elif suffix == ".obj":
            result = bpy.ops.wm.obj_import(filepath=str(source))
        else:
            result = bpy.ops.import_scene.gltf(filepath=str(source))
    if "FINISHED" not in result:
        raise RuntimeError(f"Blender could not open {source.name}")

    result = bpy.ops.export_scene.gltf(
        filepath=str(target), export_format="GLB", export_skins=True,
        export_def_bones=False, export_animations=True, export_all_influences=True,
    )
    if "FINISHED" not in result or not target.is_file():
        raise RuntimeError("Blender could not export a GLB")


def find_blender(explicit):
    if explicit:
        return explicit
    executable = shutil.which("blender")
    if executable:
        return executable
    if sys.platform == "win32":
        directory = Path(os.environ.get("ProgramFiles", r"C:\Program Files")) / "Blender Foundation"
        installs = sorted(directory.glob("Blender */blender.exe"), reverse=True)
        if installs:
            return str(installs[0])
    if sys.platform == "darwin":
        executable = Path("/Applications/Blender.app/Contents/MacOS/Blender")
        if executable.is_file():
            return str(executable)
    raise ValueError("Install Blender or provide its executable with --blender.")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--blender", metavar="EXECUTABLE", help="path to an installed Blender executable")
    args = parser.parse_args()
    source = args.source.resolve(strict=True)
    output = args.output.absolute()
    if not source.is_file() or source.suffix.lower() not in {".blend", ".fbx", ".obj", ".gltf", ".glb"}:
        raise ValueError("Choose a .blend, .fbx, .obj, .gltf or .glb input file.")
    if output.suffix.lower() != ".glb":
        raise ValueError("Choose a .glb output path.")
    if os.path.lexists(output):
        raise FileExistsError(f"Output already exists: {output}")

    executable = find_blender(args.blender)
    output.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="blender_glb_", dir=output.parent) as directory:
        staged = Path(directory) / "model.glb"
        subprocess.run([
            executable, "--background", "--factory-startup", "--disable-autoexec",
            "--python-exit-code", "1", "--python", str(Path(__file__).resolve()),
            "--", str(source), str(staged),
        ], check=True)

        with staged.open("rb") as src:
            if src.read(4) != b"glTF":
                raise ValueError("Blender did not produce a GLB file.")
            src.seek(0)
            dest = output.open("xb")
            try:
                with dest:
                    shutil.copyfileobj(src, dest)
            except BaseException:
                output.unlink()
                raise
    print(f"Wrote {output}")


if __name__ == "__main__":
    if "blender" in sys.modules or "bpy" in sys.modules:
        export_scene(*map(Path, sys.argv[sys.argv.index("--") + 1:]))
    else:
        try:
            main()
        except subprocess.CalledProcessError as error:
            sys.exit(f"Blender conversion failed with exit code {error.returncode}.")
        except (OSError, ValueError) as error:
            sys.exit(f"Blender conversion: {error}")
