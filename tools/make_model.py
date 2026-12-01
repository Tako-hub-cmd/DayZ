#!/usr/bin/env python3
"""Erzeugt assets/models/operator.glb: ein facettiertes, humanoides Modell mit Gelenkknoten.

Kein Fremdasset. glTF-Konvention: rechtshändig, Y oben, Blick nach +Z, Meter, Füße auf y = 0.
Gelenke sind Knoten mit dem Präfix "j_"; der Lader bildet daraus das Wireframe-Skelett.
Aufruf: python3 tools/make_model.py
"""
import json
import math
import os
import struct

positions = []
indices = []


def sub(a, b):
    return (a[0] - b[0], a[1] - b[1], a[2] - b[2])


def cross(a, b):
    return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])


def dot(a, b):
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]


def norm(a):
    length = math.sqrt(dot(a, a)) or 1.0
    return (a[0] / length, a[1] / length, a[2] / length)


def add_part(verts, tris):
    """Fügt ein konvexes Teil an und richtet jedes Dreieck nach außen aus (gegen den Uhrzeigersinn)."""
    base = len(positions)
    cx = sum(v[0] for v in verts) / len(verts)
    cy = sum(v[1] for v in verts) / len(verts)
    cz = sum(v[2] for v in verts) / len(verts)
    positions.extend(verts)
    for a, b, c in tris:
        pa, pb, pc = verts[a], verts[b], verts[c]
        n = cross(sub(pb, pa), sub(pc, pa))
        centre = ((pa[0] + pb[0] + pc[0]) / 3 - cx, (pa[1] + pb[1] + pc[1]) / 3 - cy, (pa[2] + pb[2] + pc[2]) / 3 - cz)
        if dot(n, centre) < 0:
            b, c = c, b
        indices.extend((base + a, base + b, base + c))


def rings(points, sides):
    """Verbindet Ringe (Mittelpunkt, Achse u, Achse v, Radius u, Radius v) zu einem geschlossenen Körper."""
    verts = []
    for centre, u, v, ru, rv in points:
        for i in range(sides):
            ang = 2 * math.pi * (i + 0.5) / sides
            verts.append(tuple(centre[k] + u[k] * math.cos(ang) * ru + v[k] * math.sin(ang) * rv for k in range(3)))
    tris = []
    for r in range(len(points) - 1):
        for i in range(sides):
            a, b = r * sides + i, r * sides + (i + 1) % sides
            c, d = a + sides, b + sides
            tris += [(a, b, c), (b, d, c)]
    first = len(verts)
    verts.append(points[0][0])
    last = len(verts)
    verts.append(points[-1][0])
    top = (len(points) - 1) * sides
    for i in range(sides):
        tris.append((first, (i + 1) % sides, i))
        tris.append((last, top + i, top + (i + 1) % sides))
    add_part(verts, tris)


def limb(a, b, ra, rb, sides=6):
    axis = norm(sub(b, a))
    helper = (1, 0, 0) if abs(axis[0]) < 0.9 else (0, 0, 1)
    u = norm(cross(axis, helper))
    v = cross(axis, u)
    rings([(a, u, v, ra, ra), (b, u, v, rb, rb)], sides)


def box(centre, size):
    hx, hy, hz = size[0] / 2, size[1] / 2, size[2] / 2
    verts = [(centre[0] + sx * hx, centre[1] + sy * hy, centre[2] + sz * hz) for sx in (-1, 1) for sy in (-1, 1) for sz in (-1, 1)]
    quads = [(0, 1, 3, 2), (4, 6, 7, 5), (0, 4, 5, 1), (2, 3, 7, 6), (0, 2, 6, 4), (1, 5, 7, 3)]
    tris = []
    for a, b, c, d in quads:
        tris += [(a, b, c), (a, c, d)]
    add_part(verts, tris)


X, Z = (1, 0, 0), (0, 0, 1)

# Gelenke: Name -> (Position, Elternteil)
joints = {
    "hips": ((0.0, 0.95, 0.0), None),
    "spine": ((0.0, 1.15, 0.0), "hips"),
    "chest": ((0.0, 1.38, 0.0), "spine"),
    "neck": ((0.0, 1.53, 0.0), "chest"),
    "head": ((0.0, 1.67, 0.0), "neck"),
}
for side, sx in (("l", 1.0), ("r", -1.0)):
    joints[f"{side}_shoulder"] = ((0.20 * sx, 1.46, 0.0), "chest")
    joints[f"{side}_elbow"] = ((0.25 * sx, 1.17, -0.01), f"{side}_shoulder")
    joints[f"{side}_hand"] = ((0.27 * sx, 0.90, 0.04), f"{side}_elbow")
    joints[f"{side}_hip"] = ((0.10 * sx, 0.93, 0.0), "hips")
    joints[f"{side}_knee"] = ((0.11 * sx, 0.50, 0.02), f"{side}_hip")
    joints[f"{side}_foot"] = ((0.11 * sx, 0.07, 0.0), f"{side}_knee")

