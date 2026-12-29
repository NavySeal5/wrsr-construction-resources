"""Build the Banana Monument in game metres. Run with Python, NumPy and Pillow."""
from io import BytesIO
from math import cos, sin, tau
from pathlib import Path
from struct import pack, pack_into

import numpy as np
from PIL import Image

OUT = Path(__file__).resolve().parent / "3865869776" / "BananaMonument"
# The order also sets the node numbers in building.bbox.
NODES = ("plaza", "pedestal", "bronze", "enamel", "banana")


def unit(v):
    lengths = np.linalg.norm(v, axis=-1, keepdims=True)
    if np.any(lengths < 1e-8):
        raise ValueError("Degenerate surface")
    return v / lengths


def bounds(points):
    p = points.reshape(-1, 3)
    return pack("<6f", *p.min(0), *p.max(0))


def node(name, index, faces):
    """Write a fromObj node with one material, UVs and per-face collision data."""
    p = np.array([face[0] for face in faces])
    ab, ac = p[:, 1] - p[:, 0], p[:, 2] - p[:, 0]
    normal = unit(np.cross(ab, ac))
    if name == "banana":
        uv = np.array([face[1] for face in faces])
        normals = np.array([face[2] for face in faces])
    else:
        # Project each stone face onto the two axes that it spans.
        axes = np.argmax(abs(normal), axis=1)
        uv = np.array([np.delete(t, axis, axis=1) for t, axis in zip(p, axes)])
        uv *= (0.25, -0.25)
        normals = np.repeat(normal[:, None, :], 3, axis=1)
    du, dv = uv[:, 1] - uv[:, 0], uv[:, 2] - uv[:, 0]
    det = du[:, 0]*dv[:, 1] - du[:, 1]*dv[:, 0]
    tangent = (ab*dv[:, 1, None] - ac*du[:, 1, None]) * np.sign(det[:, None])
    t = np.repeat(tangent[:, None, :], 3, axis=1)
    t = unit(t - normals*np.sum(normals*t, axis=2, keepdims=True))
    b = np.cross(normals, t)*np.sign(det[:, None, None])
    planes = np.column_stack((normal, -np.sum(normal*p[:, 0], axis=1)))
    boxes = np.column_stack((p.min(1), p.max(1)))
    n = len(faces)*3
    assert 0 < n <= 65535
    data = np.arange(n, dtype="<u2").tobytes()
    data += b"".join(v.astype("<f4").tobytes() for v in (p, normals, t, b, uv, planes, boxes))
    data += pack("<3I", 0, n, index)
    box = bounds(p)
    header = pack("<II64sI", 0, len(data)+260, name.encode(), 0)
    header += np.eye(4, dtype="<f4").tobytes()*2 + box
    header += pack("<8I", 1, len(data)+28, n, n, 1, 0, 262458, 0)
    return header + data, pack("<512sI", name.encode(), index) + box


# Centreline and peel radius. The blossom end rests in the bronze socket.
PROFILE = np.array([
    (0.70, 2.50, .33), (.37, 2.72, .45), (-.12, 3.08, .73),
    (-1.23, 4.12, 1.18), (-2.32, 5.79, 1.55), (-3.00, 7.92, 1.75),
    (-3.07, 10.08, 1.83), (-2.45, 12.40, 1.83), (-1.18, 14.49, 1.72),
    (.63, 16.19, 1.50), (2.50, 17.30, 1.13), (3.40, 17.78, .82),
    (4.05, 18.27, .53), (4.55, 18.92, .42), (4.82, 19.58, .38),
    (4.92, 20.00, .48), (4.96, 20.20, .49), (4.97, 20.27, .43)
])


def banana(faces, far):
    # Interpolate each span with a cubic. Keep the end rings even at a distance.
    dist = np.r_[0, np.cumsum(np.linalg.norm(np.diff(PROFILE[:, :2], axis=0), axis=1))]
    dist /= dist[-1]
    slope = np.gradient(PROFILE, dist, axis=0)
    curve = []
    for i, h in enumerate(np.diff(dist)):
        steps = max(1, round(h*(18 if far else 48)))
        for s in np.arange(steps)/steps:
            w = s*s*(3-2*s)
            v = PROFILE[i]*(1-w) + PROFILE[i+1]*w
            v += h*s*(1-s)*((1-s)*slope[i] - s*slope[i+1])
            curve.append((*v, dist[i]+h*s))
    curve.append((*PROFILE[-1], 1))
    x, y, r, along = np.array(curve).T
    dx, dy = unit(np.gradient(np.stack((x, y), axis=1), along, axis=0)).T
    count = 15 if far else 40
    u = np.arange(count)/count
    phi = tau*u + .24 + along[:, None]*.41
    # Five shallow longitudinal ridges run into the narrower stalk.
    rib = np.cos(5*tau*u)
    radius = r[:, None]*(1 + .044*rib + .011*rib**2)
    p = np.stack((x[:, None] + dy[:, None]*radius*np.cos(phi),
                  y[:, None] - dx[:, None]*radius*np.cos(phi),
                  .93*radius*np.sin(phi)), axis=2)
    hoop = np.roll(p, -1, axis=1) - np.roll(p, 1, axis=1)
    normals = unit(np.cross(np.gradient(p, along, axis=0), hoop))
    for j in range(len(curve)-1):
        for i in range(count):
            corners = ((j, i), (j+1, i), (j+1, i+1), (j, i+1))
            for tri in ((0, 1, 2), (0, 2, 3)):
                pairs = [corners[k] for k in tri]
                faces.append(([p[a, b % count] for a, b in pairs],
                              [(b/count, 1-along[a]) for a, b in pairs],
                              [normals[a, b % count] for a, b in pairs]))
    for j in (0, -1):
        for i in range(count):
            a, b = (i, (i+1) % count) if j == 0 else ((i+1) % count, i)
            points = [(x[j], y[j], 0), p[j, a], p[j, b]]
            n = unit(np.cross(points[1]-points[0], points[2]-points[0]))
            # Put the cut ends in the dark tip of the texture.
            uv = [(.5+.18*cos(tau*k/count), .006+.004*sin(tau*k/count)) for k in (a, b)]
            faces.append((points, [(.5, .006), *uv], [n]*3))


