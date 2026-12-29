"""Version of the case without screws: snap pins, click-in cover, click-on battery box or click-in lid.
Run: uv run --no-project --python 3.12 --with build123d python snap.py
"""
from case import *

GRIP, SLACK = 8.5, .2             # what every pin holds together
PIN_T, PIN_W, PIN_HEAD = 3.8, 4, (8, 1.5)
HOLE_T, HOLE_W = 4.2, 4.3
FOOT_W, FOOT_PIN = 32, 11
BOSS = GRIP - 1.3                 # the cover keeps 1.3 behind the pin head
LIP, RIDGE_Y = 5, D - COVER - 3.5
PRESS = .35                       # how far ridges reach into the opposite wall
RIDGES_X = [(x, 1) for x in (-48, -16, 16, 48)] + [(x, -1) for x in (-42, 20, 44)]
RIDGES_Z = [(-1, -21), (-1, 22.5), (1, -16), (1, 16)]
BLOCKS = [(sx, y) for sx in (-1, 1) for y in ((HY0 + HW + .2, 52.4), (70, HY1 - HW - .2))]


def pin():
    """Lying flat: length along x, head on the left, the split halves bend sideways."""
    a, w, end = GRIP + SLACK, PIN_W / 2, GRIP + SLACK + 2.8
    half = [(-PIN_HEAD[1], 0), (-PIN_HEAD[1], PIN_HEAD[0] / 2), (0, PIN_HEAD[0] / 2), (0, w), (a, w), (a + .6, w + .6), (a + 1, w + .6), (end, w - .7), (end, 0)]
    out = half[1:-1] + [(x, -y) for x, y in reversed(half[1:-1])]
    p = extrude(make_face(Polyline(*out, close=True)), PIN_T)
    p -= box(1.6, end + 1, -.6, .6, -1, PIN_T + 1) + zcyl(1.6, 0, -1, PIN_T + 1, 1.2)
    return one(p)

def ridge_x(x, z, y, d, l=12):
    return Pos(x, y, z) * Rot(0, 90, 0) * Cylinder(d / 2, l)

def ridge_z(x, z, y, d, l=8):
    return Pos(x, y, z) * Cylinder(d / 2, l)

def cover_ridges(d):
    top, bot, side = TOP - WALL + PRESS - .8, -BOT + WALL - PRESS + .8, W/2 - WALL + PRESS - .8
    return [ridge_x(x, top if s > 0 else bot, RIDGE_Y, d) for x, s in RIDGES_X] + [ridge_z(s * side, z, RIDGE_Y, d) for s, z in RIDGES_Z]

def snap_shell():
    s = round_edges(box(-W/2, W/2, 0, D - COVER, -BOT, TOP), Axis.Y, 2)
    s -= box(-W/2 + WALL, W/2 - WALL, FRONT, D, -BOT + WALL, TOP - WALL)
    hw, hh, back = PCB[0] / 2 + .2, PCB[1] / 2 + .2, FRONT + BOSS_H + PCB_T + 1
    for a in (-1, 1):
        for b in (-1, 1):
            s += ycyl(PCB_X + a * HOLES[0] / 2, b * HOLES[1] / 2, FRONT - .1, FRONT + BOSS_H, 6.4)
            x, z = PCB_X + a * hw, b * hh
            s += box(min(x, x + a * 1.3), max(x, x + a * 1.3), FRONT - .1, back, min(z + b * 1.3, z - b * 5), max(z + b * 1.3, z - b * 5))
            s += box(min(x + a * 1.3, x - a * 5), max(x + a * 1.3, x - a * 5), FRONT - .1, back, min(z, z + b * 1.3), max(z, z + b * 1.3))
    for q in cover_ridges(1.8):
        s -= q
    return one(shell_openings(s))

