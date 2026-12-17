"""Read a single guest's OSO_SCENE_RECEIPT without starting the game.

python -B -m view.scene_receipt_profiles guest1.log guest2.log

Windows are observations, not host event attribution or a playback verdict.
Use the host trace and SCENE stream for the intended movie and wire interval.
"""
import argparse
from itertools import groupby
import json
import math
from pathlib import Path
from typing import NamedTuple


def install(checkout):
    """Hook a disposable checkout after the kit's existing view and preview edits."""
    src = Path(checkout) / "Rayman2.exe/src"
    edits = {}
    for path, hooks in (
        (src / "GAM/GameEng.c", (
            (b'#include "../oso_director.h"', b'', b'\n#include "../oso_scene_receipt.h"'),
            (b'        SCT_fn_vSendSectorWhereIAmToViewportWithMirror(',
             b'        oso_scene_receipt_begin(hCamera,&stCameraPos);\n', b''),
            (b'            hCamSector, GAM_g_ulDisplayMode);', b'', b'\n        oso_scene_receipt_end();'))),
        (src / "HIE/HieDraw.c", (
            (b'extern void oso_view_drawn(void *actor);', b'', b'\nextern void oso_scene_receipt_draw(void *actor);'),
            (b'        oso_view_drawn(_hSprObj);', b'', b'\n        oso_scene_receipt_draw(_hSprObj);'))),
    ):
        data = path.read_bytes()
        newline = b"\r\n" if b"\r\n" in data else b"\n"
        if b"oso_scene_receipt" in data:
            raise ValueError(f"Already instrumented: {path}")
        for key, before, after in hooks:
            if data.count(key) != 1:
                raise ValueError(f"Missing or ambiguous scene receipt anchor in {path}: {key!r}")
            data = data.replace(key, (before + key + after).replace(b"\n", newline))
        edits[path] = data
    header = src / "oso_scene_receipt.h"
    with header.open("xb") as out:
        out.write(Path(__file__).with_name(header.name).read_bytes())
    for path, data in edits.items():
        path.write_bytes(data)


class Profile(NamedTuple):
    controller: int
    behaviors: int
    cast: tuple  # fixed cinematic actors only: personal ID, family, model


PROFILES = {
    "Learn_10": Profile(57, 9, ((55, 24, 33), (56, 25, 34))),
    "Bast_20": Profile(102, 9, ((103, 36, 51),)),
    "Ski_60": Profile(46, 9, ((45, 26, 33), (47, 28, 35))),
    # RayDoom, companions, Lums, Polochus, stele and missile. Exclude CamAnim.
    "End_10": Profile(12, 6, tuple((i, i-2, i-1) for i in (*range(13, 24), 25))),
    "Staff_10": Profile(17, 9, ((16, 11, 15), (19, 13, 18))),
}


class Cast(NamedTuple):
    id: int
    family: int
    model: int
    slot: int
    clip: int
    anim_frame: int
    xyz: tuple


class Frame(NamedTuple):
    frame: int
    epoch: int
    tick: int
    seat: int
    level: str
    native: int
    token: int
    controller: int
    state: int
    hero_r: int
    camera: int
    target_hero: int
    xyz: tuple
    y: tuple
    z: tuple
    hero: tuple
    camera_i: int
    cast: tuple

    @property
    def movie_cast(self):
        fixed = PROFILES[self.level].cast
        return tuple(a for a in self.cast if not a.slot and a[:3] in fixed)


def _vector(fields):
    values = tuple(map(float, fields))
    if not all(math.isfinite(v) for v in values):
        raise ValueError("nonfinite viewport sample")
    return values