def plinth(groups, far):
    def tri(key, a, b, c):
        groups[key].append(((a, b, c),))

    def solid(key, profile, clip=.70, sides=0, centre=(0, 0)):
        # Horizontal rings run clockwise as seen from above.
        outline = [(cos(tau*i/sides), sin(tau*i/sides)) for i in range(sides)] if sides else [
            (1, clip), (clip, 1), (-clip, 1), (-1, clip),
            (-1, -clip), (-clip, -1), (clip, -1), (1, -clip)]
        cx, cz = centre
        rings = [[(cx+x*r, y, cz+z*r) for x, z in outline] for y, r in profile]
        for lo, hi in zip(rings, rings[1:]):
            for i in range(len(outline)):
                tri(key, lo[i-1], hi[i-1], hi[i])
                tri(key, lo[i-1], hi[i], lo[i])
        for i in range(2, len(outline)):
            tri(key, rings[0][0], rings[0][i-1], rings[0][i])
            tri(key, rings[-1][0], rings[-1][i], rings[-1][i-1])

    # Three broad stone treads, a red porphyry drum and a bronze socket.
    for i in range(3):
        h, r = .16*(i+1), 5.86-.43*i
        solid("plaza", [(-.26 if not i else h-.16, r), (h-.035, r), (h, r-.045)], .46)
    solid("pedestal", [(.475, 3.10), (.65, 3.10), (.76, 2.96), (.80, 2.71),
                       (2.02, 2.45), (2.09, 2.66), (2.21, 2.66), (2.26, 2.59)])
    solid("bronze", [(.745, 2.98), (.802, 2.98), (.832, 2.72)])
    solid("bronze", [(1.985, 2.48), (2.035, 2.60), (2.073, 2.60)])
    solid("plaza", [(2.259, 2.40), (2.33, 2.40), (2.38, 2.31)])
    n = 12 if far else 32
    solid("bronze", [(2.375, 1.51), (2.47, 1.51), (2.52, 1.42),
                     (2.53, 1.08), (2.62, .99), (2.88, .83), (2.98, .78)],
          sides=n, centre=(.29, 0))
    if not far:
        for i in range(12):
            a = tau*i/12
            solid("bronze", [(2.51, .075), (2.585, .075)], sides=6,
                  centre=(.29 + 1.27*cos(a), 1.27*sin(a)))

    for side in range(4):
        # Relief follows the slope of each face of the pedestal.
        def point(x, y, d):
            z = 2.71 - .26*(y-.80)/1.22 + d
            return [(x,y,z), (z,y,-x), (-x,y,-z), (-z,y,x)][side]

        def star(mat, size, depth):
            rim = []
            for i in range(10):
                a = tau*i/10
                r = size if i % 2 == 0 else size*.46
                rim.append(point(-r*sin(a), 1.39+r*cos(a), depth))
            for i in range(10):
                tri(mat, point(0, 1.39, depth+.075), rim[i-1], rim[i])

        star("bronze", .54, -.002)
        star("enamel", .44, .011)
        if far:
            continue
        for sign in (-1, 1):
            # Paired ears of wheat. Faceted grains catch the light above the stone.
            def grain(x, y, dx, dy, width):
                cx, cy = x+dx/2, y+dy/2
                k = width / (dx*dx + dy*dy)**.5
                edge = [(x,y), (cx+dy*k,cy-dx*k), (x+dx,y+dy), (cx-dy*k,cy+dx*k)]
                ring = [point(sign*u, v, -.001) for u, v in edge[::sign]]
                for i in range(4):
                    tri("bronze", point(sign*cx, cy, .077), ring[i-1], ring[i])

            grain(.38, .98, 1.21, .53, .048)
            for i in range(6):
                x, y = .63+i*.16, 1.095+i*.071
                grain(x, y, .06, .30, .055)
                grain(x+.045, y, .29, -.048, .052)