def snap_cover():
    c = round_edges(box(-W/2, W/2, D - COVER, D, -BOT, TOP), Axis.Y, 2)
    a, t, u = W/2 - WALL - .25, TOP - WALL - .25, -BOT + WALL + .25
    c += box(-a, a, D - COVER - LIP, D - COVER + .1, u, t) - box(-a + 1.4, a - 1.4, 0, D - COVER, u + 1.4, t - 1.4)
    for q in cover_ridges(1.6):
        c += q & box(-W, W, D - COVER - LIP, D, -W, W)
    y0 = FRONT + BOSS_H + PCB_T + .1
    for i in (-1, 1):
        for k in (-1, 1):
            c += ycyl(PCB_X + i * (PCB[0] / 2 - 2.7), k * (PCB[1] / 2 - 2.7), y0, D - COVER + .1, 4.6)
        for m in MOUNTS:
            x, z = i * TX, m - CZ
            c -= box(x - HOLE_W / 2, x + HOLE_W / 2, 0, D + 1, z - HOLE_T / 2, z + HOLE_T / 2)
            c -= box(x - 4.2, x + 4.2, 0, D - 1.3, z - HOLE_T / 2, z + HOLE_T / 2)
    return one(cover_openings(c))

def snap_sign():
    s = sign()
    for x in (-TAB_X, TAB_X):
        for d in (-4, 4):
            s += Pos(x + d, FRONT + .3 + .55, TOP - 2.2) * Cylinder(.8, 3.6)
    return one(s)

def snap_tower():
    t, h = lattice(FOOT_W), TS / 2
    for m in MOUNTS:
        t += box(-h + .5, h - .5, 0, 2.4, m - 3.6, m + 3.6) + box(-3.8, 3.8, 0, BOSS, m - 3.6, m + 3.6)
    for m in MOUNTS:
        t -= box(-3.8, 3.8, BOSS, TS - CHORD, m - 3.6, m + 3.6)
        t -= box(-HOLE_W / 2, HOLE_W / 2, -1, BOSS + 1, m - HOLE_T / 2, m + HOLE_T / 2)
    t -= zcyl(CABLE[0], CABLE[1], -1, FOOT[2] + 1, CABLE[2])
    for x in (-FOOT_PIN, FOOT_PIN):
        t -= box(x - HOLE_T / 2, x + HOLE_T / 2, FOOT[1] / 2 - HOLE_W / 2, FOOT[1] / 2 + HOLE_W / 2, -1, FOOT[2] + 1)
    return one(t)

FOOT_PINS = [(s * TX + d, D + FOOT[1] / 2) for s in (-1, 1) for d in (-FOOT_PIN, FOOT_PIN)]

def snap_base():
    x0, x1, y0, y1, h = SB
    b = round_edges(box(x0, x1, y0, y1, 0, h), Axis.Z, 4)
    for x, y in FOOT_PINS:
        b -= box(x - HOLE_T / 2, x + HOLE_T / 2, y - HOLE_W / 2, y + HOLE_W / 2, -1, h + 1)
        b -= box(x - HOLE_T / 2, x + HOLE_T / 2, y - 4.2, y + 4.2, -1, h - 3)
    for s, (a, e) in BLOCKS:
        o = s * (HX - HW - .2)
        b += round_edges(box(min(o, s * 51), max(o, s * 51), a, e, h - .1, h + 7), Axis.Z, 1.2)
        b += Pos(o + s * (.2 + PRESS - .8), (a + e) / 2, h + 4) * Rot(90, 0, 0) * Cylinder(.8, 3.6)
    return one(shield_seat(b))

def snap_hull():
    z0, z1 = SB[4], SB[4] + HH
    s = round_edges(box(-HX, HX, HY0, HY1, z0, z1), Axis.Z, 3)
    s -= round_edges(box(-HX + HW, HX - HW, HY0 + HW, HY1 - HW, z0 - 1, z1 - HW), Axis.Z, 1)
    for i, (a, e) in BLOCKS:
        s -= Pos(i * (HX - HW + PRESS - .8), (a + e) / 2, z0 + 4) * Rot(90, 0, 0) * Cylinder(.9, 4.4)
    return one(hull_openings(s))

