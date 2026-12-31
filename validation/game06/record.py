"""Record exactly one gate against a committed implementation. Keep the pack's row order."""
import argparse,csv,subprocess
from pathlib import Path
p=argparse.ArgumentParser()
for field in ('id','status','expected','observed','reproduction','evidence'):p.add_argument(field)
p.add_argument('--blocker',default='')
p.add_argument('--perf',default='')
a=p.parse_args()
assert a.status in ('PASS','IN_PROGRESS','FAIL','BLOCKED')
root=Path(__file__).resolve().parent
path=root/'STATUS.csv'
rows=list(csv.DictReader(path.open(encoding='utf-8-sig')))
assert len(rows)==len(set(row['id'] for row in rows))==137
row=next(row for row in rows if row['id']==a.id)
for f in a.evidence.split('|'):assert (root/f).exists(),f
assert a.status!='BLOCKED' or a.blocker
row.update(vars(a),commit=subprocess.check_output(['git','rev-parse','HEAD'],cwd=root,text=True).strip())
with path.open('w',newline='',encoding='utf-8-sig') as file:
    w=csv.DictWriter(file,fieldnames=row.keys(),lineterminator='\n')
    w.writeheader();w.writerows(rows)
