# SPDX-License-Identifier: GPL-3.0-only
"""Build the LaTeX figures of docs/research/figures and render each page to its PNG file.

    uv run --no-project --with pymupdf==1.24.14 python tools/figures/render.py

Needs pdflatex on the PATH with standalone, newtx, amsmath and pgfplots.
"""
from pathlib import Path
import subprocess

import fitz

ROOT = Path(__file__).resolve().parents[2]
FOLDER = ROOT / "docs/research/figures"
BUILD = ROOT / ".pio"
PAGES = {"adaptive-algorithm": (("gateway", "client", "adr"), fitz.csGRAY),
         "scheduler-comparison": (("rules", "theory", "results"), fitz.csRGB)}

BUILD.mkdir(exist_ok=True)
for source, (names, colours) in PAGES.items():
    subprocess.run(["pdflatex", "-interaction=nonstopmode", "-halt-on-error", f"-output-directory={BUILD}",
                    f"{source}.tex"], cwd=FOLDER, check=True, stdout=subprocess.DEVNULL)
    with fitz.open(BUILD / f"{source}.pdf") as pdf:
        assert len(pdf) == len(names), f"{source}: {len(pdf)} pages"
        for page, name in zip(pdf, names):
            page.get_pixmap(dpi=288, colorspace=colours).save(FOLDER / f"{source}-{name}.png")