def lid_ridges(d):
    x0, x1, y0, y1 = LB
    z, k = FLOOR + CAVITY - 3.2, LW - PRESS + .8
    along_x = [(-56, y0 + k), (56, y0 + k), (-52, y1 - k), (0, y1 - k), (46, y1 - k)]
    along_y = [(x0 + k, 4), (x0 + k, 40), (x1 - k, 4), (x1 - k, 20)]
    return [ridge_x(x, z, y, d, 9) for x, y in along_x] + [Pos(x, y, z) * Rot(90, 0, 0) * Cylinder(d / 2, 9) for x, y in along_y]

def snap_tray():
    x0, x1, y0, y1 = LB
    h = FLOOR + CAVITY
    t = round_edges(box(x0, x1, y0, y1, 0, h), Axis.Z, 4)
    t -= round_edges(box(x0 + LW, x1 - LW, y0 + LW, y1 - LW, FLOOR, h + 1), Axis.Z, 1.6)
    for q in lid_ridges(1.8):
        t -= q
    t -= box(14, 26, y1 - 1.3, y1 + 1, h - 1.2, h + 1)
    return one(tray_fittings(t))

def snap_lid():
    x0, x1, y0, y1 = LB
    z, g = FLOOR + CAVITY, LW + .25
    lip = round_edges(box(x0 + g, x1 - g, y0 + g, y1 - g, z - LIP, z + .1), Axis.Z, 1.4)
    lip -= box(x0 + g + 1.5, x1 - g - 1.5, y0 + g + 1.5, y1 - g - 1.5, 0, z)
    for q in lid_ridges(1.6):
        lip += q
    # nothing may touch the soft cell, the switch or the charging plug
    lip -= box(-50.5, 50.5, y0 - 1, y0 + 8, 0, z) + box(-42, -18, y1 - 8, y1 + 1, 0, z) + box(x1 - 8, x1 + 1, 25.5, 49.5, 0, z)
    l = round_edges(box(x0, x1, y0, y1, z, z + LID), Axis.Z, 4) + lip
    for x, y in FOOT_PINS:
        l -= box(x - HOLE_T / 2, x + HOLE_T / 2, y - HOLE_W / 2, y + HOLE_W / 2, z - 1, z + LID + 1)
    l -= zcyl(-TX + CABLE[0], D + CABLE[1], z - 1, z + LID + 1, CABLE[2])
    return one(l)

def snap_test():
    """A block as thick as every joint, to try the pin first."""
    return one(box(-8, 8, -8, 8, 0, GRIP) - box(-HOLE_W / 2, HOLE_W / 2, -HOLE_T / 2, HOLE_T / 2, -1, GRIP + 1))

def snap_build():
    s, lg = snap_sign(), sign_logo()
    parts = dict(shell=snap_shell(), cover=snap_cover(), sign=s, logo=lg, tower=snap_tower(), shield_base=snap_base(), shield_hull=snap_hull(),
                 lipo_tray=snap_tray(), lipo_lid=snap_lid())
    pins = Compound(children=[Pos(k // 5 * 18, k % 5 * 11, 0) * pin() for k in range(10)])
    return parts, {
        '0-fit-test/frame': on_bed(one(parts['shell'] & box(-49, 49, -1, 9.2, -29, 28.5)), FACE_DOWN),
        '0-fit-test/pin-and-block': on_bed(Compound(children=[pin(), Pos(4, 18, 0) * snap_test()])),
        '1-screen-and-truss/pins-10x': on_bed(pins),
        '1-screen-and-truss/screen-front': on_bed(parts['shell'], FACE_DOWN),
        '1-screen-and-truss/screen-cover': on_bed(parts['cover'], BACK_DOWN),
        '1-screen-and-truss/sign': on_bed(Compound(children=[s, *lg.solids()]), BACK_DOWN),
        '1-screen-and-truss/truss-tower-2x': on_bed(parts['tower'], FACE_DOWN),
        '2a-base-18650-shield/platform': on_bed(parts['shield_base']),
        '2a-base-18650-shield/battery-box': on_bed(parts['shield_hull'], Rot(180, 0, 0)),
        '2b-base-lipo/platform-tray': on_bed(parts['lipo_tray']),
        '2b-base-lipo/platform-lid': on_bed(parts['lipo_lid'], Rot(180, 0, 0)),
    }

if __name__ == '__main__':
    export(snap_build()[1], 'print-snap')
