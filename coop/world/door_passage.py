"""Morb_20 switch-to-door route. Run python -B qa/switch_guests.py --passage.

The check measures a continuous, player-driven crossing on the host. The
guest check in switch_guests independently verifies the switch readback.
"""
import math

from qa.projectile_heading import bearing, facing
from qa.switch_live import DIRECTIONS, active_switch, rows, verify_hit
from world.profiles import require


# Door 19 does not translate when it opens. The switch is east of the door,
# the entrance is to its south and the next chamber is to its north.
DOOR = (-19305.5, 3838.27, 12646.3)


class Approach:
    """Walk P2 to the centre, then continue past the frame without jumping."""
    def __init__(self):
        self.started = self.changed = None
        self.move = 1

    def __call__(self, tick, row, yaw):
        if self.started is None:
            self.started = tick
        # On the eastern edge of the approach an idle landing can push P2
        # off the ledge 30-35 ticks after impact. Start steering on descent.
        # The shot has already connected and no additional action is needed.
        if not row or not yaw or tick - self.started < 12:
            return 0, 0
        x, y, _ = row[4]
        if y >= DOOR[1]+6:
            return 0, 0
        # Cut across the approach before aiming into the chamber. A target
        # behind the door from the outset can steer straight into the jamb.
        # A diagonal approach can still be 1.5 units east when P2 reaches
        # the near jamb. Keep centering before walking into the chamber.
        through = y >= DOOR[1] or (y > DOOR[1]-2.5 and abs(x-DOOR[0]) < .8)
        target = DOOR[0], DOOR[1] + (6 if through else 0)
        aim = bearing((x, y), target)
        if aim is None:
            return 0, 0
        if self.changed is None:
            self.changed = tick
        elif tick-self.changed >= 12 and row[1] in DIRECTIONS:
            offset = (aim-facing(yaw)+180) % 360 - 180
            self.move = DIRECTIONS[(DIRECTIONS.index(row[1])+round(offset/45)) % 8]
            self.changed = tick
        return 0, self.move


def verify_passage(logs, result):
    """Reject alternate routes, stale input, teleports, retries and cutscene motion."""
    hit = verify_hit(result)
    world, = logs.glob("*.world.log")
    interaction, = logs.glob("*.interaction.log")
    movement, = logs.glob("*.movement.log")
    wire, accepted, frames = {}, {}, {}
    for r in rows(interaction):
        if r[0] != "LEVEL":
            continue
        t, local = map(int, r[1:3])
        require(r[3] == "Morb_20" and local not in wire, "Ambiguous visit")
        wire[local] = t
    activation = result["activations"][0]["tick"]
    require(wire.get(activation) == hit, "Unpaired activation")
    door_tick = wire[min(t for t in result["door_edges"] if t > activation)]
    require(hit < door_tick <= hit+4, "Door clock mismatch")
    for r in rows(movement):
        if r[0] != "MOVE1" or r[2] != "2" or r[4] != "Morb_20":
            continue
        t = wire.get(int(r[1]))
        if t is None or t < hit:
            continue
        require(t not in accepted, "Duplicate P2 input")
        accepted[t] = tuple(map(int, (r[3], r[5], r[6], r[7])))
    for r in rows(world):
        t = int(r[1])
        if t < hit or r[0] not in ("STATE", "KEYS", "WORLD", "LIFE", "SCENE", "OWNERS"):
            continue
        frame = frames.setdefault(t, {})
        require(r[0] not in frame, "Duplicate frame record")
        frame[r[0]] = r[2:]
    last = crossing = owner = None
    for t in range(hit, max(frames, default=hit)+1):
        f = frames.get(t, {})
        require(len(f) == 6 and t in accepted, f"Incomplete frame {t}")
        lease, requested, bound, applied = accepted[t]
        if owner is None:
            owner = lease
        require(owner and owner == lease == int(f["OWNERS"][1]) and
                not int(f["LIFE"][0]) & 2 and f["SCENE"] == ["0"] and
                f["STATE"][3] == "1", f"Interrupted P2 control at {t}")
        require(requested == applied == int(f["KEYS"][1]) and not applied & ~bound,
                f"Unconfirmed input at {t}")
        require(applied == 0 or applied in DIRECTIONS, f"Extra P2 action at {t}")
        published = f["WORLD"]
        require(int(published[1]) > 0 and active_switch(published), f"Switch missing at {t}")
        doors = [a.split(",") for a in published[4:] if a.startswith("19,")]
        require(len(doors) == 1 and doors[0][1:3] == ["porte", "OLD_porte"] and
                int(doors[0][3]) & 7 == 6 and math.dist(tuple(map(float,doors[0][6:9])), DOOR) < .15,
                f"Door identity changed at {t}")
        point = tuple(map(float, f["STATE"][4:7]))
        dx, dy, dz = (a-b for a,b in zip(point, DOOR))
        require(all(map(math.isfinite, point)), "Invalid coordinates")
        if last is None:
            require(dy < -3, "P2 not on the approach at activation")
        else:
            require(math.dist(point, last) <= .55, f"Position jump at {t}")
        if abs(dy) <= 1.75:
            require(t > door_tick and abs(dx) <= 2.75 and abs(dz) <= 1.5 and
                    applied in DIRECTIONS, f"Not walking through the door at {t}")
        if last is not None and last[1] < DOOR[1] <= point[1]:
            require(crossing is None, "Multiple doorway crossings")
            crossing = t
        if crossing and dy >= 4:
            return dict(hit=hit, door=door_tick, crossing=crossing, beyond=t, p2_lease=owner)
        last = point
    raise ValueError("P2 did not clear the doorway")


if __name__ == "__main__":
    import argparse
    from pathlib import Path
    from qa.switch_live import observe
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("logs", type=Path)
    directory = cli.parse_args().logs
    recording, = directory.glob("*.world.log")
    print(verify_passage(directory, observe(directory, recording, feedback=True)))
