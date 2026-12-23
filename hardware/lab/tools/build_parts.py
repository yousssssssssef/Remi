"""Models every part of the bench in Blender and exports models/parts.glb.
Run through tools/build.sh. Units are millimetres. Coordinates below are the web scene's: x right, y up, z toward you."""
import bpy, math, sys, random
import numpy as np
from mathutils import Vector
TEX, OUT = sys.argv[sys.argv.index('--') + 1:][:2]
bpy.ops.wm.read_factory_settings(use_empty=True)
P = 2.54
B = lambda x, y, z: Vector((x, -z, y))

# ---------------------------------------------------------------- materials
mats = {}
def lin(h):
    c = [int(h[i:i + 2], 16) / 255 for i in (1, 3, 5)]
    return [v / 12.92 if v <= .04045 else ((v + .055) / 1.055) ** 2.4 for v in c] + [1]
def mat(name, color='#ffffff', rough=.5, metal=0, coat=0, tex=None, height=None, bump=1.0, emit=0, alpha=1):
    if name in mats: return mats[name]
    m = bpy.data.materials.new(name); m.use_nodes = True
    nt = m.node_tree; b = next(n for n in nt.nodes if n.type == 'BSDF_PRINCIPLED')
    b.inputs['Base Color'].default_value = lin(color); b.inputs['Roughness'].default_value = rough
    b.inputs['Metallic'].default_value = metal; b.inputs['Coat Weight'].default_value = coat; b.inputs['Coat Roughness'].default_value = .18
    if alpha < 1: b.inputs['Alpha'].default_value = alpha
    if emit: b.inputs['Emission Color'].default_value = lin(color); b.inputs['Emission Strength'].default_value = emit
    if tex:
        n = nt.nodes.new('ShaderNodeTexImage'); n.image = bpy.data.images.load(f'{TEX}/{tex}.png'); nt.links.new(n.outputs['Color'], b.inputs['Base Color'])
    if height:
        n = nt.nodes.new('ShaderNodeTexImage'); n.image = normal_map(height, bump); nm = nt.nodes.new('ShaderNodeNormalMap')
        nt.links.new(n.outputs['Color'], nm.inputs['Color']); nt.links.new(nm.outputs['Normal'], b.inputs['Normal'])
    mats[name] = m; return m
def normal_map(name, k):
    src = bpy.data.images.load(f'{TEX}/{name}.png'); w, h = src.size
    a = np.empty(w * h * 4, np.float32); src.pixels.foreach_get(a); g = a.reshape(h, w, 4)[..., 0]
    gy, gx = np.gradient(g); nx, ny = -gx * k * 3, -gy * k * 3; l = np.sqrt(nx * nx + ny * ny + 1)
    o = np.ones((h, w, 4), np.float32); o[..., 0] = nx / l * .5 + .5; o[..., 1] = ny / l * .5 + .5; o[..., 2] = 1 / l * .5 + .5
    im = bpy.data.images.new(name + '_n', w, h, is_data=True); im.pixels.foreach_set(o.ravel()); im.update(); im.filepath_raw = f'{TEX}/{name}_n.png'; im.file_format = 'PNG'; im.save(); return im

GOLD = mat('gold', '#e3b85c', .28, 1); TIN = mat('tin', '#d5d8da', .3, 1); STEEL = mat('steel', '#b4b9bd', .36, 1); LID = mat('lid', '#c9cdd0', .3, 1)
BLACK = mat('black_plastic', '#15171a', .55); CHIP = mat('chip', '#1b1d20', .42); WHITE = mat('white_plastic', '#eef0ec', .45); GREEN = mat('terminal_green', '#187a45', .42)
CERAMIC = mat('ceramic', '#b99a6b', .5); RES = mat('resistor', '#22262a', .35, 0, .4); TANT = mat('tantalum', '#d9b04a', .5); GLASS = mat('glass', '#07080a', .08, 0, 1)