# Rumpf, Hals und Kopf als achteckige Ringe.
rings([((0, 0.88, 0), X, Z, 0.165, 0.105), ((0, 1.02, 0), X, Z, 0.175, 0.110), ((0, 1.12, 0), X, Z, 0.150, 0.095),
       ((0, 1.30, 0), X, Z, 0.185, 0.110), ((0, 1.46, 0), X, Z, 0.205, 0.115), ((0, 1.51, 0), X, Z, 0.120, 0.085)], 8)
rings([((0, 1.50, 0), X, Z, 0.055, 0.055), ((0, 1.58, 0), X, Z, 0.050, 0.050)], 8)
rings([((0, 1.56, 0.005), X, Z, 0.060, 0.070), ((0, 1.62, 0.010), X, Z, 0.090, 0.100), ((0, 1.70, 0.010), X, Z, 0.098, 0.108),
       ((0, 1.77, 0.005), X, Z, 0.080, 0.090), ((0, 1.81, 0.0), X, Z, 0.035, 0.040)], 8)

for side in ("l", "r"):
    p = {k: joints[f"{side}_{k}"][0] for k in ("shoulder", "elbow", "hand", "hip", "knee", "foot")}
    limb(p["shoulder"], p["elbow"], 0.058, 0.046)
    limb(p["elbow"], p["hand"], 0.045, 0.034)
    box((p["hand"][0], p["hand"][1] - 0.055, p["hand"][2]), (0.045, 0.11, 0.08))
    limb(p["hip"], p["knee"], 0.088, 0.060)
    limb(p["knee"], p["foot"], 0.058, 0.042)
    box((p["foot"][0], 0.035, 0.055), (0.10, 0.07, 0.26))

# ---- GLB schreiben
pos_bytes = b"".join(struct.pack("<3f", *p) for p in positions)
idx_bytes = b"".join(struct.pack("<I", i) for i in indices)
buffer = pos_bytes + idx_bytes
mins = [min(p[k] for p in positions) for k in range(3)]
maxs = [max(p[k] for p in positions) for k in range(3)]

nodes = [{"name": "Body", "mesh": 0}]
order = list(joints.keys())
index_of = {name: i + 1 for i, name in enumerate(order)}
for name in order:
    pos, parent = joints[name]
    local = pos if parent is None else sub(pos, joints[parent][0])
    node = {"name": "j_" + name, "translation": [round(c, 5) for c in local]}
    children = [index_of[n] for n in order if joints[n][1] == name]
    if children:
        node["children"] = children
    nodes.append(node)

gltf = {
    "asset": {"version": "2.0", "generator": "tools/make_model.py"},
    "scene": 0,
    "scenes": [{"name": "Operator", "nodes": [0, index_of["hips"]]}],
    "nodes": nodes,
    "meshes": [{"name": "Body", "primitives": [{"attributes": {"POSITION": 0}, "indices": 1, "mode": 4}]}],
    "accessors": [
        {"bufferView": 0, "componentType": 5126, "count": len(positions), "type": "VEC3", "min": mins, "max": maxs},
        {"bufferView": 1, "componentType": 5125, "count": len(indices), "type": "SCALAR"},
    ],
    "bufferViews": [
        {"buffer": 0, "byteOffset": 0, "byteLength": len(pos_bytes), "target": 34962},
        {"buffer": 0, "byteOffset": len(pos_bytes), "byteLength": len(idx_bytes), "target": 34963},
    ],
    "buffers": [{"byteLength": len(buffer)}],
}

json_bytes = json.dumps(gltf, separators=(",", ":")).encode("utf-8")
json_bytes += b" " * (-len(json_bytes) % 4)
buffer += b"\0" * (-len(buffer) % 4)
total = 12 + 8 + len(json_bytes) + 8 + len(buffer)
out_path = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "assets", "models", "operator.glb")
os.makedirs(os.path.dirname(out_path), exist_ok=True)
with open(out_path, "wb") as f:
    f.write(struct.pack("<4sII", b"glTF", 2, total))
    f.write(struct.pack("<I4s", len(json_bytes), b"JSON"))
    f.write(json_bytes)
    f.write(struct.pack("<I4s", len(buffer), b"BIN\0"))
    f.write(buffer)
print(f"{out_path}: {len(positions)} Ecken, {len(indices) // 3} Dreiecke, {len(joints)} Gelenke, {total} Byte")
