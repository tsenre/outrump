# SPDX-License-Identifier: GPL-3.0-or-later
# Makes data/patch.bin, everything in OUTRUMP that starts from the game's own graphics or program. Only needed to change the game itself.
#   python tools/patch.py original modified data/patch.bin
# original, modified: folders with main, sub, gfx and sprites (.bin, as src/rom.cpp joins them). modified also has dibujos/ (drawings made from pieces of the game) and fondos/firma.bin.
# The patch holds no game data. It says which pieces of the player's ROM set to copy, and the rest is stored so that nothing of the game can be read in it:
#   pictures: one byte per pixel, our colour or SAME (16; in the drawings, 255) where it is the one of the game
#   program and tiles: two bytes per byte, 0 and the xor with the one of the game, or 1 and the new one if it is 00 or FF (there the xor would tell what was erased)
# File: "OTP1", then deflate of sections: name (16 bytes), size (4), data
import glob, os, struct, sys, zlib
import numpy as np
from PIL import Image
A, B, OUT = sys.argv[1:4]; REG = ('main', 'sub', 'gfx', 'sprites'); K = 8
rd = lambda d, f: open(os.path.join(d, f + '.bin'), 'rb').read()
old = {f: rd(A, f) for f in REG}; new = {f: rd(B, f) for f in REG}; dic = b''.join(old[f] for f in REG); at = {}
for i in range(len(dic) - K):
    k = dic[i:i + K]
    if len(set(k)) > 1: at.setdefault(k, i)