def model(far):
    groups = {name: [] for name in NODES}
    plinth(groups, far)
    banana(groups["banana"], far)
    nodes, boxes = zip(*(node(k, i, groups[k]) for i, k in enumerate(NODES)))
    body = b"".join(pack("<64s", k.encode()) for k in NODES) + b"".join(nodes)
    path = OUT / ("banana_lod.nmf" if far else "banana.nmf")
    path.write_bytes(pack("<8sIII", b"fromObj", len(NODES), len(nodes), 20+len(body)) + body)
    if not far:
        (OUT / "building.bbox").write_bytes(pack("<I", len(boxes)) + b"".join(boxes))
        (OUT / "building.fire").write_bytes(pack("<I", 0))
    print(path.name, sum(len(v) for v in groups.values()), "triangles")


def dds(name, rgb):
    """Compress the procedural surface and all mip levels as BC1."""
    pixels = np.clip(np.round(rgb), 0, 255).astype("uint8")
    print(name, "texture mean", pixels.mean((0, 1)).round(1))
    layers = []
    while True:
        h, w, _ = pixels.shape
        data = BytesIO()
        Image.fromarray(pixels).save(data, "DDS", pixel_format="DXT1")
        layers.append(data.getvalue()[128:])
        assert len(layers[-1]) == max(1, h//4)*max(1, w//4)*8
        if w == h == 1:
            break
        pixels = pixels.reshape(max(1, h//2), min(2, h), max(1, w//2), min(2, w), 3)
        pixels = pixels.mean((1, 3)).round().astype("uint8")
    h, w = rgb.shape[:2]
    header = bytearray(128)
    pack_into("<4s7I", header, 0, b"DDS ", 124, 0xa1007, h, w, len(layers[0]), 0, len(layers))
    pack_into("<II4s", header, 76, 32, 4, b"DXT1")
    pack_into("<I", header, 108, 0x401008)
    (OUT / (name+".dds")).write_bytes(header + b"".join(layers))


def textures():
    rng = np.random.default_rng(1958)

    def noise(u, v, w, h):
        # Periodic value noise. It wraps around the fruit and across the paving.
        src = rng.standard_normal((h, w))
        x, y = u*w, v*h
        i, j = np.floor(x).astype(int), np.floor(y).astype(int)
        x, y = x-i, y-j
        a = (1-x)*src[j % h, i % w] + x*src[j % h, (i+1) % w]
        b = (1-x)*src[(j+1) % h, i % w] + x*src[(j+1) % h, (i+1) % w]
        return a*(1-y) + b*y

    v, u = (np.indices((256, 256))+.5)/256
    flecks = rng.normal(0, 11, u.shape)
    shade = 9*noise(u, v, 4, 4) + 7*noise(u, v, 18, 18) + 5*noise(u, v, 70, 70)
    joints = np.minimum(abs((u*4) % 1-.5), abs((v*4) % 1-.5))
    stone = 153 + shade + flecks - 54*(joints < .015) + 12*((joints >= .015) & (joints < .035))
    dds("paving", stone[:, :, None] * [1.01, 1, .95])
    granite = 150 + shade + 1.65*flecks + 43*(noise(u, v, 160, 160) > .87)
    dds("granite", granite[:, :, None] * [1.12, .91, .84])

    v, u = (np.indices((1024, 512))+.5)/np.array([1024, 512])[:, None, None]
    a = 1-v
    ridge = np.cos(tau*5*u)
    brush = noise(u, v, 168, 9)
    stains = noise(u, v, 50, 23)
    grain = rng.normal(0, 3, u.shape)
    shade = 9*ridge + 4*brush + 5*stains + grain + 6*noise(u, v, 14, 7)
    # Gilt plates follow the five ribs. Narrow weld lines cross the shell.
    rings = np.minimum.reduce([abs(a-k) for k in (.115, .29, .50, .705, .835)])
    shade -= 42*np.exp(-(rings/.00095)**2) + 18*np.exp(-((ridge+1)/.034)**2)
    shade += 13*np.exp(-((rings-.002)/.001)**2)
    shade -= 21*np.maximum(0, brush-.65)*np.exp(-rings/.021)
    shade -= 45*np.maximum(0, noise(u, v, 190, 320)-1.65)
    rgb = [216, 165, 42] + shade[:, :, None]*[1, 1.1, .65]

    def mix(colour, alpha):
        weight = np.clip(alpha, 0, 1)[:, :, None]
        rgb[:] = rgb*(1-weight) + (colour+shade[:, :, None]*.70)*weight

    mix([141, 135, 47], (a-.81)*9+brush*.11)
    mix([103, 65, 27], (a-.945)*30+stains*.18)
    mix([67, 41, 28], (a-.980)*140)
    mix([108, 64, 27], (.10-a)*15+brush*.12)
    mix([54, 35, 25], (.025-a)*110)
    dds("peel", rgb)


if __name__ == "__main__":
    model(False)
    model(True)
    textures()