# ---------------------------------------------------------------- shapes
cur = []
def done(o, m):
    if m: o.data.materials.append(m)
    cur.append(o); return o
def apply(o):
    bpy.context.view_layer.objects.active = o
    for x in bpy.context.selected_objects: x.select_set(False)
    o.select_set(True); bpy.ops.object.convert(target='MESH')
def smooth(o, deg=35):
    bpy.context.view_layer.objects.active = o
    for x in bpy.context.selected_objects: x.select_set(False)
    o.select_set(True); bpy.ops.object.shade_smooth_by_angle(angle=math.radians(deg))
def box(w, h, d, x, y, z, m, r=.12, seg=2):
    bpy.ops.mesh.primitive_cube_add(size=1, location=B(x, y, z)); o = bpy.context.object; o.scale = (w, d, h); bpy.ops.object.transform_apply(location=False, rotation=False)
    if r:
        b = o.modifiers.new('b', 'BEVEL'); b.width = min(r, w * .49, h * .49, d * .49); b.segments = seg; apply(o); smooth(o)
    return done(o, m)
def cyl(r, h, x, y, z, m, n=40, r2=None, bev=.15, axis='y'):
    bpy.ops.mesh.primitive_cone_add(vertices=n, radius1=r, radius2=r if r2 is None else r2, depth=h, location=B(x, y, z)); o = bpy.context.object
    if axis == 'z': o.rotation_euler = (math.pi / 2, 0, 0)
    if axis == 'x': o.rotation_euler = (0, math.pi / 2, 0)
    bpy.ops.object.transform_apply(location=False)
    if bev: b = o.modifiers.new('b', 'BEVEL'); b.width = bev; b.segments = 2; b.limit_method = 'ANGLE'; b.angle_limit = math.radians(50); apply(o)
    smooth(o); return done(o, m)
def lathe(profile, x, y, z, m, n=72):
    v, f = [], []
    for r, h in profile:
        for i in range(n): a = 2 * math.pi * i / n; v.append((r * math.cos(a), r * math.sin(a), h))
    for j in range(len(profile) - 1):
        for i in range(n): k = (i + 1) % n; f.append((j * n + i, j * n + k, (j + 1) * n + k, (j + 1) * n + i))
    return mesh(v, f, x, y, z, m)
def mesh(v, f, x, y, z, m, deg=35):
    me = bpy.data.meshes.new('m'); me.from_pydata(v, [], f); me.update(); o = bpy.data.objects.new('m', me); bpy.context.collection.objects.link(o)
    o.location = B(x, y, z); smooth(o, deg); return done(o, m)
def sheet(w, d, x, y, z, m, disc=False):  # flat printed face, texture's top edge at the back
    n = 64 if disc else 4
    if disc: v = [(w / 2 * math.cos(2 * math.pi * i / n), w / 2 * math.sin(2 * math.pi * i / n), 0) for i in range(n)]
    else: v = [(-w / 2, -d / 2, 0), (w / 2, -d / 2, 0), (w / 2, d / 2, 0), (-w / 2, d / 2, 0)]
    o = mesh(v, [tuple(range(n))], x, y, z, m); uv = o.data.uv_layers.new(name='UVMap')
    for l in o.data.loops: p = v[l.vertex_index]; uv.data[l.index].uv = (p[0] / w + .5, p[1] / d + .5)
    return o
def tube(points, r, m):
    c = bpy.data.curves.new('c', 'CURVE'); c.dimensions = '3D'; c.bevel_depth = r; c.bevel_resolution = 3; c.resolution_u = 10
    s = c.splines.new('NURBS'); s.points.add(len(points) - 1); s.use_endpoint_u = True; s.order_u = 4
    for p, q in zip(s.points, points): p.co = (*B(*q), 1)
    o = bpy.data.objects.new('c', c); bpy.context.collection.objects.link(o); apply(o); return done(o, m)
