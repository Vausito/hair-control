"""Makes ../icons.h: for each key of the settings file, the piece of movie that adds its picture to the game's button icons.

python make_icons.py

Each piece is five tags: the picture, its outline, a sprite, one class (platform_xbsx.input_icons.Main_Button_<7000 + key code>) and the
link between the two. The mod inserts the pieces it needs into whatever icon movie the game is about to load. Written from the public SWF
and AVM2 formats. Pictures: keys/ (Kenney "Input Prompts", CC0, www.kenney.nl); the number pad's labels are drawn here.
"""
import os, struct, zlib
from PIL import Image, ImageDraw, ImageFont
HERE = os.path.dirname(os.path.abspath(__file__))
FIRST_ID, FIRST_ICON = 0xF000, 7000
KEYS = [(ord(c), c) for c in 'ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789'] + [(0x6F + i, f'F{i}') for i in range(1, 13)] + \
       [(0x2D, 'Insert'), (0x2E, 'Delete'), (0x24, 'Home'), (0x23, 'End'), (0x21, 'PageUp'), (0x22, 'PageDown')] + [(0x60 + i, f'NUM{i}') for i in range(10)]

def picture(name):
    if not name.startswith('NUM'): return Image.open(os.path.join(HERE, 'keys', name + '.png')).convert('RGBA')
    im = Image.open(os.path.join(HERE, 'keys', 'H.png')).convert('RGBA'); d = ImageDraw.Draw(im); d.rectangle((10, 10, 53, 53), fill=(255, 255, 255, 255))
    for text, size, y in (('NUM', 15, 20), (name[3:], 28, 41)): d.text((32, y), text, font=ImageFont.truetype('arialbd.ttf', size), fill=(24, 24, 28, 255), anchor='mm')
    return im

