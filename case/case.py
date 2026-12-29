"""Printable case for the race display. All sizes in mm.
x: left/right seen from the front, y: front to back, z: up; origin = centre of the picture.
Run: uv run --no-project --python 3.12 --with build123d python case.py
"""
import os
from build123d import *

HERE = os.path.dirname(os.path.abspath(__file__))
LOGO = os.environ.get('LOGO', HERE + '/logo.svg')

# Display board, mounted with the USB side on the left (picture turned by 180 degrees in the app)
PCB, HOLES, PCB_T = (86.1, 50.1), (78.4, 41.8), 1.6
PCB_X = -2.2                      # board centre relative to the picture centre
WINDOW = (58.6, 44.2)
BOSS_H = 4.2                      # board to glass is 4.1, the rest keeps pressure off the glass

# Screen body
W, TOP, BOT, D = 122, 31, 31.5, 18
WALL, FRONT, COVER = 2, 2.4, 3
PILOT, THROUGH, HEAD = 2.6, 3.4, 6.6   # M3 cut straight into plastic
CORNERS = [(sx * 55, z) for sx in (-1, 1) for z in (25.2, -25.7)]
SIGN_H, SIGN_T, TAB_X = 20, 3, 35

# Truss
GAP = 28                          # platform to screen
TX, TS, TH = 33, 16, 100
MOUNTS = (41.5, 75.5)             # screws into the cover, above the platform
FOOT = (30, 16, 5.5)
CHORD, BRACE, CAP, FIELDS = 2.6, 1.6, 2, 8
CABLE = (2.4, 11.2, 4.4)          # channel in the tower: x, y, diameter
CZ = GAP + BOT                    # picture centre above the platform
FOOT_SCREWS = [(s * TX + d, D + FOOT[1] / 2) for s in (-1, 1) for d in (-10, 10)]

# Base for the 18650 shield V3
SB = (-65, 65, -12, 82, 8)
HX, HY0, HY1, HH, HW = 61, 44, 78.4, 30.5, 2
SHIELD = (99.2, 29.2)             # board without the USB-A socket, which sticks out 7.1 on the left
SHIELD_X0, SHIELD_LIFT = -50.6, 5 # parts below the board are 3.5 high, top of the cell is 22.5 above it
SHIELD_SWITCH = 12                # from the USB-A end
SHIELD_CHARGE, SHIELD_LED = 9.5, 37.5   # from the other end: micro USB and charge LEDs, both below the board
HULL_POSTS = [(sx * 54.5, y) for sx in (-1, 1) for y in (HY0 + 5.5, HY1 - 5.5)]

# Base for the flat LiPo 103395
LB = (-65, 65, -18, 60)
LW, FLOOR, CAVITY, LID = 2.4, 2, 13, 3
LIPO = (97, 33.5, 10.3)
SWITCH = (13.8, 8.8)
LID_POSTS = [(sx * 58.6, y) for sx in (-1, 1) for y in (-11.6, 53.6)]