def pcb(name, w, d, x, y, z, color, t=1.6, r=.7, disc=False):
    edge = mat('edge_' + name, color, .5)
    if disc: cyl(w / 2, t, x, y, z, edge, 64, bev=.08)
    else:
        o = box(w, t, d, x, y, z, edge, 0); bpy.context.view_layer.objects.active = o
        b = o.modifiers.new('b', 'BEVEL'); b.width = .1; b.segments = 1; apply(o); smooth(o)
    sheet(w - .12, d - .12, x, y + t / 2 + .012, z, mat('top_' + name, '#ffffff', .42, 0, .55, name, name + '_h', .55), disc)
def pins(n, x, y, z, dx, dz, length=8.4, plastic=True, axis=None):  # header under a board, or sideways along `axis` x
    for i in range(n):
        px, pz = x + i * dx, z + i * dz
        if axis == 'x':
            box(length, .64, .64, px - length / 2, y, pz, GOLD, .16, 1); continue
        box(.64, length + 1.6 + 1.1, .64, px, y - length / 2 + 1.35, pz, GOLD, .16, 1)
        cyl(.8, .5, px, y + 1.75, pz, TIN, 14, .4, 0)
    if plastic:
        L = n * P
        box(L if dx else 2.5, 2.5, L if dz else 2.5, x + dx * (n - 1) / 2, y - 1.25, z + dz * (n - 1) / 2, BLACK, .3, 1)
def smd(kind, x, z, y=1.6, rot=False, s=1):
    w, h, d = (1.9 * s, .7 * s, 1.1 * s)
    if rot: w, d = d, w
    box(w * (.5 if not rot else 1), h * .92, d * (.5 if rot else 1), x, y + h * .46, z, kind, .05, 1)
    for e in (-1, 1): box(w * .26 if not rot else w, h, d * .26 if rot else d, x + (0 if rot else e * w * .37), y + h / 2, z + (e * d * .37 if rot else 0), TIN, .06, 1)
def ic(w, d, x, z, n, y=1.6, h=1.1, side='z', m=CHIP):
    box(w, h, d, x, y + h / 2 + .12, z, m, .12); cyl(.28, .02, x - w * .32, y + h + .13, z - d * .3, RES, 14, bev=0)
    for i in range(n):
        o = (i - (n - 1) / 2) * 1.27 * (.5 if n > 5 else 1)
        for e in (-1, 1):
            if side == 'z': box(.42, .18, 1.1, x + o, y + .16, z + e * (d / 2 + .4), TIN, .04, 1)
            else: box(1.1, .18, .42, x + e * (w / 2 + .4), y + .16, z + o, TIN, .04, 1)
def usbc(x, z, y=1.6, axis='z'):  # open mouth toward +z (or +x)
    prof, W, H, L = [], 8.94, 3.26, 7.4
    def ringpts(w, h, r, n=8):
        out = []
        for cx, cy, a0 in ((w / 2 - r, h / 2 - r, 0), (-w / 2 + r, h / 2 - r, 90), (-w / 2 + r, -h / 2 + r, 180), (w / 2 - r, -h / 2 + r, 270)):
            for k in range(n + 1): a = math.radians(a0 + 90 * k / n); out.append((cx + r * math.cos(a), cy + r * math.sin(a)))
        return out
    a, b = ringpts(W, H, 1.6), ringpts(W - .7, H - .7, 1.25); n = len(a); v = []; f = []
    rings = [(a, -L / 2), (a, L / 2), (b, L / 2), (b, -L / 2 + 1)]
    for pts, l in rings:
        for u, w in pts: v.append((u, -l, w) if axis == 'z' else (l, u, w))
    for j in range(3):
        for i in range(n): k = (i + 1) % n; q = (j * n + i, j * n + k, (j + 1) * n + k, (j + 1) * n + i); f.append(q if axis == 'z' else q)
    f += [tuple(range(n)), tuple(range(3 * n, 4 * n))]
    o = mesh(v, f, x, y + H / 2 + .05, z, STEEL)
    bpy.context.view_layer.objects.active = o; bpy.ops.object.mode_set(mode='EDIT'); bpy.ops.mesh.select_all(action='SELECT'); bpy.ops.mesh.normals_make_consistent(inside=False); bpy.ops.object.mode_set(mode='OBJECT')
    if axis == 'z': box(6.6, .7, 5, x, y + H / 2 + .05, z + .6, BLACK, .1, 1)
    else: box(5, .7, 6.6, x + .6, y + H / 2 + .05, z, BLACK, .1, 1)
