#!/usr/bin/env python3
"""Erzeugt web/js/strings.js aus src/core/Strings.def (X(ID, "Deutsch", "Englisch")).
Aufruf: python3 tools/gen_web_strings.py"""
import codecs, json, pathlib, re

root = pathlib.Path(__file__).resolve().parent.parent
src = (root / "src/core/Strings.def").read_text(encoding="utf-8")
lit = r'"((?:[^"\\]|\\.)*)"'
de, en = {}, {}
for m in re.finditer(r'^X\((\w+),\s*' + lit + r',\s*' + lit + r'\)', src, re.M):
    decode = lambda s: codecs.escape_decode(s.encode("utf-8"))[0].decode("utf-8")
    de[m.group(1)], en[m.group(1)] = decode(m.group(2)), decode(m.group(3))
out = "// Erzeugt von tools/gen_web_strings.py aus src/core/Strings.def. Nicht von Hand ändern.\n"
out += "export const STRINGS = " + json.dumps({"de": de, "en": en}, ensure_ascii=False, indent=1) + ";\n"
(root / "web/js/strings.js").write_text(out, encoding="utf-8")
print(len(de), "Texte")
