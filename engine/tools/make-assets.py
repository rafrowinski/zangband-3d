"""Builds the browser assets from a Zangband lib/ folder.
usage: python3 make-assets.py <lib dir> <game dir>
  tiles.png   - Adam Bolt 16x16 tiles, opaque (terrain)
  tilesa.png  - same tiles with mask.bmp as alpha (monsters)
  graf.json   - feature (F), monster (R), object (K) and field/trap (T) -> tile mapping from pref/graf-new.prf
  lib.b64.txt - the lib files Zangband opens at runtime, packed + base64
"""
import sys, os, re, json, glob, struct, base64
from PIL import Image

lib, out = sys.argv[1].rstrip('/') + '/', sys.argv[2]
im = Image.open(lib + 'xtra/graf/16x16.bmp').convert('RGB')
mask = Image.open(lib + 'xtra/graf/mask.bmp').convert('L')
im.save(os.path.join(out, 'tiles.png'), optimize=True)
a = im.convert('RGBA'); a.putalpha(mask.point(lambda v: 0 if v > 127 else 255))
a.save(os.path.join(out, 'tilesa.png'), optimize=True)

R, F, K, T = {}, {}, {}, {}
for line in open(lib + 'pref/graf-new.prf'):
    m = re.match(r'^([RFKT]):(\d+):0x([0-9A-Fa-f]+)/0x([0-9A-Fa-f]+)', line.strip())
    if m:
        k, i, at, ch = m.groups()
        {'R': R, 'F': F, 'K': K, 'T': T}[k][int(i)] = [int(at, 16) - 0x80, int(ch, 16) - 0x80]
json.dump({'R': R, 'F': F, 'K': K, 'T': T}, open(os.path.join(out, 'graf.json'), 'w'), separators=(',', ':'))

root = os.path.dirname(lib.rstrip('/')) + '/'
files = (sorted(glob.glob(lib + 'data/*.raw')) + [lib + 'edit/w_info.txt', lib + 'edit/t_info.txt']
         + [lib + 'script/%s.lua' % n for n in ('init', 'spell', 'object', 'field')]
         + sorted(glob.glob(lib + 'pref/*.prf')) + [lib + 'file/elvish.txt', lib + 'file/news.txt']
         + glob.glob(lib + 'apex/*.raw'))
buf = bytearray(struct.pack('<I', len(files)))
for f in files:
    name = f[len(root):].encode(); data = open(f, 'rb').read()
    buf += struct.pack('<H', len(name)) + name + struct.pack('<I', len(data)) + data
open(os.path.join(out, 'lib.b64.txt'), 'w').write(base64.b64encode(bytes(buf)).decode())
print(len(R), 'monster tiles,', len(F), 'feature tiles,', len(files), 'lib files')