sections = []; own = copied = 0
SAME = 16
def pix(a, b): x = np.stack([(b >> s & 15) for s in range(28, -4, -4)], 1); y = np.stack([(a >> s & 15) for s in range(28, -4, -4)], 1); return np.where(x == y, SAME, x).astype('u1')      # eight pixels per word
def sec(n, d): sections.append(n.encode().ljust(16, b'\0') + struct.pack('<I', len(d)) + bytes(d))
base = 0
for f in REG:                                             # records: position, length, source (or -1 and then two bytes for each one)
    a, b, o, i, own_ = old[f], new[f], bytearray(), 0, bytearray(); start = 0
    def flush(end):
        global own
        if own_: o.extend(struct.pack('<iii', end - len(own_) // 2, len(own_) // 2, -1) + own_); own += len(own_) // 2; own_.clear()
    while i < len(b):
        if a[i:i + 4] == b[i:i + 4] or (a[i] == b[i] and not own_): flush(i); i += 1; continue
        j = at.get(b[i:i + K])
        if j is not None and j != base + i:
            n = K
            while i + n < len(b) and j + n < len(dic) and b[i + n] == dic[j + n]: n += 1
            flush(i); o += struct.pack('<iii', i, n, j); copied += n; i += n; continue
        x, y = a[i], b[i]
        if f == 'sprites': own_ += bytes((SAME if x >> 4 == y >> 4 else y >> 4, SAME if x & 15 == y & 15 else y & 15))
        else: own_ += bytes((1, y) if y in (0, 255) else (0, x ^ y))
        i += 1
    flush(len(b)); sec(f, o); base += len(a)
S = np.frombuffer(new['sprites'], '<u4')                  # from here on, over the sprites already patched
for f in ('ice', 'policia', 'matricula'):                 # side, bank, address and eight pixels
    r = np.frombuffer(rd(B, 'dibujos/' + f), 'u1').reshape(-1, 8).copy(); k = (r[:, 1].astype(int) & 3) << 16 | r[:, 2].astype(int) | r[:, 3].astype(int) << 8
    if f == 'ice': k &= 0xffff
    v = pix(S[k], r[:, 4:].copy().view('<u4')[:, 0]); sec(f, np.concatenate([r[:, :4], v], 1).tobytes())
q = np.frombuffer(rd(B, 'dibujos/jensen'), 'u1'); w = q[32:].view('<u4'); n = 0x8380 - 0x74de; sec('jensen', q[:32].tobytes() + pix(np.concatenate([S[0x174de:0x18380], S[0x3d644:0x3d830]]), w).tobytes())
f = np.frombuffer(rd(B, 'fondos/firma'), '<u2').reshape(16, 4096)      # to know which background is loaded, one byte for each tile is enough; and how bright its palette is
bright = lambda p: int(((p & 15) + (p >> 4 & 15) + (p >> 8 & 15)).sum())
sec('firma', b''.join(struct.pack('<I', bright(r[3072:].astype(int))) + ((r[:3072].astype(np.uint32) * 0x9e3779b1 & 0xffffffff) >> 24).astype('u1').tobytes() for r in f))
m = new['main']; w = lambda a: m[a] << 8 | m[a + 1]
def rom(d):
    W, H, p, b, q = [w(d + 2 * i) for i in range(5)]; g = np.zeros((H, p * 8), int)
    for y in range(H):
        for x in range(p * 8): g[y, x] = int(S[b * 0x10000 + ((q + y * p + x // 8) & 0xffff)]) >> (28 - 4 * (x % 8)) & 15
    return g
c5 = lambda c: tuple(((c >> h & 1) | ((c >> s & 15) << 1)) * 255 // 31 for h, s in ((12, 0), (13, 4), (14, 8))) + (255,)
PAL = {'4d': '0000 7fff 0fee 4dcc 0caa 0977 0000 0000 0000 104f 000e 100c 6f80 4f00 0b00', '7': '0000 0bbf 387f 7fff 0aaa 6fc0 6f70 100f 000a 30ff 0000 0099 2bf0 0555 0000', '93': '0000 7fff 100f 100f 0e74 0000 0000 7fff 10df 100f 7fff 4831 0eee 0ddd 0ccc'}
for f in sorted(glob.glob(os.path.join(B, 'dibujos/*.png'))):      # one byte per pixel: its colour, or 255 if it is the pixel of the game
    n = os.path.basename(f)[:-4]
    if n[:2] not in ('4d', '72', '73', '74', '93', 'ro'): continue
    t = int(n[-1]) - 1 if n[-2] == '.' else 0; d = (int(n[3:8], 16) if n[:3] == 'rom' else w(0x28038 + int(n[:2], 16) * 16) << 16 | w(0x2803a + int(n[:2], 16) * 16)) + t * 10
    g = rom(d); im = np.array(Image.open(f).convert('RGBA')).astype(int); h, W = g.shape; N = im.shape[0] // h; assert im.shape == (h * N, W, 4), n
    pal = [(0, 0, 0, 0)] + ([c5(int(c, 16)) for c in PAL.get(n[:2], PAL['7']).split()[1:]] if n[0] != 'r' else [(255, 0, k, 255) for k in range(1, 15)]) + [(0, 0, 0, 0)]; o = bytearray(); same = 0
    for y in range(h * N):
        for x in range(W):
            c = tuple(im[y, x]); c = c if c[3] else (0, 0, 0, 0); u = int(g[y % h, x])
            if pal[u] == c: k = 255; same += 1
            else:
                if c not in pal: pal.append(c)
                k = pal.index(c)
            o.append(k)
    assert len(pal) < 255; sec(n[:-2] + n[-2:] if len(n) < 16 else n[:16], struct.pack('<IHHH', d, h, N, len(pal)) + b''.join(struct.pack('<I', c[3] << 24 | c[0] << 16 | c[1] << 8 | c[2]) for c in pal) + o)
    print('%-14s %2d frames, %3d colours, %4.1f %% as in the game' % (n, N, len(pal), 100 * same / len(o)))
z = zlib.compressobj(9, zlib.DEFLATED, -15); d = z.compress(b''.join(sections)) + z.flush(); open(OUT, 'wb').write(b'OTP1' + d)
print('copied from the ROM set: %d bytes; own: %d; patch: %d KB' % (copied, own, (len(d) + 4) // 1024))