def button(x, z, y=1.6):
    box(4, 1.5, 3, x, y + .75, z, STEEL, .15); cyl(.85, .7, x, y + 1.8, z, BLACK, 24)

def finish(name, specials=()):
    """Join everything made since the last call into one object called `name`; specials keep their own node."""
    global cur
    root = bpy.data.objects.new(name, None); bpy.context.collection.objects.link(root)
    keep = [o for o, _ in specials]; rest = [o for o in cur if o not in keep]
    for x in bpy.context.selected_objects: x.select_set(False)
    for o in rest: o.select_set(True)
    bpy.context.view_layer.objects.active = rest[0]; bpy.ops.object.join(); j = bpy.context.object
    bpy.ops.object.transform_apply(location=True, rotation=True, scale=True); j.name = name + '_body'; j.data.name = name + '_body'; j.parent = root
    for o, n in specials: o.name = n; o.data.name = n; o.parent = root
    cur = []

# ---------------------------------------------------------------- parts
box(35, 9.5, 82.5, 0, 4.75 - .02, 0, WHITE, .5, 3)
sheet(34.2, 81.7, 0, 9.5, 0, mat('bb_top', '#ffffff', .5, tex='bb', height='bb_h', bump=1.4)); finish('board')
box(9.4, 9.5, 82.5, 0, 4.75 - .02, 0, WHITE, .5, 3)
sheet(9, 81.7, 0, 9.5, 0, mat('rail_top', '#ffffff', .5, tex='rail', height='rail_h', bump=1.4)); finish('rail')

pcb('s3', 28, 63, 0, .8, 1.5, '#0e1012')
box(18, .8, 25.5, 0, 2, -22, mat('module', '#101214', .5), .08); box(15.8, 2.5, 17.6, 0, 3.6, -18.6, LID, .35, 3)
sheet(14.9, 16.7, 0, 4.862, -18.6, mat('lid_s3', '#ffffff', .34, .92, tex='shield_s3'))
for i in range(5): box(1, .05, 4.6, -6.4 + i * 3.1, 2.42, -31.2, GOLD, 0)
for i in range(4): box(4.1, .05, .8, -4.85 + i * 3.1, 2.42, -33.1 if i % 2 else -29.3, GOLD, 0)
for i in range(14):
    for s in (-1, 1): box(.9, .5, .8, s * 9, 1.85, -26.2 + i * 1.27, TIN, .1, 1)
for i in range(10): box(.8, .5, .9, -5.7 + i * 1.27, 1.85, -9.2, TIN, .1, 1)
usbc(-6, 30); usbc(6, 30); button(5, -4.3); button(5, 1.2)
ic(6.5, 3.5, -4.6, .6, 3, h=1.5); box(3.2, .25, 1.5, -4.6, 1.75, -2, TIN, .05, 1)
for z in (-5.4, 5.6): box(3.4, 1.7, 1.9, -5.2, 2.45, z, TANT, .15); box(.9, 1.72, 1.92, -6.4, 2.45, z, CERAMIC, .1)
ic(4.4, 4.4, 5, 9.6, 7, h=.8); 
for i, (x, z) in enumerate([(1.4, -7), (-1.2, -6.5), (1, 5), (1, 7), (1, 9), (3, 15), (5, 15), (7, 15), (-1, 17), (1, 17), (-7, 17.4), (-4.6, 17.4), (4.2, 18.6), (6.6, 18.6), (-2, 21), (0, 21)]): smd(RES if i % 3 else CERAMIC, x, z, rot=i % 2 == 0)
box(5, 1.5, 5, -5, 2.35, 12, WHITE, .2); led = cyl(1.75, .16, -5, 3.13, 12, mat('rgb_led', '#f4f1e4', .4), 32, bev=0)
pins(22, -12.7, 0, -26.67, 0, P); pins(22, 12.7, 0, -26.67, 0, P); finish('s3', [(led, 's3_led')])

