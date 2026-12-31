"""Stage a portable two-platform editor and independently launchable game collections."""
import hashlib,json,sys,shutil,os,subprocess,zipfile,stat
from pathlib import Path
linux,windows,root,out=map(lambda a:Path(a).resolve(),sys.argv[1:5])
src=Path.cwd()
out.mkdir(exist_ok=True)
stage=root/'Gaze-Studio-0.6'
stage.mkdir(exist_ok=True)
def copy(source,destination):
    destination.parent.mkdir(parents=True,exist_ok=True)
    if source.is_dir():
        shutil.copytree(source,destination,dirs_exist_ok=True,ignore=shutil.ignore_patterns('__pycache__','*.pyc'))
    else:shutil.copy2(source,destination)
def archive(name,inputs):
    with zipfile.ZipFile(out/(name+'.zip'),'w',compression=zipfile.ZIP_DEFLATED,compresslevel=4) as z:
        for file,target in inputs:
            if file.is_file():z.write(file,target)
            else:
                for f in sorted(file.rglob('*')):
                    if f.is_file():z.write(f,Path(target)/f.relative_to(file))
    with zipfile.ZipFile(out/(name+'.zip')) as z:assert not z.testzip()
    print('validated',name,flush=True)
for path in ['assets','lib','samples/game06','studio/fonts','studio/projects','studio/scripts','studio/sdk','studio/plugins','studio/src','tests/assets/wing','third_party/glm','src','docs/Studio-06-fa.md','docs/GameSDK.md','docs/Credits.md','docs/Assets-06.md']:
    copy(src/path,stage/path)
for bin,items in [(linux,['GazeEngine','gaze-studio','gaze-cli','plugins/beacon.so','plugins/halation.so']),(windows,['GazeEngine.exe','GazeStudio.exe','gaze-cli.exe','plugins/beacon.dll','plugins/halation.dll'])]:
    for f in items:copy(bin/f,stage/f)
copy(src/'packaging/LICENSES.txt',stage/'LICENSES.txt')
copy(src/'docs/Studio-06-fa.md',stage/'README-fa.md')
(stage/'Studio.sh').write_text('''#!/bin/sh
set -eu
cd "$(dirname "$0")"
chmod +x ./gaze-studio ./gaze-cli ./GazeEngine
exec ./gaze-studio --project samples/game06/CoastalSkies/CoastalSkies.gaze --from 0 --page project "$@"
''')
(stage/'Studio.sh').chmod(0o755)
(stage/'Studio.cmd').write_bytes(b'@echo off\r\ncd /d "%~dp0"\r\nGazeStudio.exe --project samples/game06/CoastalSkies/CoastalSkies.gaze --from 0 --page project %*\r\n')
with (root/'editor-package.log').open('w') as log:
    for exe in ['GazeEngine','gaze-cli','gaze-studio']:
        libs=subprocess.check_output(['ldd',stage/exe],text=True)
        print(libs,file=log)
        assert 'not found' not in libs and str(stage/'lib') in libs
    subprocess.run([stage/'Studio.sh','--ui-shot',out/'Studio.png','--size','1440','900','--quality','low'],cwd=root,stdout=log,stderr=log,check=True)
    for file in sorted((stage/'samples/game06').glob('*/*.gaze')):
        subprocess.run([stage/'gaze-cli','check',file],cwd=stage,stdout=log,stderr=log,check=True)
        subprocess.run([stage/'gaze-studio','--project',file,'--from','0','--page','scene','--size','1280','800','--ui-shot',root/'proof'/file.stem/'studio.png','--quality','low'],cwd=stage,stdout=log,stderr=log,check=True)
extras=[(src/'docs/Studio-06-fa.md','README-fa.md'),(src/'docs/Assets-06.md','CREDITS.md'),(src/'lib/LICENSE.txt','GLFW-Linux.txt')]
for target in ['linux-x64','windows-x64']:
    location=root/'games'
    inputs=[(p/target,p.name) for p in sorted(location.iterdir())]
    archive('Games-'+target,inputs+extras)
archive('Gaze-Studio-0.6',[(stage,stage.name)])
archive('Editable-Projects',[(src/'samples/game06','samples/game06'),(src/'studio/projects/Aerofoil.gaze','studio/projects/Aerofoil.gaze')]+extras)
