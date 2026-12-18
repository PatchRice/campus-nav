"""Build a self-contained site from the same graph as the desktop app."""
from pathlib import Path
import json
import os
import subprocess
import tempfile
from zipfile import ZipFile, ZIP_DEFLATED

root = Path(__file__).resolve().parents[1]
os.chdir(root)
flags = subprocess.check_output(["pkg-config", "--cflags", "--libs", "yaml-cpp"], text=True)
with tempfile.TemporaryDirectory() as tmp:
    export = Path(tmp) / "export"
    subprocess.run([os.environ.get("CXX", "c++"), "-std=c++20", "-Isrc",
                    "web/export.cpp", "src/data.cpp", *flags.split(), "-o", export], check=True)
    graph = subprocess.check_output([export])
    layers = json.loads(subprocess.check_output([export, "images"]))
    archive = Path(tmp) / "campus-nav-web.zip"
    with ZipFile(archive, "w", ZIP_DEFLATED) as site:
        site.writestr("data.js", graph)
        for file in ["index.html", "app.js", "style.css"]:
            site.write(root / "web" / file, file)
        for image in sorted(set(layers)):
            site.write(image)
        site.write("LICENSE")
    (root / archive.name).write_bytes(archive.read_bytes())
    print(archive.name, len(layers), "layers")