pcb('amp', 17.8, 19.1, 0, .8, 0, '#4b2c86'); pins(7, -7.62, 0, 8, P, 0)
box(7.2, 6.2, 6.6, 0, 4.7, -6.2, GREEN, .25); box(7.2, 2.2, 3.6, 0, 8.6, -5.4, GREEN, .25)
for x in (-1.75, 1.75): cyl(1.35, .5, x, 9.75, -5.4, STEEL, 28); box(2.1, .3, .35, x, 10.05, -5.4, BLACK, 0); box(2.3, 2.6, .5, x, 4, -9.35, BLACK, .1, 1)
ic(3, 3, -1, .7, 4, h=.75)
for i, (x, z) in enumerate([(-6.6, 1.2), (-5, 3.4), (3, 1), (5, 3), (6.8, .6), (2.6, 3.6), (6.6, -3.8), (-6.6, -4)]): smd(CERAMIC if i % 2 else RES, x, z, rot=i % 3 == 0)
finish('amp')

BLUE = pcb('mic', 14, 14, 0, .6, 0, '#1b4fae', 1.2, disc=True)
for z in (-3.81, 3.81): pins(3, -2.54, 0, z, P, 0)
box(3.8, 1, 3, 1.8, -.5, 0, LID, .2); smd(CERAMIC, -4.6, 1.4, 1.2, True); smd(RES, -4.6, -1.2, 1.2, True); finish('mic')

pcb('ky040', 19, 26.5, 0, .8, 0, '#0f1113'); pins(5, -7.3, 2.9, -8.08, 0, P, 10.6, False, 'x'); box(2.5, 2.5, 5 * P, -8.2, 2.9, -3, BLACK, .3, 1)
box(12.4, 5, 13.4, 0, 4.1, 3, STEEL, .5, 3); box(12.6, 1.2, 11.6, 0, 2.2, 3, BLACK, .1)
for x in (-6.35, 6.35): box(.4, 4.6, 5, x, 3.4, 3, STEEL, .1, 1)
for i in range(9): cyl(3.5, .42, 0, 6.85 + i * .72, 3, STEEL, 40, bev=.1); cyl(3.15, .32, 0, 7.2 + i * .72, 3, STEEL, 40, bev=0)
cyl(5.6, 1.1, 0, 7.6, 3, STEEL, 6, bev=.12)
smd(RES, 5.4, -6.4); smd(RES, 2.4, -6.4)
def knob():
    n, v, f = 144, [], []
    prof = [(0, 23.4), (7.4, 23.4), (8.3, 23.1), (8.7, 22.4), (9, 21.6), (9, 13.6), (8.6, 12.9), (8.6, 12.2), (0, 12.2)]
    for j, (r, h) in enumerate(prof):
        for i in range(n): a = 2 * math.pi * i / n; q = r - (.24 if j in (4, 5) and i % 2 else 0); v.append((q * math.cos(a), q * math.sin(a), h))
    for j in range(len(prof) - 1):
        for i in range(n): k = (i + 1) % n; f.append((j * n + i, (j + 1) * n + i, (j + 1) * n + k, j * n + k))
    a = mesh(v, f, 0, 0, 3, mat('knob', '#cfd3d6', .3, 1), 28); b = cyl(3, 16, 0, 15, 3, STEEL, 32); c = box(.9, .12, 5, 0, 23.44, -2.4, BLACK, 0)
    for x in bpy.context.selected_objects: x.select_set(False)
    for o in (a, b, c): o.select_set(True); cur.remove(o)
    bpy.context.view_layer.objects.active = a; bpy.ops.object.join(); a.select_set(True); bpy.ops.object.origin_set(type='ORIGIN_CURSOR') if False else None
    cur.append(a); return a
