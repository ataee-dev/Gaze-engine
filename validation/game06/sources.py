"""Archive the committed SDK, sibling app, test evidence and incremental Git histories."""
from pathlib import Path
import subprocess
import sys
import tempfile
from zipfile import ZipFile, ZIP_DEFLATED

engine=Path.cwd()
apps=Path(sys.argv[1]).resolve()
out=Path(sys.argv[2]).resolve()
out.mkdir(exist_ok=True,parents=True)
validation=Path('validation/game06')
bases=(validation/'runs/F01/heads.txt').read_text().splitlines()
def git(root,*args):
    return subprocess.check_output(['git','-C',str(root),*map(str,args)])
def files(root):
    for entry in git(root,'ls-files','-z').decode().split('\0'):
        if not entry:continue
        p=Path(entry)
        if p.name.lower()=='f458.glb':
            raise ValueError('Optional external asset must not be tracked')
        if root==engine and (p.parts[0] in ('screenshots','GazeGameAssets') or entry in ('GazeEngine','PhysicsDemo','gaze-studio','vesper','solis','plugins/halation.so')):
            continue
        yield p
projects=[(engine,'Gaze-engine',bases[0]),(apps,'Gaze-Breakwater',bases[1])]
for root,_,_ in projects:
    if git(root,'status','--short','--untracked-files=no').strip():
        raise RuntimeError(f'Commit your changes first in {root}')
source=out/'Gaze-Source-0.6.zip'
proof=out/'Evidence.zip'
patch=out/'Gaze-Commits.zip'
with tempfile.TemporaryDirectory() as tmp, ZipFile(source,'w',ZIP_DEFLATED,compresslevel=2) as src, ZipFile(proof,'w',ZIP_DEFLATED,compresslevel=2) as results, ZipFile(patch,'w') as revisions:
    heads=[]
    for root,name,base in projects:
        head=git(root,'rev-parse','HEAD').decode().strip()
        branch=git(root,'branch','--show-current').decode().strip()
        heads.append(f'{name} {branch}\nbase {base}\nhead {head}\n')
        log=git(root,'log','--reverse','--format=%H %s',base+'..HEAD')
        src.writestr(name+'-commits.txt',log)
        archive=Path(tmp)/(name+'.bundle')
        git(root,'bundle','create',archive,base+'..'+branch)
        git(root,'bundle','verify',archive)
        revisions.write(archive,archive.name)
        for p in files(root):
            src.write(root/p,Path(name)/p)
            if root==engine and validation in p.parents:results.write(root/p,p)
    src.write(validation/'release-report.md','README-0.6-fa.md')
    for z in (src,results,revisions):z.writestr('REVISIONS.txt','\n'.join(heads))
for target in [source,proof,patch]:
    with ZipFile(target) as archive:
        if archive.testzip() is not None:raise ValueError(target)
        print(target.name,len(archive.namelist()),target.stat().st_size,flush=True)