def box(x0, x1, y0, y1, z0, z1):
    return Pos((x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2) * Box(x1 - x0, y1 - y0, z1 - z0)

def ycyl(x, z, y0, y1, d):
    return Pos(x, (y0 + y1) / 2, z) * Rot(90, 0, 0) * Cylinder(d / 2, y1 - y0)

def zcyl(x, y, z0, z1, d):
    return Pos(x, y, (z0 + z1) / 2) * Cylinder(d / 2, z1 - z0)

def round_edges(s, axis, r):
    return fillet(s.edges().filter_by(axis), r)

def one(s):
    solids = s.solids()
    return solids[0] if len(solids) == 1 else s


def shell():
    s = round_edges(box(-W/2, W/2, 0, D - COVER, -BOT, TOP), Axis.Y, 2)
    s -= box(-W/2 + WALL, W/2 - WALL, FRONT, D, -BOT + WALL, TOP - WALL)
    for x, z in [(PCB_X + a * HOLES[0] / 2, b * HOLES[1] / 2) for a in (-1, 1) for b in (-1, 1)]:
        s += ycyl(x, z, FRONT - .1, FRONT + BOSS_H, 6.4)
        s -= ycyl(x, z, 1, FRONT + BOSS_H + 1, PILOT)
    for x, z in CORNERS:
        s += ycyl(x, z, FRONT - .1, D - COVER, 7) + box(min(x, x / abs(x) * (W/2 - 1)), max(x, x / abs(x) * (W/2 - 1)), FRONT - .1, D - COVER, z - 2, z + 2)
        s -= ycyl(x, z, D - COVER - 11, D, PILOT)
    return one(shell_openings(s))

def shell_openings(s):
    ww, wh = WINDOW
    s -= box(-ww/2, ww/2, -1, FRONT + 1, -wh/2, wh/2)
    pl = Plane(origin=(0, -.01, 0), x_dir=(1, 0, 0), z_dir=(0, 1, 0))
    s -= loft([pl * Rectangle(ww + 3.2, wh + 3.2), pl.offset(1.6) * Rectangle(ww, wh)])
    for sx in (-1, 1):
        for k in range(11):
            s -= box(sx * 52 - 5, sx * 52 + 5, -1, .6, -23.5 + k * 4.5, -21.5 + k * 4.5)
        s -= box(sx * TAB_X - 7.2, sx * TAB_X + 7.2, FRONT + .2, FRONT + .2 + SIGN_T + .25, TOP - WALL - 1, TOP + 1)
    s -= box(-17, 4, FRONT + BOSS_H + PCB_T, D, -BOT - 1, -BOT + WALL + .5)
    return s

def cover():
    c = round_edges(box(-W/2, W/2, D - COVER, D, -BOT, TOP), Axis.Y, 2)
    a, b, t, u = W/2 - WALL - .25, W/2 - WALL - 1.65, TOP - WALL - .25, -BOT + WALL + .25
    lip = box(-a, a, D - COVER - 1.5, D - COVER + .1, u, t) - box(-b, b, 0, D - COVER, u + 1.4, t - 1.4)
    for x, z in CORNERS:
        lip -= box(x - 6.5, x + 6.5, 0, D - COVER, z - 6, z + 6)
        c -= ycyl(x, z, 0, D + 1, THROUGH)
    c += lip
    for s in (-1, 1):
        for h in MOUNTS:
            z = h - CZ
            c -= ycyl(s * TX, z, 0, D + 1, THROUGH)
            c -= Pos(s * TX, D - COVER + .95, z) * Rot(90, 0, 0) * Cone(THROUGH / 2, HEAD / 2 + .15, 1.9)
    return one(cover_openings(c))

def cover_openings(c):
    c -= round_edges(box(-58.8, -46, 0, D + 1, -12, 17), Axis.Y, 2)
    c -= round_edges(box(-17, 4, 0, D + 1, -BOT - 5, -20), Axis.Y, 2)
    for k in range(9):
        c -= box(-18, 18, 0, D + 1, -10 + k * 4, -8.4 + k * 4)
    return c

def sign():
    y0 = FRONT + .3
    s = round_edges(box(-W/2, W/2, y0, y0 + SIGN_T, TOP, TOP + SIGN_H), Axis.Y, 2)
    for sx in (-1, 1):
        s += box(sx * TAB_X - 7, sx * TAB_X + 7, y0, y0 + SIGN_T, TOP - 4.3, TOP + .1)
    return one(s)

def sign_logo(width=96, height=15):
    raw = [q for f in import_svg(LOGO) for q in extrude(f, 1, dir=(0, 0, 1)).solids()]
    bb = [q.bounding_box() for q in raw]
    x0, x1 = min(b.min.X for b in bb), max(b.max.X for b in bb)
    y0, y1 = min(b.min.Y for b in bb), max(b.max.Y for b in bb)
    k = min(width / (x1 - x0), height / (y1 - y0))
    place = Pos(0, FRONT + .35, TOP + SIGN_H / 2) * Rot(90, 0, 0)
    out = []
    for f in import_svg(LOGO):
        flat = scale(Pos(-(x0 + x1) / 2, -(y0 + y1) / 2, 0) * f, k)
        out += (place * extrude(flat, .85, dir=(0, 0, 1))).solids()
    bb = [q.bounding_box() for q in out]
    dx = (min(b.min.X for b in bb) + max(b.max.X for b in bb)) / 2
    dz = (min(b.min.Z for b in bb) + max(b.max.Z for b in bb)) / 2 - TOP - SIGN_H / 2
    return Compound(children=[Pos(-dx, 0, -dz) * q for q in out])

def bar(a, b, w, t, normal):
    a, b = Vector(*a), Vector(*b)
    return Plane(origin=(a + b) / 2, x_dir=normal, z_dir=b - a) * Box(t, w, (b - a).length)

def lattice(foot_w):
    """Standing at x=0, front face at y=0. Printed lying on the front face."""
    h, top = TS / 2, TH - CAP
    t = box(-foot_w/2, foot_w/2, 0, FOOT[1], 0, FOOT[2])
    t = chamfer(t.edges().filter_by(Axis.Y).group_by(Axis.Z)[-1], 1)
    t += box(-h - 1, h + 1, 0, TS + 1, top, TH)
    for x in (-h, h - CHORD):
        for y in (0, TS - CHORD):
            t += chamfer(box(x, x + CHORD, y, y + CHORD, 0, top + .1).edges().filter_by(Axis.Z), .5)
    i, c, st = h - CHORD / 2, TS / 2, (top - FOOT[2]) / FIELDS
    f = h - BRACE / 2 - .3
    for k in range(FIELDS):
        u, v, q = FOOT[2] + k * st, FOOT[2] + (k + 1) * st, 1 if k % 2 else -1
        t += bar((q * i, BRACE / 2, u), (-q * i, BRACE / 2, v), BRACE, BRACE, (0, 1, 0))
        t += bar((-q * i, c + f, u), (q * i, c + f, v), BRACE, BRACE, (0, 1, 0))
        for g in (-1, 1):
            t += bar((g * f, c + q * i, u), (g * f, c - q * i, v), BRACE, BRACE, (1, 0, 0))
            if k:
                t += box(g * f - BRACE / 2, g * f + BRACE / 2, 1, TS - 1, u - BRACE / 2, u + BRACE / 2)
    return t

def tower():
    t, h = lattice(FOOT[0]), TS / 2
    for m in MOUNTS:
        t += box(-h + .5, h - .5, 0, 2.4, m - 3.3, m + 3.3) + box(-3.3, 3.3, 0, 8.8, m - 3.3, m + 3.3)
        t -= ycyl(0, m, -1, 8.2, PILOT)
    t -= zcyl(CABLE[0], CABLE[1], -1, FOOT[2] + 1, CABLE[2])
    for d in (-10, 10):
        t -= zcyl(d, FOOT[1] / 2, -1, FOOT[2] - .3, PILOT)
    return one(t)

def countersink(x, y, z):
    """Head flush with z, screw pointing up."""
    return Pos(x, y, z + .95) * Cone(HEAD / 2 + .15, THROUGH / 2, 1.9)

def shield_base():
    x0, x1, y0, y1, h = SB
    b = round_edges(box(x0, x1, y0, y1, 0, h), Axis.Z, 4)
    for x, y in FOOT_SCREWS:
        b -= zcyl(x, y, -1, h + 1, THROUGH) + zcyl(x, y, -1, h - 3, HEAD + .4) + countersink(x, y, h - 3)
    for x, y in HULL_POSTS:
        b -= zcyl(x, y, -1, h + 1, THROUGH) + zcyl(x, y, -1, 4, HEAD + .4)
    return one(shield_seat(b))

def shield_seat(b):
    x0, x1, y0, y1, h = SB
    cy, w = (HY0 + HY1) / 2, SHIELD[1] / 2
    a, e = SHIELD_X0, SHIELD_X0 + SHIELD[0]
    for s in (-1, 1):
        for u, v in ((a, a + 4), (e - 4, e)):
            b += box(u, v, min(cy + s * w, cy + s * (w - 4.5)), max(cy + s * w, cy + s * (w - 4.5)), h - .1, h + SHIELD_LIFT)
        b += box(e + .4, e + 2, min(cy + s * 5, cy + s * 8), max(cy + s * 5, cy + s * 8), h - .1, h + SHIELD_LIFT + 2)
    b -= box(e - SHIELD_CHARGE - 7.5, e - SHIELD_CHARGE + 7.5, HY1 - 2.4, y1 + 1, h - 3, h + 1)
    cx, c0 = -TX + CABLE[0], D + CABLE[1]
    b -= zcyl(cx, c0, -1, h + 1, CABLE[2]) + zcyl(cx, cy, -1, h + 1, 6)
    b -= box(cx - 2.5, cx + 2.5, c0, cy, -1, 4.5)
    led = cy + w - 11.7               # both LEDs sit 10.5 and 12.9 from the rear edge
    b -= round_edges(box(e - SHIELD_LED - 2.5, e - SHIELD_LED + 2.5, led - 4, led + 4, -1, h + 1), Axis.Z, 2.4)
    for y in (36, 48):
        b += box(cx - 3, cx + 3, y, y + 4, 0, 1.2)
    return b

def shield_hull():
    z0, z1 = SB[4], SB[4] + HH
    s = round_edges(box(-HX, HX, HY0, HY1, z0, z1), Axis.Z, 3)
    s -= round_edges(box(-HX + HW, HX - HW, HY0 + HW, HY1 - HW, z0 - 1, z1 - HW), Axis.Z, 1)
    for x, y in HULL_POSTS:
        s += zcyl(x, y, z0, z1 - 1, 7) & box(-HX, HX, HY0, HY1, z0, z1)
        s -= zcyl(x, y, z0 - 1, z0 + 12, PILOT)
    return one(hull_openings(s))

def hull_openings(s):
    z0 = SB[4]
    sw, end, zb = SHIELD_X0 + SHIELD_SWITCH, SHIELD_X0 + SHIELD[0], z0 + SHIELD_LIFT
    s -= box(sw - 8, sw + 8, HY1 - 3, HY1 + 1, zb + .5, zb + 8)
    s -= box(end - SHIELD_CHARGE - 7.5, end - SHIELD_CHARGE + 7.5, HY1 - 3, HY1 + 1, z0 - 1, zb + 3)
    s -= box(end - SHIELD_LED - 5, end - SHIELD_LED + 5, HY1 - 3, HY1 + 1, z0 + 1, z0 + 4)
    cy = (HY0 + HY1) / 2
    s -= box(-HX - 1, -HX + HW + .5, cy - 8.2, cy + 8.2, zb - .5, zb + 10.6)
    for x in (-13, 9):
        for k in range(6):
            s -= box(x - 8, x + 8, HY1 - 3, HY1 + 1, z0 + 7 + k * 3.6, z0 + 8.8 + k * 3.6)
    return s

def lipo_tray():
    x0, x1, y0, y1 = LB
    h = FLOOR + CAVITY
    t = round_edges(box(x0, x1, y0, y1, 0, h), Axis.Z, 4)
    t -= round_edges(box(x0 + LW, x1 - LW, y0 + LW, y1 - LW, FLOOR, h + 1), Axis.Z, 1.6)
    for x, y in LID_POSTS:
        t -= zcyl(x, y, -1, h, THROUGH) + countersink(x, y, 0)
    return one(tray_fittings(t))

def tray_fittings(t):
    x0, x1, y0, y1 = LB
    h = FLOOR + CAVITY
    by = y0 + LW + LIPO[1] + 1.5
    for a, e in ((-49, -20), (-8, 8), (20, 49)):
        t += fillet(box(a, e, by, by + 1.6, FLOOR - .1, FLOOR + 6).edges().group_by(Axis.Z)[-1], .6)
    for sx in (-1, 1):
        a = LIPO[0] / 2 + 1.2
        t += fillet(box(min(sx * a, sx * (a + 1.6)), max(sx * a, sx * (a + 1.6)), y0 + LW + 8, y0 + LW + 22, FLOOR - .1, FLOOR + 6).edges().group_by(Axis.Z)[-1], .6)
    t -= box(x1 - 4, x1 + 1, 32, 47, FLOOR + .8, FLOOR + 10)
    t -= box(-30 - SWITCH[0]/2, -30 + SWITCH[0]/2, y1 - 4, y1 + 1, FLOOR + 2, FLOOR + 2 + SWITCH[1])
    t -= box(-30 - 10, -30 + 10, y1 - LW - 1, y1 - 1.6, FLOOR, h + 1)
    return t

def lipo_lid():
    x0, x1, y0, y1 = LB
    z = FLOOR + CAVITY
    l = round_edges(box(x0, x1, y0, y1, z, z + LID), Axis.Z, 4)
    for x, y in LID_POSTS:
        l += zcyl(x, y, FLOOR + .3, z + .1, 7)
        l -= zcyl(x, y, 0, z + .8, PILOT)
    for x, y in FOOT_SCREWS:
        l -= zcyl(x, y, z - 1, z + LID + 1, THROUGH) + countersink(x, y, z)
    l -= zcyl(-TX + CABLE[0], D + CABLE[1], z - 1, z + LID + 1, CABLE[2])
    return one(l)

def fit_test():
    return one(shell() & box(-49, 49, -1, FRONT + BOSS_H, -29, 28.5))


# How each part lies on the print bed
FACE_DOWN, BACK_DOWN = Rot(90, 0, 0), Rot(-90, 0, 0)

def on_bed(s, rot=None):
    s = (rot * s) if rot else s
    b = s.bounding_box()
    return Pos(-b.center().X, -b.center().Y, -b.min.Z) * s

def build():
    s, lg = sign(), sign_logo()
    both = on_bed(Compound(children=[s, *lg.solids()]), BACK_DOWN)
    tw = tower()
    parts = dict(shell=shell(), cover=cover(), sign=s, logo=lg, tower=tw, shield_base=shield_base(),
                 shield_hull=shield_hull(), lipo_tray=lipo_tray(), lipo_lid=lipo_lid())
    bed = {
        '0-fit-test/frame': on_bed(fit_test(), FACE_DOWN),
        '1-screen-and-truss/screen-front': on_bed(parts['shell'], FACE_DOWN),
        '1-screen-and-truss/screen-cover': on_bed(parts['cover'], BACK_DOWN),
        '1-screen-and-truss/sign': both,
        '1-screen-and-truss/truss-tower-2x': on_bed(tw, FACE_DOWN),
        '2a-base-18650-shield/platform': on_bed(parts['shield_base']),
        '2a-base-18650-shield/battery-box': on_bed(parts['shield_hull'], Rot(180, 0, 0)),
        '2b-base-lipo/platform-tray': on_bed(parts['lipo_tray']),
        '2b-base-lipo/platform-lid': on_bed(parts['lipo_lid'], Rot(180, 0, 0)),
    }
    return parts, bed

def export(bed, folder):
    for name, s in bed.items():
        p = f'{HERE}/{folder}/{name}'
        os.makedirs(os.path.dirname(p), exist_ok=True)
        export_stl(s, p + '.stl', tolerance=.02, angular_tolerance=.2)
        export_step(s, p + '.step')
        b = s.bounding_box().size
        print(f'{name:42} {b.X:6.1f} x {b.Y:6.1f} x {b.Z:5.1f}  solids {len(s.solids())}  valid {s.is_valid}  {s.volume/1000:6.1f} cm3')

if __name__ == '__main__':
    export(build()[1], 'print')