finish('ky040', [(knob(), 'ky_knob')])

pcb('tft', 34, 56.4, 0, .8, 0, '#b3171d'); pins(8, -8.89, 0, 25.6, P, 0)
box(34.4, 2.9, 43, 0, 3.05, -1.9, WHITE, .25); box(33.2, .5, 41, 0, 4.4, -2.4, GLASS, .15)
scr = sheet(28.03, 35.04, 0, 4.67, -3.6, mat('screen', '#000000', .2))
box(17.4, .12, 5.4, 0, 4.7, 18.8, mat('flex', '#c57a1e', .35, .2, .5), 0); tube([(-8, 4.7, 21.4), (0, 4.75, 21.6), (8, 4.7, 21.4)], .35, mat('flex2', '#a8620f', .4))
box(7, .08, 7, 18.2, 4.75, -21, mat('peel', '#1c4fd8', .35, 0, .5), 0)
for x, z in ((-14.6, -25.6), (14.6, -25.6), (-14.6, 25.6), (14.6, 25.6)): cyl(1.45, .05, x, 1.63, z, BLACK, 28, bev=0)
box(26, 2.4, 27, 0, -1.2, -7, LID, .3); finish('tft', [(scr, 'tft_screen')])

SPK = mat('speaker_black', '#121315', .38, 0, .35)
lathe([(0, 0), (18.6, 0), (20, .6), (20, 4.4), (19.6, 5.4), (18.7, 5.6), (18.1, 5.2), (17.8, 4.4)], 0, 0, 0, SPK, 96)
def cone():
    n, m, v, f = 144, 26, [], []
    for j in range(m + 1):
        r = 17.9 * (1 - j / m) + .01
        for i in range(n):
            a = 2 * math.pi * i / n; h = 4.5
            if r > 15.2: h += math.sin((17.9 - r) / 2.7 * math.pi) * .9
            else: h -= (15.2 - r) * .13
            if 7.6 < r < 15: h += .42 * math.sin(24 * a + r * 1.05) * math.sin((r - 7.6) / 7.4 * math.pi)
            if r < 7: h += .45 * math.cos(r / 7 * math.pi * 3) + .9 * max(0, 1 - (r / 5) ** 2)
            v.append((r * math.cos(a), r * math.sin(a), h))
    for j in range(m):
        for i in range(n): k = (i + 1) % n; f.append((j * n + i, j * n + k, (j + 1) * n + k, (j + 1) * n + i))
    return mesh(v, f, 0, 0, 0, SPK, 60)
c = cone(); box(6, 2, 3, 19.4, 1.4, 0, SPK, .4); finish('speaker', [(c, 'spk_cone')])

