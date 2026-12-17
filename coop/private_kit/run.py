"""Staging for the private Windows playtest. No links and no solo save import."""
import json
import os
from pathlib import Path
import shutil

ROOT = Path(__file__).resolve().parents[1]
WINDOWS = os.name == "nt"
BOX = os.environ["R2_RUN_BOX"]


def game_dir():
    return str(Path(json.loads((ROOT/"local.json").read_text(encoding="ascii"))["gog"]).parent)


def set_ini(ini, key, value):
    path = Path(ini)
    lines = path.read_text(encoding="latin1").splitlines()
    for i, line in enumerate(lines):
        if line.partition("=")[0].strip().lower() == key.lower():
            lines[i] = key + "=" + value
            break
    else:
        section = next(i for i, line in enumerate(lines) if line.startswith("["))
        lines.insert(section + 1, key + "=" + value)
    path.write_text("\n".join(lines) + "\n", encoding="latin1")


def build_sandbox(exe):
    game, box, binary = Path(game_dir()), Path(BOX), Path(exe)
    if any(box.iterdir()):
        raise RuntimeError("Need a new private workspace")
    shutil.copytree(game/"DLL", box/"DLL", copy_function=shutil.copyfile)
    plugin = binary.parent/"DLL/GliGL3vf.dll"
    if plugin.is_file():
        shutil.copyfile(plugin, box/"DLL/GliGL3vf.dll")
        shutil.copyfile(binary.parent/"SDL3.dll", box/"SDL3.dll")
    data = box/"Data"
    (data/"SaveGame").mkdir(parents=True)
    for name in ("Game.dsb", "Textures.cnt", "Vignette.cnt"):
        shutil.copyfile(game/"Data"/name, data/name)
    for name in ("Options", "World/Levels", "World/Sound"):
        shutil.copytree(game/"Data"/name, data/name, copy_function=shutil.copyfile)
    shutil.copyfile(game/"ubi.ini", box/"ubi.ini")
    (box/"portable.txt").touch()
    return shutil.copyfile(str(binary), str(box/binary.name))

