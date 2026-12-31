"""Refresh embedded gameplay after editing Lua. Mesh revisions use author.py then workshop.py."""
import json
from pathlib import Path
home=Path(__file__).resolve().parent
path=home/'CoastalSkies.gaze'
obj=json.loads(path.read_bytes())
header='\n'.join(obj['script'].splitlines()[:3])+'\n'
obj['script']=header+'\n'.join((home/name).read_text(encoding='utf8') for name in (home/'scripts.txt').read_text().splitlines())
path.write_text(json.dumps(obj,indent=2,ensure_ascii=False),encoding='utf8')
