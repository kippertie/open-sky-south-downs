"""Select complete sets of inspection pictures by book code or subject."""
import csv,sys,re
from pathlib import Path
def select(batch,rule):
    with batch.with_suffix('.csv').open() as f:
        r=csv.DictReader(f)
        rows=[row for row in r if re.fullmatch(rule,row["code"])]
    want={row['view'] for row in rows}
    shots=batch.with_suffix('.txt')
    keep=[line for line in shots.read_text().splitlines() if line.split()[0] in want]
    if not keep or len(want)!=len(keep):raise ValueError(rule)
    shots.write_text('\n'.join(keep)+'\n')
    with batch.with_suffix('.csv').open('w')as f:
        w=csv.DictWriter(f,fieldnames=rows[0].keys())
        w.writeheader()
        w.writerows(rows)
if __name__=='__main__':select(Path(sys.argv[1]),sys.argv[2])
