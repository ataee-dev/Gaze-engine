"""Reassemble downloaded archives locally, checking each against the original SHA-256."""
from pathlib import Path
import hashlib
import sys
import shutil
import tempfile

root = Path(__file__).resolve().parent
sums = dict(line.split()[::-1] for line in (root / "SHA256SUMS.txt").read_text().splitlines())
for name, count in [("GSR_Workshop.zip", 5), ("GSR_0.3.0.tar.zst", 35)]:
    if sys.argv[1:] and name not in sys.argv[1:]:
        continue
    dest = root / name
    if not dest.exists():
        with tempfile.TemporaryDirectory(dir=root) as folder:
            temp = Path(folder) / name
            with temp.open("wb") as target:
                for i in range(1, count + 1):
                    with (root / "Parts" / f"{name}.{i:03d}").open("rb") as part:
                        shutil.copyfileobj(part, target)
            if hashlib.sha256(temp.read_bytes()).hexdigest() != sums[name]:
                sys.exit("Checksum mismatch for " + name)
            temp.rename(dest)
    if hashlib.sha256(dest.read_bytes()).hexdigest() != sums[name]:
        sys.exit("Existing file differs: " + name)
    print("Verified", name)
