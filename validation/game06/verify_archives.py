"""Verify shipped ZIP bytes and run Linux games in an extracted tree with a new user."""
from pathlib import Path
import hashlib
import json
import os
import subprocess
import sys
import tempfile
import zipfile

def sha(data):
    return hashlib.sha256(data).hexdigest()

def check(ok, message):
    if not ok:
        raise ValueError(message)

dist=Path(sys.argv[1]).resolve()
source=Path('samples/game06')
projects=sorted(source.glob('*/*.gaze'))
check(len(projects)==5,'missing sample project')
with zipfile.ZipFile(dist/'Gaze-Studio-0.6.zip') as studio, zipfile.ZipFile(dist/'Editable-Projects.zip') as editable:
    prefix='Gaze-Studio-0.6/'
    for z in (studio,editable):
        check(z.testzip() is None, z.filename)
    for path in source.rglob('*'):
        if path.is_file() and path.suffix in {'.gaze','.gltf','.py','.json','.lua'}:
            key=path.as_posix()
            check(path.read_bytes()==editable.read(key)==studio.read(prefix+key), key)
    print('Editable game data matches Studio, projects archive and source.')
    for platform,player in [('linux','GazeEngine'),('windows','GazeEngine.exe')]:
        with zipfile.ZipFile(dist/f'Games-{platform}-x64.zip') as games:
            check(games.testzip() is None,games.filename)
            host=sha(studio.read(prefix+player))
            for project in projects:
                name=project.stem
                entries={f[len(name)+1:] for f in games.namelist() if f.startswith(name+'/')}
                manifest=json.loads(games.read(name+'/manifest.json'))
                check(manifest['name']==name and manifest['platform']==platform, name)
                check(entries==set(manifest['files'])|{'manifest.json'},name)
                for key,entry in manifest['files'].items():
                    data=games.read(name+'/'+key)
                    check(sha(data)==entry['sha256'] and len(data)==entry['bytes'],name+'/'+key)
                check(sha(games.read(name+'/'+player))==host,name+' player differs')
                check(games.read(name+'/assets/0/geometry.gltf')==project.with_name('geometry.gltf').read_bytes(),name+' mesh')
                print(platform,name,len(entries)-1,'manifest checks passed, shared player',host,flush=True)
                if platform!='linux':
                    continue
                with tempfile.TemporaryDirectory(prefix='بازی آزمایشی ') as tmp:
                    folder=Path(tmp)
                    for key in entries:
                        games.extract(name+'/'+key,folder)
                    env=dict(os.environ,GAZE_USER_DATA=str(folder/'new user'))
                    command=['sh',str(folder/name/'Play.sh'),'--replay',str(project.resolve().with_name('win.json')),'--capture',str(folder/'won.png')]
                    subprocess.run(command,env=env,cwd=folder,check=True)
                    check((folder/'won.png').stat().st_size>100,name+' frame')
                    print(name,'extracted Linux replay passed',flush=True)
