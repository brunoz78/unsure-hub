"""Prepares the web pages for their partition: compresses the files the hub sends as they are.

    python tools/pack_web.py data build/web

Pages with placeholders stay plain, since the hub fills them in while sending.
"""
import gzip
import sys
from pathlib import Path

source, target = map(Path, sys.argv[1:])
target.mkdir(parents=True, exist_ok=True)
for old in target.iterdir():
    if old.suffix in ('.gz', '.html'):
        old.unlink()
for file in sorted(source.iterdir()):
    content = file.read_bytes()
    if file.suffix == '.html' and b'{{' in content:
        (target / file.name).write_bytes(content)
    else:    # without a time, so that the same pages always give the same image
        (target / f'{file.name}.gz').write_bytes(gzip.compress(content, 9, mtime=0))
