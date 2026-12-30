"""Generate and exercise the sample mod with the check runner's private settings and card."""
import argparse
import json
from pathlib import Path
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'tools/examples'))
import pebble_pet


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--disc', type=Path, required=True)
    parser.add_argument('--port', type=Path, required=True)
    args = parser.parse_args()
    disc, port = args.disc.resolve(), args.port.resolve()
    pm = pebble_pet.pm
    archive = pm.io.disc_file(disc, 'pkx_poppo.fsys')
    entry = next(e for e in pm.io.fsys_entries(archive) if e['type'] == 15)
    with tempfile.TemporaryDirectory(dir=ROOT / 'build') as work:
        folder = Path(work)
        base = folder / 'base.pkx'
        base.write_bytes(pm.io.fsys_extract(archive, entry))
        pebble_pet.build(base, folder / 'mod')
        pt = dict(format=1, engine='faithful', mods=[dict(id='pebble_pet', name='Pebble Pet',
                  version='0.1.0', applies='new_playthrough')], challenges=[], chosen_by='run',
                  setup_changed=[], save=dict(trainer='MICHAEL', trainer_id=23826, secret_id=39407))
        (folder / 'pt.json').write_text(json.dumps(pt))
        rel = folder.relative_to(ROOT).as_posix()
        check = folder / 'pebble.txt'
        check.write_text(f"""tags mods
savepoint 430_Poke_Spot_Rock_opens
mod %REPO%/{rel}/mod
mod %REPO%/tools/mods/lead-follows
cardfile {rel}/pt.json playthroughs/Card A/pt_99ef5d12_f05efd02.json
settings preset = custom
settings based_on = original
settings [system]
settings disc_timing = fast
probes tools/party_probes.txt
env XD_DETERMINISTIC=1
env XD_DISC_TIMING=fast
env XD_DEV_MENU=1
env XD_INPUT_CLOCK=frames
env XD_FOLLOWER_LOG=1
env XD_RNG_SEED=1234abcd@6300
env XD_DEV_ACTIONS=5200:partyset 1 415 10,5240:setmoves 1 33 15,5370:warp 0xA9 0,6470:battle 216
input 5600:up:10,5720:left:12,5840:down:10,{','.join(f'{i}:a' for i in range(6960, 8401, 60))}
reaches 8410
log [mods] added: pokemon_data "Pebble"
log [disc overlay] the game reads pkx_m5001.fsys from a mod
log [puppet] species 415: model 419 loaded
log [dev menu] done: battle 216
nolog *** Crash
nolog [mods] problem
nolog allocation failed
""")
        return subprocess.call([sys.executable, 'tools/check_run.py', '--draw', '--disc', disc, '--port', port, check], cwd=ROOT)


if __name__ == '__main__':
    sys.exit(main())
