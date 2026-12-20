"""Export only the committed project. Local keys and saves stay out of checkpoints."""
import argparse
from pathlib import Path
import subprocess

root = Path(__file__).resolve().parents[1]
parser = argparse.ArgumentParser()
parser.add_argument('--out', type=Path, required=True)
target = parser.parse_args().out.resolve()
target.parent.mkdir(parents=True, exist_ok=True)
with target.open('xb') as output:
    subprocess.run(['git', 'archive', '--format=zip', '--prefix=battles-prince-android/', 'HEAD'],
                   cwd=root, stdout=output, check=True)
