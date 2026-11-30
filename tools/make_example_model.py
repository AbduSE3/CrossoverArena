#!/usr/bin/env python3
"""Writes fighters/_example/ : a template model (model.obj + texture.tga + portrait.tga)
showing the part names, joint origins and axes the game expects (see MODELS.txt)."""
import os, struct
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, 'fighters', '_example'); os.makedirs(OUT, exist_ok=True)

# part: (x0,x1, y0,y1, z0,z1, texture tile)  - local space, origin = joint, bone runs down -Y, faces +X
PARTS = {
 'torso':     (-.11, .11, -.5, 0, -.2, .2, 0),
 'head':      (-.11, .11, .07, .33, -.11, .11, 1),
 'arm_r_up':  (-.05, .05, -.31, 0, -.05, .05, 2), 'arm_r_low': (-.045, .045, -.33, 0, -.045, .045, 3),
 'arm_l_up':  (-.05, .05, -.31, 0, -.05, .05, 2), 'arm_l_low': (-.045, .045, -.33, 0, -.045, .045, 3),
 'leg_r_up':  (-.075, .075, -.475, 0, -.075, .075, 2), 'leg_r_low': (-.06, .15, -.475, 0, -.055, .055, 3),
 'leg_l_up':  (-.075, .075, -.475, 0, -.075, .075, 2), 'leg_l_low': (-.06, .15, -.475, 0, -.055, .055, 3),
 'weapon':    (-.01, .01, -.9, .1, -.03, .03, 1),
}
lines = ['# Anime Crossover Arena - template model. Groups = parts. Units: metres.',
         '# Each part: origin at its joint, bone along -Y, character faces +X.']
vi = 1; ti = 1
for name, (x0, x1, y0, y1, z0, z1, tile) in PARTS.items():
    lines.append(f'g {name}')
    v = [(x0, y0, z0), (x1, y0, z0), (x1, y1, z0), (x0, y1, z0), (x0, y0, z1), (x1, y0, z1), (x1, y1, z1), (x0, y1, z1)]
    for p in v: lines.append('v %.4f %.4f %.4f' % p)
    u0 = (tile % 2) * .5; v0 = (tile // 2) * .5
    for uv in ((u0, v0), (u0 + .5, v0), (u0 + .5, v0 + .5), (u0, v0 + .5)): lines.append('vt %.3f %.3f' % uv)
    faces = [(0, 3, 2, 1), (4, 5, 6, 7), (0, 4, 7, 3), (1, 2, 6, 5), (3, 7, 6, 2), (0, 1, 5, 4)]  # CCW seen from outside
    for f in faces:
        lines.append('f ' + ' '.join(f'{vi + i}/{ti + k}' for k, i in enumerate(f)))
    vi += 8; ti += 4
open(os.path.join(OUT, 'model.obj'), 'w').write('\n'.join(lines) + '\n')

def tga(path, w, h, fn):
    hdr = struct.pack('<BBBHHBHHHHBB', 0, 0, 2, 0, 0, 0, 0, 0, w, h, 32, 0x28)
    px = bytearray()
    for y in range(h):
        for x in range(w):
            r, g, b = fn(x, y); px += bytes((b, g, r, 255))
    open(path, 'wb').write(hdr + px)
cols = [(220, 60, 60), (240, 220, 200), (60, 90, 200), (40, 40, 50)]
def tex(x, y):
    tile = (x // 32) + 2 * (y // 32); c = cols[tile]
    k = 1.0 if ((x // 8) + (y // 8)) % 2 else .8
    return tuple(int(v * k) for v in c)
tga(os.path.join(OUT, 'texture.tga'), 64, 64, tex)
tga(os.path.join(OUT, 'portrait.tga'), 64, 64, lambda x, y: (40 + x * 3, 40, 120 + y * 2))
print('written', OUT)
