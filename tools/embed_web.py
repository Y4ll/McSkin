#!/usr/bin/env python3
"""Mete web/index.html dentro del PKG (app/src/page.h)."""
import pathlib
root = pathlib.Path(__file__).resolve().parent.parent
html = (root / "web" / "index.html").read_text(encoding="utf-8")
html = html.replace("<script>", "<script>window.FROM_PS4=true;</script>\n<script>", 1)
data = html.encode("utf-8")
rows = [",".join(str(b) for b in data[i:i + 24]) for i in range(0, len(data), 24)]
(root / "app" / "src" / "page.h").write_text(
    "// Generado por tools/embed_web.py - no editar\n#pragma once\n"
    "static const unsigned char PAGE[] = {\n" + ",\n".join(rows) + "\n};\n", encoding="utf-8")