def frames(path):
    """Yield only complete main viewport traversals. Never join across files."""
    previous = current = None
    with Path(path).open(encoding="ascii") as source:
        for number, line in enumerate(source, 1):
            fields = line.split()
            error = f"{path}:{number}: invalid scene receipt"
            if not line.endswith("\n") or len(fields) < 2:
                raise ValueError(error)
            kind, ordinal = fields[0], int(fields[1])
            if current is None:
                if kind != "PLAY" or len(fields) != 26 or fields[5] not in PROFILES:
                    raise ValueError(error)
                current = Frame(*map(int, fields[1:5]), fields[5], *map(int, fields[6:13]),
                                *(_vector(fields[i:i+3]) for i in range(13, 25, 3)),
                                int(fields[25]), ())
                profile = PROFILES[current.level]
                if (ordinal != (previous.frame+1 if previous else 1)
                        or not 1 <= current.seat <= 4 or current.target_hero not in (-1, 0, 1)
                        or current.controller != profile.controller or not 0 <= current.state <= profile.behaviors
                        or not 0 < current.epoch <= 0xffffffff or not 0 < current.tick <= 0xffffffff
                        or not 0 <= current.token <= 0xffffffff or not 0 <= current.native <= 0xffffffff
                        or not 0 <= current.hero_r <= 65535 or not 0 <= current.camera_i <= 65535
                        or (current.camera_i and current.camera != 2)):
                    raise ValueError(error)
                if previous and (current.epoch < previous.epoch or
                        (current.epoch == previous.epoch and
                         (current.seat != previous.seat or current.level != previous.level or
                          current.tick < previous.tick or current.native < previous.native))):
                    raise ValueError(error)
                cast = []
            elif ordinal != current.frame:
                raise ValueError(error)
            elif kind == "CAST" and len(fields) == 11:
                actor = Cast(*map(int, fields[2:8]), _vector(fields[8:]))
                if (not 0 <= actor.slot <= 4 or not (-1 <= actor.clip <= 65535 and
                        -1 <= actor.anim_frame <= 65535) or (actor.clip == -1) != (actor.anim_frame == -1)):
                    raise ValueError(error)
                cast.append(actor)
            elif kind == "DONE" and len(fields) == 3 and int(fields[2]) == len(cast):
                previous = current._replace(cast=tuple(cast))
                current = None
                yield previous
            else:
                raise ValueError(error)
    if current is not None or previous is None:
        raise ValueError(f"{path}: incomplete or empty scene receipt")


def _window(key, rows):
    epoch, seat, level, token = key
    first = pose = None
    ticks, native, movie, camera, together, extra = (set() for _ in range(6))
    states, reflexes, cameras, clips = set(), set(), set(), {}
    travel = turn = 0.
    for row in rows:
        if first is None:
            first = row
        ticks.add(row.tick)
        native.add(row.native)
        states.add(row.state)
        reflexes.add(row.hero_r)
        cameras.add(row.camera_i)
        if any(a.slot and a.slot != seat for a in row.cast):
            extra.add(row.tick)
        if row.state != 4:
            continue
        movie.add(row.tick)
        if row.camera_i != 9:
            continue
        camera.add(row.tick)
        if pose is None:
            pose = row
        travel = max(travel, math.dist(pose.xyz, row.xyz))
        turn = max(turn, math.dist(pose.y, row.y), math.dist(pose.z, row.z))
        for actor in row.movie_cast:
            together.add(row.tick)
            samples = clips.setdefault(actor.id, set())
            if actor.clip != -1:
                samples.add((actor.clip, actor.anim_frame))
    return dict(epoch=epoch, seat=seat, level=level, token=token, controller=first.controller,
                first=first.tick, last=row.tick, draws=row.frame-first.frame+1,
                ticks=len(ticks), native_frames=len(native), states=sorted(states),
                hero_reflexes=sorted(reflexes), camera_states=sorted(cameras),
                local_i4_ticks=len(movie), i4_camera9_ticks=len(camera),
                i4_camera9_cast_ticks=len(together), extra_avatar_ticks=len(extra),
                camera_displacement=travel, camera_axis_delta=turn,
                distinct_cast_poses={i: len(poses) for i, poses in clips.items()})


def summarize(path):
    return [_window(key, rows) for key, rows in groupby(
        frames(path), lambda f: (f.epoch, f.seat, f.level, f.token))]


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("logs", nargs="+", type=Path)
    print(json.dumps({str(p): summarize(p) for p in cli.parse_args().logs}, indent=2))
