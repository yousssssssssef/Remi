"""Check the review bundle against working files. Use --pack to write an offline handoff."""
import csv, hashlib, os, re, sys
from pathlib import Path
from zipfile import ZipFile, ZIP_DEFLATED
from urllib.parse import unquote, urlsplit

pcb=Path(__file__).resolve().parents[1]
hw=pcb.parent
root=hw.parent

def require(ok,reason):
    if not ok:raise SystemExit(f'FAIL {reason}')

def digest(p):
    return hashlib.sha256(p.read_bytes()).hexdigest()

def rows(file):
    with (pcb/file).open(encoding='utf-8-sig',newline='') as f:return list(csv.reader(f))

def compare(name,directory,wanted):
    with ZipFile(pcb/name) as z:
        require(z.testzip() is None,name)
        require(sorted(z.namelist())==sorted(wanted),name+' members')
        for key in wanted:
            require(z.read(key)==(pcb/directory/key).read_bytes(),f'Stale {name} / {key}')

factory=pcb/'remi-v4.2-gerbers.zip'
require(digest(factory) in (pcb/'verification.txt').read_text(),'Factory digest')
compare(factory.name,'fab',[p.name for p in (pcb/'fab').glob('remi-*')])
for row in (pcb/'cnc/SHA256SUMS').read_text().splitlines():
    expected,key=row.split(maxsplit=1)
    require(digest(pcb/'cnc'/key)==expected,key)
common=['README.txt','checks.txt','copper-up.png']+['gerbers/'+p.name for p in (pcb/'cnc/gerbers').glob('*') if not p.name.startswith('.')]
compare('Remi-4.2C-engraving-Gerbers.zip','cnc',common)
compare('Remi-4.2C-GRBL-simulation.zip','cnc',common+['SHA256SUMS']+['GRBL_SIMULATION_ONLY/'+p.name for p in (pcb/'cnc/GRBL_SIMULATION_ONLY').glob('*.nc')])
for key in ('remi-Edge_Cuts.gbr','remi-NPTH.drl'):
    require(digest(pcb/'fab'/key)==digest(pcb/'cnc/gerbers'/key),'Shared profile or drills')
for key in ('remi-v4.2-assembly.pdf','print-1to1.pdf','case/remi.3mf'):
    require(digest(pcb/key) in (pcb/'verification.txt').read_text(),key)
for item in (pcb/'model').glob('*.svg'):
    require(digest(item)==digest(pcb/'case/project'/(item.name+'.txt')),item.name)
require(digest(hw/'firmware/Remi_Device/cam_link.h')==digest(hw/'firmware/Remi_Cam_Wired/cam_link.h'),'Camera definitions')
bom,eg=rows('components.csv')[1:],rows('egypt/Remi-EG.csv')[1:]
require(len(bom)==len(eg)==28,'BOM length')
require({x[0] for x in bom}=={x[0] for x in eg},'BOM references')
for key,qty,*_ in bom:
    if qty.isdigit():require(next(x[1] for x in eg if x[0]==key)==qty,key)
require(len(rows('pin-audit.csv'))==113,'Pin audit')
require(len(rows('docs/first-article.csv'))==21,'First article')
for doc in (pcb/'README.md',pcb/'IMPLEMENTATION.md',pcb/'docs/RESEARCH.md',pcb/'docs/REBUILD.md',pcb/'egypt/README.md',pcb/'case/FIT.md'):
    for href in re.findall(r'\]\(([^)]+)\)|<img src="([^"]+)"',doc.read_text()):
        url=urlsplit(href[0] or href[1])
        if not url.scheme and url.path:require((doc.parent/unquote(url.path)).exists(),f'{doc.name} -> {url.path}')
print('PASS factory and CNC archives, shared geometry, BOM, PDFs, artwork, camera headers and handbook links')
if '--pack' in sys.argv:
    files=set()
    def add(p):
        require(p.is_file() and not p.is_symlink(),str(p))
        require(p.name not in ('secrets.h','.env') and not p.name.startswith('.env.'),str(p))
        files.add(p)
    for p in pcb.rglob('*'):
        parts=p.relative_to(pcb).parts
        if not p.is_file() or any(k.startswith('.') or k=='__pycache__' for k in parts):continue
        if len(parts)>1 and parts[0] not in ('docs','fab','model','case','cnc','egypt'):continue
        if parts[0]=='egypt' and p.name not in ('Remi-EG.html','Remi-EG.pdf','Remi-EG.csv','README.md','make.py','render.sh','sources.txt','C3.jpg','Q1.jpg','CAM.jpg','MIC.jpg','BOOST.jpg'):continue
        if p.name in ('remi-v4.2-review.zip',):continue
        add(p)
    for d in ('Remi_Device','Remi_Cam_Wired'):
        for p in (hw/'firmware'/d).iterdir():
            if p.suffix in ('.h','.ino','.cpp','.c') and p.name!='secrets.h':add(p)
    for p in (hw/'test').iterdir():
        if p.suffix in ('.cpp','.sh','.mjs'):add(p)
    for name in ('preview/sample_backend.h','preview/screens.png','remi-2.0.ysflab','docs/s3-build.md','docs/bench-log.md','docs/audio-quality.md','docs/voice-architecture.md','docs/breadboard-map.svg','.gitignore'):add(hw/name)
    for name in ('brand/mascot.png','brand/wordmark.png','fonts/DMSans.ttf','fonts/DMSans-SemiBold.ttf','fonts/DMSans-LICENSE.txt'):add(root/'mobile-app/assets'/name)
    add(pcb/'.gitignore')
    entries={p.relative_to(root).as_posix():p for p in sorted(files)}
    sha=''.join(f'{digest(p)}  {k}\n' for k,p in entries.items())
    target=hw/'Remi-hardware-4.2-review.zip'
    temp=target.with_suffix('.zip.tmp')
    with ZipFile(temp,'w',ZIP_DEFLATED,compresslevel=7) as z:
        z.writestr('START-HERE.txt','Remi 4.2 and 4.2C prototype review\n\nStart with hardware/pcb-v42/Remi-hardware.pdf or README.md in that directory. The other PDFs cover purchasing, wiring and true-size fit. Keep factory and CNC layers separate. The NC files are for simulation only. Physical checks are pending.\n\nThe package contains the two active sketches, host tests, editable design sources, build inputs and workshop outputs. Older bench notes may link back to historical projects available in the full repository. Local credentials and firmware binaries are excluded.\n\nFrom the extracted root, run shasum -a 256 -c SHA256SUMS to verify the contents.\n')
        z.writestr('SHA256SUMS',sha)
        for name,p in entries.items():z.write(p,name)
    with ZipFile(temp) as z:
        require(z.testzip() is None,'review ZIP')
        require(not any(n.endswith('/secrets.h') for n in z.namelist()),'private configuration')
    os.replace(temp,target)
    print('PASS',len(entries),'files plus index and manifest',target.name,digest(target))
