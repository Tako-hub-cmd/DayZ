#!/usr/bin/env python3
"""Wandelt ein OBJ-Modell in GLB für die Vorschau um.

    python3 tools/obj_to_glb.py modell.obj assets/models/character.glb [--height 1.8] [--turn 0] [--joints gelenke.json]

Übernommen werden Punkte, Dreiecke und – falls vorhanden – die Farben an den Punkten ("v x y z r g b").
Das Modell wird auf die angegebene Höhe (Meter) skaliert, auf den Boden gestellt (y = 0) und um die Hochachse
zentriert. --turn dreht es in 90-Grad-Schritten um die Hochachse, falls es nicht nach vorn (+Z) schaut.

Hat das Modell keine Knochen, schätzt die Vorschau die Gelenke aus der Körperform. Für eine Figur in einer
Pose (angewinkelter Arm, Gegenstand in der Hand) ist das zu ungenau: --joints nimmt eine JSON-Datei
{"joints": {"head": [x, y, z], ...}} in Metern des fertigen Modells und legt sie als Knoten "j_<name>" ab.
Namen: head, neck, chest, hips sowie l_/r_ shoulder, elbow, hand, hip, knee, foot.
"""
import argparse, json, struct, sys

parser = argparse.ArgumentParser()
parser.add_argument("source")
parser.add_argument("target")
parser.add_argument("--height", type=float, default=1.8)
parser.add_argument("--turn", type=int, default=0, choices=[0, 90, 180, 270])
parser.add_argument("--joints")
args = parser.parse_args()

points, colors, indices = [], [], []
for line in open(args.source, encoding="utf-8", errors="replace"):
    parts = line.split()
    if not parts:
        continue
    if parts[0] == "v":
        values = [float(v) for v in parts[1:]]
        points.append(values[:3])
        colors.append(values[3:6] if len(values) >= 6 else None)
    elif parts[0] == "f":
        corner = [int(p.split("/")[0]) for p in parts[1:]]
        corner = [c - 1 if c > 0 else len(points) + c for c in corner]
        for i in range(1, len(corner) - 1):  # Vielecke als Fächer zerlegen
            indices += [corner[0], corner[i], corner[i + 1]]
if not points or not indices:
    sys.exit("Keine Punkte oder Flächen gefunden")

low = [min(p[i] for p in points) for i in range(3)]
high = [max(p[i] for p in points) for i in range(3)]
scale = args.height / (high[1] - low[1])
cx, cz = (low[0] + high[0]) / 2, (low[2] + high[2]) / 2
turn = {0: (1, 0), 90: (0, 1), 180: (-1, 0), 270: (0, -1)}[args.turn]  # (cos, sin)
placed = []
for x, y, z in points:
    x, y, z = (x - cx) * scale, (y - low[1]) * scale, (z - cz) * scale
    placed.append((x * turn[0] + z * turn[1], y, -x * turn[1] + z * turn[0]))
has_color = all(c is not None for c in colors)

position_bytes = b"".join(struct.pack("<3f", *p) for p in placed)
color_bytes = b"".join(struct.pack("<4B", *[max(0, min(255, round(v * 255))) for v in c], 255) for c in colors) if has_color else b""
index_bytes = struct.pack(f"<{len(indices)}I", *indices)
binary = position_bytes + color_bytes + index_bytes
views = [{"buffer": 0, "byteOffset": 0, "byteLength": len(position_bytes), "target": 34962}]
accessors = [{"bufferView": 0, "componentType": 5126, "count": len(placed), "type": "VEC3",
              "min": [min(p[i] for p in placed) for i in range(3)], "max": [max(p[i] for p in placed) for i in range(3)]}]
attributes = {"POSITION": 0}
if has_color:
    views.append({"buffer": 0, "byteOffset": len(position_bytes), "byteLength": len(color_bytes), "target": 34962})
    accessors.append({"bufferView": 1, "componentType": 5121, "normalized": True, "count": len(placed), "type": "VEC4"})
    attributes["COLOR_0"] = 1
views.append({"buffer": 0, "byteOffset": len(position_bytes) + len(color_bytes), "byteLength": len(index_bytes), "target": 34963})
accessors.append({"bufferView": len(views) - 1, "componentType": 5125, "count": len(indices), "type": "SCALAR"})
joints = json.load(open(args.joints, encoding="utf-8"))["joints"] if args.joints else {}
document = {
    "asset": {"version": "2.0", "generator": "tools/obj_to_glb.py"},
    "scene": 0, "scenes": [{"nodes": list(range(1 + len(joints)))}],
    "nodes": [{"name": "Body", "mesh": 0}] + [{"name": f"j_{name}", "translation": position} for name, position in joints.items()],
    "meshes": [{"name": "Body", "primitives": [{"attributes": attributes, "indices": len(accessors) - 1, "mode": 4}]}],
    "accessors": accessors, "bufferViews": views, "buffers": [{"byteLength": len(binary)}],
}
text = json.dumps(document, separators=(",", ":")).encode()
text += b" " * (-len(text) % 4)
binary += b"\0" * (-len(binary) % 4)
with open(args.target, "wb") as out:
    out.write(struct.pack("<4sII", b"glTF", 2, 12 + 8 + len(text) + 8 + len(binary)))
    out.write(struct.pack("<I4s", len(text), b"JSON") + text)
    out.write(struct.pack("<I4s", len(binary), b"BIN\0") + binary)
print(f"{len(placed)} Punkte, {len(indices) // 3} Dreiecke, Farben: {'ja' if has_color else 'nein'}, Gelenke: {len(joints)}, Höhe {args.height} m -> {args.target}")