pcb('cam', 27, 40.5, 0, .5, 0, '#0f1214', 1.0); box(18, .8, 25.5, 0, 1.4, -7.4, mat('module'), .08); box(15.8, 2.4, 17.6, 0, 3, -4, LID, .35, 3)
sheet(14.9, 16.7, 0, 4.215, -4, mat('lid_cam', '#ffffff', .34, .92, tex='shield_cam'))
for i in range(5): box(1, .05, 4.4, -6.4 + i * 3.1, 1.83, -16.6, GOLD, 0)
for i in range(4): box(4.1, .05, .8, -4.85 + i * 3.1, 1.83, -18.4 if i % 2 else -14.8, GOLD, 0)
box(10, 1.6, 5, 0, 1.8, 17, BLACK, .2); box(8.5, 3, 8.5, 0, 3.4, 11.4, BLACK, .4, 3); lathe([(3.9, 0), (3.9, 2.2), (3.5, 2.6), (2.4, 2.6), (2.1, 2.0), (2, 1.2), (0, 1.2)], 0, 4.9, 11.4, BLACK, 56)
o = cyl(1.9, .5, 0, 6.35, 11.4, mat('lens', '#1a1030', .03, .3, 1), 40, 1.2, .1); box(3, .9, 3, -9.2, 1.5, 16.6, mat('flash', '#f6efc4', .3), .15); button(9.2, 17.4, 1.0)
for i, (x, z) in enumerate([(-7, 9), (-7, 11), (7, 9.4), (7, 11.6), (6, 13.4)]): smd(CERAMIC if i % 2 else RES, x, z, 1.0)
for s in (-1, 1): pins(8, s * 11.43, 0, -8.89, 0, P, 7)
finish('cam')
pcb('mb', 27, 40, 0, .6, 0, '#0f1214', 1.2)
for x in (-11.43, 11.43): box(2.6, 8.4, 20.5, x, 5.4, 0, BLACK, .2)
box(7.6, 2.8, 5.8, 0, 2.6, 17.6, STEEL, .7, 3); box(6.2, 1.5, .3, 0, 2.6, 20.42, BLACK, .1); ic(4, 9, 0, 6, 8, 1.2, 1.3, 'x'); button(-8.6, 15.6, 1.2); button(8.6, 15.6, 1.2); finish('mb')

pcb('charger', 28, 17, 0, .8, 0, '#12408f'); usbc(11.4, 0, axis='x'); ic(5, 4, 2, 0, 4, h=1.4); ic(3, 4.4, -5.6, -3.6, 4, h=1); ic(3, 2.4, -5.6, 2.8, 3, h=1)
for i, (x, z) in enumerate([(5.6, -5), (5.6, 5), (-1.6, -3), (-1.6, 3), (-1.6, 0), (3, 5), (0, -6)]): smd(CERAMIC if i % 2 else RES, x, z, rot=i % 2 == 0)
finish('charger')

FOIL = mat('foil', '#c9cccf', .33, .85)
box(30, 6, 43, 0, 3, 2.5, FOIL, 1.6, 4); sheet(27, 38, 0, 6.02, 2.8, mat('foil_print', '#ffffff', .36, .8, tex='battery'))
box(30.1, 5, 6, 0, 3, -21, mat('kapton', '#b8740f', .25, .1, .9), 1, 3); box(24, 5.2, 1.4, 0, 3, -23, mat('protect', '#1d5a38', .5), .1)
RED, DARK = mat('lead_red', '#c5221c', .42), mat('lead_black', '#17191b', .42)
for s, m in ((-3, RED), (-1.2, DARK)): tube([(s, 3.4, -23.5), (s, 3.6, -30), (s - 9, 1, -36), (s - 24, .8, -30), (s - 25, .8, -10), (s - 21, .8, 6), (s - 20.5, 2, 14)], .62, m)
box(5.6, 4, 6.4, -22.4, 2, 17, WHITE, .3); finish('battery')

for im in bpy.data.images: im.pack() if im.filepath else None
bpy.ops.export_scene.gltf(filepath=OUT, export_format='GLB', export_image_format='WEBP', export_image_quality=88, export_yup=True, export_apply=True, export_animations=False, export_cameras=False, export_lights=False, export_tangents=False)
tris = sum(len(p.vertices) - 2 for o in bpy.data.objects if o.type == 'MESH' for p in o.data.polygons); print('TRIANGLES', tris, 'OBJECTS', len(bpy.data.objects))
if '--save' in sys.argv: bpy.ops.wm.save_as_mainfile(filepath=OUT.replace('.glb', '.blend'))
