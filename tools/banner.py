"""Build the three floating plates of the Octet logo as a glTF mesh.

Run from the repository root, then convert build/octet.gltf with pycgfx.
The checked-in CGFX keeps regular builds independent of the converter.
"""
import base64
import json
import math
import struct
from pathlib import Path

TILT = math.radians(26)
# Face, edge highlight, side, lower bevel. Values are in the banner's RGB space.
PLATES = [
    ("Blue", -3.60, ("457BFF", "88B6FF", "2453CC", "162E85")),
    ("Lagoon", 0.0, ("15C3D0", "7CF6F0", "0987A9", "08537D")),
    ("Mint", 3.60, ("50F5D0", "A6FFEC", "16BFAF", "097F89")),
]


def ring(radius, height, bevel):
    """Trace a filleted diamond counterclockwise as seen from above."""
    points = []
    for corner in range(4):
        angle = corner * math.pi / 2
        for step in range(7):
            a = angle + (step - 3) * math.pi / 12
            x = radius * math.cos(angle) + bevel * math.cos(a)
            z = -radius * math.sin(angle) - bevel * math.sin(a)
            y = height * math.cos(TILT) - z * math.sin(TILT)
            z = height * math.sin(TILT) + z * math.cos(TILT)
            points.append((x, y + 1, z))
    return points


def normal(a, b, c):
    u = [x - y for x, y in zip(b, a)]
    v = [x - y for x, y in zip(c, a)]
    n = [u[i-2] * v[i-1] - u[i-1] * v[i-2] for i in range(3)]
    length = math.hypot(*n)
    return tuple(x / length for x in n)


class Surface:
    def __init__(self):
        self.vertices = {}
        self.indices = []

    def facet(self, *points):
        n = normal(*points[:3])
        ids = [self.vertices.setdefault((p, n), len(self.vertices)) for p in points]
        self.indices.extend(ids[:3])
        if len(points) == 4:
            self.indices.extend((ids[0], ids[2], ids[3]))

    def strip(self, a, b):
        for i in range(len(a)):
            self.facet(a[i-1], b[i-1], b[i], a[i])

    def cap(self, rim):
        for i in range(1, len(rim) - 1):
            self.facet(rim[0], rim[i], rim[i+1])


def plate(height, hollow):
    face, edge, side, shadow = (Surface() for _ in range(4))
    lid = ring(9.45, height + 0.82, 0.49)
    upper = ring(9.45, height + 0.60, 0.75)
    lower = ring(9.45, height - 0.56, 0.75)
    base = ring(9.45, height - 0.82, 0.48)
    edge.strip(lid, upper)
    side.strip(upper, lower)
    shadow.strip(lower, base)
    if hollow:
        # The opening runs through the whole plate, including the underside.
        inner = ring(2.68, height + 0.82, 0.55)
        throat = ring(2.68, height + 0.59, 0.32)
        bottom = ring(2.68, height - 0.82, 0.32)
        face.strip(inner, lid)
        side.strip(throat, inner)
        shadow.strip(bottom, throat)
        shadow.strip(base, bottom)
    else:
        face.cap(lid)
        shadow.cap(base[::-1])
    return face, edge, side, shadow


def model():
    data = bytearray()
    views, accessors, materials, primitives = [], [], [], []

    def accessor(seq, is_index=False):
        while len(data) % 4:
            data.append(0)
        start = len(data)
        if is_index:
            data.extend(struct.pack(f"<{len(seq)}H", *seq))
        else:
            for vertex in seq:
                data.extend(struct.pack("<3f", *vertex))
        views.append(dict(buffer=0, byteOffset=start, byteLength=len(data) - start))
        accessors.append(dict(bufferView=len(views)-1, count=len(seq),
                              type="SCALAR" if is_index else "VEC3",
                              componentType=5123 if is_index else 5126,
                              min=[min(seq)] if is_index else list(map(min, zip(*seq))),
                              max=[max(seq)] if is_index else list(map(max, zip(*seq)))))
        return len(accessors) - 1

    for name, height, colors in PLATES:
        for i, (surface, color) in enumerate(zip(plate(height, height > 0), colors)):
            rgb = [channel / 255 for channel in bytes.fromhex(color)]
            materials.append(dict(name=f"{name}{i}", pbrMetallicRoughness=dict(
                baseColorFactor=rgb + [1], metallicFactor=0, roughnessFactor=0.82)))
            positions, normals = zip(*surface.vertices)
            attributes = dict(POSITION=accessor(positions), NORMAL=accessor(normals))
            primitives.append(dict(attributes=attributes, material=len(materials)-1,
                                   indices=accessor(surface.indices, True), mode=4))
    uri = "data:application/octet-stream;base64," + base64.b64encode(data).decode()
    return dict(asset=dict(version="2.0", generator="Octet"), scene=0,
                scenes=[dict(nodes=[0])], nodes=[dict(name="Octet", mesh=0)],
                meshes=[dict(name="Plates", primitives=primitives)], materials=materials,
                buffers=[dict(uri=uri, byteLength=len(data))],
                bufferViews=views, accessors=accessors)


if __name__ == "__main__":
    Path("build").mkdir(exist_ok=True)
    Path("build/octet.gltf").write_text(json.dumps(model()), encoding="utf-8")
