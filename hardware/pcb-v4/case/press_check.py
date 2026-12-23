"""Check the fully depressed dial in a temporary model, keeping the bushing fixed."""
import os
from pathlib import Path
import shutil
import subprocess
from tempfile import TemporaryDirectory

base = Path(__file__).resolve().parent
with TemporaryDirectory() as tmp:
    project = Path(tmp) / 'project'
    shutil.copytree(base/'project', project)
    # The cap seats on the shaft end. Only the shaft and cap move during a click.
    for name, start, end in [('knob_board', 'extrude(shaft_plan, 3.6)', 'extrude(shaft_plan, 2.6)'),
                             ('knob', 'xy(15.6)', 'xy(14.6)')]:
        path = project/f'{name}.part.txt'
        data = path.read_text()
        if data.count(start) != 1:
            raise ValueError(f'Check datum for {name}')
        path.write_text(data.replace(start,end))
    pose = ','.join(v+'_opens=0' for v in 'front glass screen knob barrier power back ring'.split())
    result = subprocess.run([os.environ.get('CAD','cad'),str(project),'--pose',pose,
        '--check','no_collisions(sweep: [])','--gap','knob:shell,knob_board'],stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True)
    if result.returncode or 'CHECK no_collisions(sweep: []): passes.' not in result.stdout:
        raise SystemExit(result.stdout)
    print('Modeled press: 1.0 mm')
    for line in result.stdout.splitlines():
        if line.startswith(('CHECK ','GAP to ')): print(line)