class Bits:
    def __init__(s): s.v, s.n = 0, 0
    def put(s, v, n): s.v = s.v << n | v & (1 << n) - 1; s.n += n; return s
    def bytes(s): pad = -s.n % 8; return (s.v << pad).to_bytes((s.n + pad) // 8, 'big')
def width(*v): return max((x if x >= 0 else ~x).bit_length() + 1 for x in v)
def tag(code, body): return struct.pack('<HI', code << 6 | 63, len(body)) + body

def outline(im):
    """The visible part as one polygon: down its right side, up its left side (a key has no hole and no notch)."""
    a = im.split()[3]; rows = []
    for y in range(im.height):
        b = a.crop((0, y, im.width, y + 1)).getbbox()
        if b: rows.append((y, b[0], b[2]))
    assert rows and [r[0] for r in rows] == list(range(rows[0][0], rows[-1][0] + 1))
    p = [q for y, l, r in rows for q in ((r, y), (r, y + 1))] + [q for y, l, r in reversed(rows) for q in ((l, y + 1), (l, y))]
    out = []
    for q in p:
        if out and out[-1] == q: continue
        if len(out) > 1 and (out[-2][0] == out[-1][0] == q[0] or out[-2][1] == out[-1][1] == q[1]): out[-1] = q
        else: out.append(q)
    return out

def shape(ident, bitmap, im):
    w, h = im.width * 20, im.height * 20; n = width(w, h)
    b = struct.pack('<H', ident) + Bits().put(n, 5).put(0, n).put(w, n).put(0, n).put(h, n).bytes()
    m = 20 << 16; k = width(m)
    b += b'\1\x41' + struct.pack('<H', bitmap) + Bits().put(1, 1).put(k, 5).put(m, k).put(m, k).put(0, 1).put(0, 5).bytes() + b'\0'  # one fill: the bitmap, 20 twips a pixel; no line
    p = [(x * 20, y * 20) for x, y in outline(im)]; s = Bits().put(1, 4).put(0, 4); k = width(*p[0])
    s.put(0, 1).put(0b00101, 5).put(k, 5).put(p[0][0], k).put(p[0][1], k).put(1, 1)  # go to the start, fill on the right-hand side
    for (x0, y0), (x1, y1) in zip(p, p[1:] + p[:1]):
        k = max(2, width(x1 - x0, y1 - y0)); assert (x0 == x1) != (y0 == y1)
        s.put(0b11, 2).put(k - 2, 4).put(0, 1).put(x0 == x1, 1).put(y1 - y0 if x0 == x1 else x1 - x0, k)
    return tag(32, b + s.put(0, 6).bytes())

def u30(v):
    o = b''
    while v > 127: o += bytes([v & 127 | 128]); v >>= 7
    return o + bytes([v])
PARENTS = ['.Object', 'flash.events.EventDispatcher', 'flash.display.DisplayObject', 'flash.display.InteractiveObject', 'flash.display.DisplayObjectContainer', 'flash.display.Sprite', 'mx.core.SpriteAsset']
def script(cls):
    """One empty class whose parent is the one all the game's icons have."""
    full = [n.rpartition('.') for n in PARENTS + [cls]]; strings = sorted({x for p, _, n in full for x in (p, n) if x}); packs = sorted({p for p, _, _ in full})
    st = lambda x: strings.index(x) + 1 if x else 0
    o = struct.pack('<HH', 16, 46) + b'\0\0\0' + u30(len(strings) + 1) + b''.join(u30(len(x)) + x.encode() for x in strings)
    o += u30(len(packs) + 1) + b''.join(b'\x16' + u30(st(p)) for p in packs) + b'\0' + u30(len(full) + 1) + b''.join(b'\7' + u30(packs.index(p) + 1) + u30(st(n)) for p, _, n in full)
    k = len(PARENTS); me, up = u30(k + 1), u30(k)
    o += u30(3) + bytes(4) * 3 + b'\0'                                      # three methods without parameters; no metadata
    o += u30(1) + me + up + b'\1' + b'\0' + u30(0) + b'\0' + u30(1) + b'\0'  # the class: sealed, made by method 0, prepared by method 1
    o += u30(1) + u30(2) + u30(1) + me + b'\4' + u30(0) + u30(0)            # method 2 publishes it
    run = b'\xd0\x30\x65\0' + b''.join(b'\x60' + u30(i + 1) + b'\x30' for i in range(k)) + b'\x60' + up + b'\x58\0' + b'\x1d' * k + b'\x68' + me + b'\x47'
    o += u30(3)
    for m, stack, first, last, code in ((0, 1, k + 3, k + 4, b'\xd0\x30\xd0\x49\0\x47'), (1, 1, k + 2, k + 3, b'\xd0\x30\x47'), (2, 2, 1, k + 2, run)):
        o += u30(m) + u30(stack) + u30(1) + u30(first) + u30(last) + u30(len(code)) + code + b'\0\0'
    return o

def piece(i, code, name):
    im = picture(name); assert im.size == (64, 64); a = FIRST_ID + 3 * i; cls = f'platform_xbsx.input_icons.Main_Button_{FIRST_ICON + code}'
    px = b''.join(bytes((A, r * A // 255, g * A // 255, b * A // 255)) for r, g, b, A in (im.get_flattened_data() if hasattr(im, 'get_flattened_data') else im.getdata()))
    o = tag(36, struct.pack('<HBHH', a, 5, 64, 64) + zlib.compress(px, 9)) + shape(a + 1, a, im)
    o += tag(39, struct.pack('<HH', a + 2, 1) + struct.pack('<H', 26 << 6 | 6) + b'\6' + struct.pack('<HH', 1, a + 1) + b'\0' + struct.pack('<HH', 1 << 6, 0))
    link = struct.pack('<HH', 1, a + 2) + cls.encode() + b'\0'
    return o + tag(56, link) + tag(82, struct.pack('<I', 1) + b'tie_up_hair\0' + script(cls)) + tag(76, link)

if __name__ == '__main__':
    all_, rows = b'', []
    for i, (code, name) in enumerate(KEYS): p = piece(i, code, name); rows.append((code, len(all_), len(p))); all_ += p
    with open(os.path.join(HERE, '..', 'icons.h'), 'w', newline='\n') as f:
        f.write('// Made by icons/make_icons.py: pictures of keys (Kenney "Input Prompts", CC0, www.kenney.nl), ready to go into the game\'s icon movie.\n')
        f.write(f'static const unsigned ICON_FIRST_ID = 0x{FIRST_ID:X}, ICON_FIRST = {FIRST_ICON};\nstatic const struct {{ unsigned key, at, size; }} ICON_KEYS[] = {{' + ', '.join(f'{{0x{c:X}, {a}, {n}}}' for c, a, n in rows) + '};\n')
        f.write('static const unsigned char ICON_DATA[] = {\n' + ''.join(','.join(map(str, all_[k:k + 64])) + ',\n' for k in range(0, len(all_), 64)) + '};\n')
    print(len(rows), 'keys,', len(all_), 'bytes')
