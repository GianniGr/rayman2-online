"""Disposable offline verifier fixtures only. Never native gameplay evidence."""
import contextlib
import hashlib
import io
import json
import math
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

from net.campaign import Campaign
from net.progress import Progress
from net.test_progress import world_snapshot
from qa import direct_exit as direct
from qa.controls_live import Frame, IDLE
from qa.test_bonus_finish import application
from qa.test_chair_arrival import TRACE, point, xyz


EXIT = 512
FLOOR = (direct.PORTAL[0]+15, *direct.PORTAL[1:])
RECEIPTS = """SEAT10 125 CONTACT guest=2 owner=2 lease=2 socket=2 fixed=1 mask=14
SEAT10 126 COMMIT guest=2 owner=2 lease=2 socket=2 fixed=1 mask=14
SEAT10 127 RIDER guest=2 owner=2 lease=2 socket=2 fixed=1 mask=14
SEAT10 385 UNLINK guest=2 owner=2 lease=2 socket=2 fixed=1 mask=14
SEAT10 430 HANDBACK guest=2 owner=2 lease=2 socket=2 fixed=1 mask=14
"""


def save(folder):
    initial, final = folder/"initial", folder/"final"
    initial.mkdir()
    final.mkdir()
    game = Campaign(folder/"campaign.json", ["Seat_10", "Seat_11"], "Seat_10", dedicated=True)
    (initial/"campaign.json").write_bytes(game.snapshot)
    (initial/"campaign.json.recovery").write_bytes((folder/"campaign.json.recovery").read_bytes())
    raw = world_snapshot("Seat_11", EXIT, player=True, keys=(1173,))
    game.advance("Seat_11", (40, 1, 0), prepare=Progress.prepare_transfer(raw))
    (folder/"transition.txt").write_text(f"{EXIT} seat_11\n")
    (folder/"transition-entry.txt").write_text(f"{EXIT} 40 1 0\n")
    (folder/"exit-proof.txt").write_text(f"{EXIT} Seat_10 seat_11 0\n")
    (folder/"checkpoint-state.exit").write_bytes(raw)
    (final/"checkpoint-state.entry").write_bytes(raw)
    (final/"entry-update.log").write_text(application("Seat_11", raw))
    (final/"checkpoint.log").write_text("ENTRY Seat_11 PLAYER\n")


def native(folder, crash=False, fall=386):
    (folder/"1.trace.seat").write_text(RECEIPTS)
    (folder/"1.trace").write_text("""VISIT 1 Seat_10
EDGE 1 Seat_10 38 23 29 0 1 6
EDGE 3 Seat_10 38 23 29 0 6 4
AUTO 3 SCENE 38 1
EDGE 12 Seat_10 38 23 29 0 4 2
AUTO 12 END_SCENE 38 1
EDGE 126 Seat_10 1 0 0 1 4 14
EDGE 126 Seat_10 1 0 0 0 2 10
EDGE 127 Seat_10 1 0 0 0 10 11
EDGE 127 Seat_10 1 0 0 1 14 2
EDGE 160 Seat_10 19 13 18 0 1 4
EDGE 160 Seat_10 1 0 0 1 2 14
EDGE 160 Seat_10 1 0 0 0 11 10
EDGE 160 Seat_10 19 13 18 0 4 2
EDGE 160 Seat_10 1 0 0 0 10 26
EDGE 160 Seat_10 1 0 0 1 14 12
EDGE 161 Seat_10 20 13 19 0 1 2
EDGE 374 Seat_10 20 13 19 0 2 3
EDGE 375 Seat_10 19 13 18 0 2 3
EDGE 385 Seat_10 1 0 0 0 26 10
EDGE 385 Seat_10 1 0 0 1 12 14
EDGE 386 Seat_10 1 0 0 0 10 4
EDGE 386 Seat_10 1 0 0 1 14 5
EDGE 386 Seat_10 1 0 0 0 4 27
EDGE 394 Seat_10 1 0 0 0 27 3
EDGE 394 Seat_10 1 0 0 1 5 3
EDGE 410 Seat_10 42 27 33 0 1 3
EDGE 414 Seat_10 1 0 0 0 3 41
EDGE 414 Seat_10 1 0 0 1 3 1
EDGE 414 Seat_10 1 0 0 0 41 2
EDGE 414 Seat_10 1 0 0 1 1 4
EDGE 511 Seat_10 42 27 33 0 3 5
EDGE 512 Seat_10 42 27 33 0 5 2
BOUNDARY 512 EXIT seat_11 0
""")
    (folder/"1.trace.ai").write_text("""Seat_10 125 19 2 eCond_CollidePersoZDDNoWithPerso 1
Seat_10 125 19 2 eCond_Ou 1
Seat_10 125 19 2 eMetaAction_FrozenWait -1
Seat_10 126 20 1 eCond_IsCustomBitSet 1
Seat_10 410 42 1 eProc_SetActionReturn -1
Seat_10 410 42 1 eProc_ChangeMyComport -1
Seat_10 509 42 1 eFunc_DistanceToPerso -1
Seat_10 509 42 1 eCond_Lesser 0
Seat_10 511 42 1 eFunc_DistanceToPerso -1
Seat_10 511 42 1 eCond_Lesser 1
Seat_10 511 42 1 eProc_ChangeOneCustomBit -1
Seat_10 511 42 1 eCond_Equal 1
Seat_10 511 42 1 eProc_SetActionReturn -1
Seat_10 511 42 1 eProc_ChangeMyComport -1
Seat_10 512 42 1 eProc_ChangeMyComport -1
Seat_10 512 42 1 eProc_SetUsedExitIdentifier -1
Seat_10 512 42 1 eProc_SetHitPointsInit -1
Seat_10 512 42 1 eFunc_GetHitPoints -1
Seat_10 512 42 1 eCond_Equal 0
Seat_10 512 42 2 eCond_Equal 0
Seat_10 512 42 3 eCond_Equal 0
Seat_10 512 42 4 eCond_Equal 0
Seat_10 512 42 5 eCond_Equal 0
Seat_10 512 42 6 eCond_Equal 1
Seat_10 512 42 6 eProc_ChangeMap -1
Seat_10 512 42 7 eCond_Equal 0
""")
    if not crash:
        (folder/"2.trace").write_text(TRACE)
        return
    (folder/"1.trace.seat").write_text(RECEIPTS.split("SEAT10 385")[0]+
        "SEAT10 386 CANCEL guest=2 owner=2 lease=2 socket=2 fixed=1 mask=14\n")
    trace = folder/"1.trace"
    trace.write_text(trace.read_text().split("EDGE 374")[0]+f"""EDGE 385 Seat_10 20 13 19 0 2 3
EDGE 385 Seat_10 19 13 18 0 2 5
EDGE {fall} Seat_10 1 0 0 0 26 15
EDGE {fall} Seat_10 1 0 0 1 12 14
EDGE {fall} Seat_10 1 0 0 1 14 2
EDGE {fall} Seat_10 1 0 0 0 15 22
EDGE {fall} Seat_10 1 0 0 1 2 1
""")
    ai = folder/"1.trace.ai"
    loop = [f"Seat_10 {t} 19 2 eCond_CollideWithNothing 1\n" +
            (f"Seat_10 {t} 20 4 eProc_RotatePersoAroundY -1\n" if t >= 161 else "")
            for t in range(160, 385)]
    ai.write_text(ai.read_text().split("Seat_10 410")[0]+"".join(loop)+"""Seat_10 385 19 2 eCond_CollideWithNothing 0
Seat_10 385 19 2 eProc_SetColliderType -1
Seat_10 385 19 0 COLLIDER_TYPE 52
Seat_10 385 19 2 eProc_HierFreeFather -1
Seat_10 385 19 2 eProc_ChangeComport -1
Seat_10 385 19 2 eProc_ChangeMyComport -1
""")


def interpolate(a, b, fraction):
    return tuple(x+(y-x)*fraction for x, y in zip(a, b))


def position(t):
    if t < 57:
        return direct.SPAWN
    return interpolate(direct.SPAWN, direct.CHAIR, min(t-57, 68)/68)


def source_position(t):
    if t < 126:
        ray = direct.SPAWN
    else:
        ray = interpolate(direct.CHAIR, FLOOR, min(254, max(0, t-160))/254)
    if t < 430:
        return [ray, position(t), direct.SPAWN, direct.SPAWN]
    return [ray, (FLOOR[0]-.146*max(0, t-442), *FLOOR[1:]), FLOOR, FLOOR]


def capture(folder, *, blocked=False, crash=False, steering=False, guest=False, shared=False, returned=False,
            stuck=False, fall=386):
    """One-frame transport lag. Reuse the independent reduced chair fixture."""
    steering |= guest
    shared |= guest and crash
    wipe = 400+direct.WIPE_FRAMES-1
    if blocked:
        # A previous pilot stopped at the base. One extra engine step on
        # shutdown must not be joined to the peers' last common tick.
        (folder/"failure.txt").write_text("Expected two launches")
        (folder/"1.trace").write_text("VISIT 1 Seat_10\nEDGE 1 Seat_10 38 23 29 0 1 6\n")
    elif crash:
        native(folder, crash=True, fall=fall)
        if shared:
            (folder/"final").mkdir()
            (folder/"final/wipe.txt").write_text(f"{wipe}\n")
            path = folder/"1.trace.seat"
            path.write_text(path.read_text().replace("386 CANCEL", "400 CANCEL"))
            path = folder/"1.trace"
            path.write_text(path.read_text()+f"BOUNDARY {wipe} WIPE Seat_10 0\n")
    else:
        if not returned:
            save(folder)
        native(folder)
        if returned:
            (folder/"2.trace").unlink()
            path = folder/"1.trace"
            path.write_text(path.read_text().split("EDGE 511")[0])
            path = folder/"1.trace.ai"
            path.write_text(path.read_text().split("Seat_10 509")[0])
        if steering:
            ai = folder/"1.trace.ai"
            loop = "".join(f"Seat_10 {t} 20 4 eProc_RotatePersoAroundY -1\n" for t in range(161, 374))
            ai.write_text(ai.read_text().replace("Seat_10 410 42 1 eProc_SetActionReturn", loop+
                                                 "Seat_10 410 42 1 eProc_SetActionReturn"))
    (folder/direct.MARKER).touch()
    start = dict(mode="diagnostic-start", level="Seat_10", base=0, limit=direct.LIMIT, players=4,
                 seat=2, host_sha256="b"*64, watch=direct.WATCH, sna=direct.PROFILE.digest)
    if steering:
        start["chair_pilot"] = direct.GUEST_PILOT if guest else direct.PILOT
        if guest:
            start["watch"] = direct.GUEST_WATCH
    (folder/"start.json").write_text(json.dumps(start))
    logs = {}

    def add(name, line):
        logs.setdefault(name, []).append(line)

    for seat in range(1, 5):
        for mode in ("TIMED", "HEADING"):
            add("inputs.jsonl", json.dumps([seat, 1, mode]))
    held, previous = IDLE, None
    pilot = direct.Pilot(guest=guest)
    pad = {}
    roll = 0
    dx = [0]*4
    stop = 200 if blocked else wipe if shared else 400 if crash else 480 if returned else EXIT+1099
    for t in range(1, stop+1):
        first = t <= EXIT
        raw = held
        staged = guest and 127 <= t < (400 if crash else 430)
        if staged:
            held = IDLE
        level, n, prefix = ("Seat_10", t, "1.") if first else ("Seat_11", t-EXIT, "2.")
        add(prefix+"interaction.log", f"LEVEL {t} {n} {level}")
        if n % 60 == 0 and not (shared and t >= 400):
            add(prefix+"life.log", f"LIFE {n} 0 0 15 15 0")
        scene = int(3 <= t < 12)
        if blocked:
            pos = [direct.SPAWN, position(t), direct.SPAWN, direct.SPAWN]
            world = "12 12 1 0 19,new_chaise_russ,YLT_SiegeRusse,110,0,0,-46.143,-8.6827,168.779"
            add("host.world.log", f"PLATFORM {t} 1 19,-989,-32752,0,32752,-989,0,R0")
            add("1.trace.ai", f"Seat_10 {t} 19 2 eCond_CollidePersoZDDNoWithPerso 0")
            add("1.trace.ai", f"Seat_10 {t} 19 2 eCond_Ou 0")
            add("1.trace.ai", f"Seat_10 {t} 20 1 eCond_IsCustomBitSet 0")
        elif first:
            pos = source_position(min(t, 385) if crash else t)
            if crash and t >= 160:
                # Head toward the first obstacle regardless of the fake bank.
                pos[0] = interpolate(direct.CHAIR, (-145, 34, 184), min(225, t-160)/225)
            if t <= 385 or crash:
                center = xyz(pos[0] if t >= 126 else direct.CHAIR).replace(" ", ",")
                world = (f"12 12 2 0 19,new_chaise_russ,YLT_SiegeRusse,110,0,0,{center} "
                         f"20,new_chaise_russ,BNT_SupportDuSi,110,0,0,{center}")
                platform = f"19,-989,-32752,0,32752,-989,0,R{int(126<=t<385)}"
                if steering and (not crash or guest) and 161 <= t < 385:
                    key = raw[int(guest)]
                    axis = 100*((key == 8)-(key == 4))
                    if guest and (axis or pad) and (crash or t <= 374):
                        pad[t] = f"Seat_10 {t} 20 0 CHAIR_DRIVER 2\nSeat_10 {t} 20 0 CHAIR_AXIS {axis}\n"
                    if not stuck:
                        roll += axis*.01*math.radians(160/60)
                    x, z = (round(32767*v) for v in (math.cos(roll), math.sin(roll)))
                    platform = f"19,{x},0,{z},0,32767,0,R1"
                add("host.world.log", f"PLATFORM {t} 1 {platform}")
            else:
                world = "12 12 1 0 42,Gen_STH,STH_teleport,46,0,0,171.276,-418.972,-211.201"
        else:
            pos = []
            for i, mask in enumerate(held):
                dx[i] += {0: 0, 1: .08, 2: -.08}[mask]
                x, y, z = point(n, i, False, 549)
                pos.append((x+dx[i], y, z))
            center = xyz(pos[0]).replace(" ", ",")
            world = (f"12 12 3 0 51,new_chaise_russ,YLT_SiegeRusse,46,0,0,{center} "
                     f"50,new_chaise_russ,BNT_SupportDuSi,46,0,0,{center} "
                     "44,Gen_VIM,VIM_Cine_fin_se,46,3,3,179,-417,-210")
            if n < 184:
                add("host.world.log", f"PLATFORM {t} 1 51,32767,0,0,0,32767,0,R{int(n>1)}")
        frame = Frame(t, pos, held, IDLE)
        if steering:
            pilot.platform = platform if first and t >= direct.hub.SETTLE and (t <= 385 or crash) else None
        if crash and t == fall:
            add("1.life.log", f"DEATH_VIEW {fall} 1 22 0")
        dead = crash and t >= 400
        if dead:
            if t == 400:
                add("1.life.log", "DEATH 399 15" if shared else "DEATH 399 1")
                add("1.life.log", "LIFE 400 15 0 0 0 4" if shared else "LIFE 400 1 10 14 14 1")
            world = ("0 0 " if shared else "0 12 ")+world.split(" ", 2)[2]
        if blocked:
            cmd = (0, 9, 0, 0) if 56 <= t < 125 else IDLE
        else:
            cmd = pilot.step(level.lower(), frame, not scene and not dead, IDLE)
        digest = hashlib.sha256(f"WORLD {t} {world}".encode()).hexdigest()
        row = dict(tick=t, level=level.lower(), scene=scene, gate=0, xyz=pos, held=held, yaw=IDLE,
                   pose=IDLE, hp=[12]*4, credit=[0, 0, -1], flags=[0]*7, cells=[0]*45,
                    world_sha256=[digest]*4, sent=cmd)
        if dead:
            row["hp"][0] = 0
            if shared:
                row["hp"] = [0]*4
        if steering:
            row["chair"] = pilot.platform
        add("frames.jsonl", json.dumps(row))
        samples = []
        for seat, mask in enumerate(held, 1):
            signed = guest and seat == 2 and 127 <= t < (400 if crash else 443)
            samples.extend([seat, t] if mask or signed and not staged else [0, 0])
            if mask or signed:
                wire = raw[seat-1]
                add("inputs.jsonl", json.dumps([seat, t-1, f"INPUTT {t} {wire} {t-1} 16385"]))
                add("relay.input.log", f"RECV 1 {seat} {seat} {t} {wire} {t-1} {t-1} OK")
                add("relay.input.log", f"COMMIT 2 {seat} {seat} {t} {wire} {t-1} {seat} OK")
                add("native.input.log", f"POLL 3 {seat} {t} {seat} {wire} 0 OK 0")
            if mask:
                add(prefix+"heading.log", f"HEADING1 {n} {seat} {seat} {level} {mask} {seat} {t} 16385 0 1")
            if seat != 1 and not (shared and t > 400):
                old = pos if n == 1 or t == 430 or (not first and n == 549) else previous
                add(prefix+"movement.log", f"MOVE1 {n} {seat} {seat} {level} {mask} 29439 {mask} "
                    f"767 1 0 {xyz(old[seat-1])}")
        add("native.input.log", f"FRAME 4 {t}")
        parts = dict(STATE=f"{xyz(pos[0])} 1 {xyz(pos[1])}", MAXHP="30 30", OWNERS="1 2 3 4",
                     EXTRA=f"12 {xyz(pos[2])} {row['hp'][2]} 30 {xyz(pos[3])} {row['hp'][3]} 30",
                     LIFE=("15 0 0 0 0" if shared else "1 10 0 0 0") if dead else "0 0 0 0 0",
                     KEYS=xyz(held+IDLE+IDLE), SAMPLES=xyz(samples), SCENE=scene, EGATE=0,
                     FLAGS=xyz(row["flags"]), CELLS=xyz(row["cells"]), CREDIT="0 0 -1", WORLD=world)
        for kind, value in parts.items():
            add("host.world.log", f"{kind} {t} {value}")
        if pilot.stop:
            break
        held, previous = cmd, pos
    if blocked:
        add("1.trace.ai", "Seat_10 201 19 2 eCond_CollidePersoZDDNoWithPerso 1")
        add("1.movement.log", f"MOVE1 201 2 2 Seat_10 0 29439 0 767 1 0 {xyz(direct.CHAIR)}")
    for name, lines in logs.items():
        (folder/name).write_text("\n".join(lines)+"\n")
    if guest:
        ai = folder/"1.trace.ai"
        lines = []
        for line in ai.read_text().splitlines(keepends=True):
            t = int(line.split()[1])
            if "RotatePersoAroundY" in line:
                lines.append(pad.pop(t, ""))
            if t == 410 and 374 in pad:
                lines.extend([pad.pop(374), "Seat_10 374 20 1 eProc_ChangeOneCustomBit -1\n",
                              "Seat_10 375 19 1 eCond_IsCustomBitSet 1\n",
                              "Seat_10 385 19 1 eProc_HierFreeFather -1\n"])
            lines.append(line)
        if crash:
            lines.append(f"""Seat_10 {fall} 1 1 eCond_HitByCollider 1
Seat_10 {fall} 1 1 eProc_ChangeMyComportAndMyReflex -1
Seat_10 {fall} 1 1 eCond_HitByCollider 1
Seat_10 {fall} 1 1 eProc_ChangeMyComportReflex -1
Seat_10 {fall} 1 1 eProc_ChangeMyComportAndMyReflex -1
""")
            lines.append("Seat_10 400 1 1 eProc_PlayerIsDead -1\n")
        ai.write_text("".join(lines))


class DirectExit(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        temp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(temp.cleanup)
        cls.folder = Path(temp.name)
        with contextlib.redirect_stdout(io.StringIO()):
            capture(cls.folder)

    def audit(self):
        with contextlib.redirect_stdout(io.StringIO()):
            return direct.audit(self.folder)

    def reject(self, name, old, new, test):
        path = self.folder/name
        original = path.read_text()
        self.assertIn(old, original)
        try:
            path.write_text(original.replace(old, new, 1))
            with self.assertRaises((ValueError, RuntimeError)):
                test()
        finally:
            path.write_text(original)

    def test_explicit_diagnostic_only(self):
        self.assertTrue(direct.parse_args(["--record"]).record)
        self.assertFalse(direct.parse_args(["--record"]).guest_steering)
        self.assertTrue(direct.parse_args(["--record", "--guest-steering"]).guest_steering)
        self.assertFalse(direct.parse_args(["--audit", "old"]).record)
        for args in ([], ["--record", "--audit", "old"], ["--record", "--level", "Seat_11"],
                     ["--audit", "old", "--guest-steering"],
                     ["--record", "--checkpoint", "saved"], ["--record", "--synthetic"],
                     ["--record", "--force-exit"], ["--r"]):
            with contextlib.redirect_stderr(io.StringIO()), self.assertRaises(SystemExit):
                direct.parse_args(args)

    def test_blocked_opening_is_not_contact(self):
        pilot = direct.Pilot()
        for t in range(1, 1100):
            frame = Frame(t, [direct.SPAWN]*4, IDLE, IDLE)
            mask = pilot.step("seat_10", frame, t > 50, IDLE)
            if t < 50+direct.hub.SETTLE:
                self.assertEqual(mask, IDLE)
            self.assertFalse(mask[0] or mask[2] or mask[3])
            if pilot.stop:
                break
        self.assertEqual(pilot.stop, "approach_stalled")
        self.assertIsNone(pilot.contact)

    def test_inset_walk_with_lag_and_one_vertical_jump(self):
        # Approximate delayed compass motion, not evidence of a native ride.
        for lag in (1, 3, 5):
            pilot = direct.Pilot()
            pos, velocity = list(direct.SPAWN), [0, 0]
            pipeline = [0]*lag
            presses, previous, air = [], 0, 0
            for t in range(1, 600):
                mask = pipeline.pop(0)
                if mask & direct.JUMP and not previous & direct.JUMP:
                    presses.append(t)
                    self.assertLess(math.dist(pos, direct.CHAIR), .35)
                    air = 1
                if air:
                    pos[2] = 168.66+4.9*math.sin(air*math.pi/68)
                    air = (air+1) % 69
                previous = mask
                axes = (bool(mask & 4)-bool(mask & 8), bool(mask & 2)-bool(mask & 1))
                for i, axis in enumerate(axes):
                    velocity[i] = .73*velocity[i]+.27*.155*axis/(math.hypot(*axes) or 1)
                    pos[i] += velocity[i]
                if pos[0] < -34.42:
                    self.assertLess(pos[1], 7.91+(pos[0]+34.42)*12.64/12.35-1)
                self.assertGreater(pos[0], -46.75)
                self.assertGreater(math.dist(pos[:2], (-37.336, -8.824)), 5)
                frame = Frame(t, [direct.SPAWN, pos[:], direct.SPAWN, direct.SPAWN],
                              (0, mask, 0, 0), IDLE)
                cmd = pilot.step("seat_10", frame, True, (0, (81 if air else 3) << 16, 0, 0))
                self.assertEqual(cmd, (0, cmd[1], 0, 0))
                if air:
                    self.assertFalse(cmd[1] & 15)
                pipeline.append(cmd[1])
                if pilot.stop:
                    break
            self.assertEqual(presses, [pilot.jump])
            self.assertGreater(t-pilot.jump, 145)
            self.assertEqual(pilot.stop, "boarding_blocked")
            self.assertIsNone(pilot.contact)

    def test_missing_jump_echo_is_not_a_boarding_rejection(self):
        pilot = direct.Pilot()
        for t in range(1, 250):
            pos = (*direct.WALK[0], 168.66) if t <= 60 else (
                (*direct.WALK[1], 168.66) if t <= 70 else direct.CHAIR)
            pilot.step("seat_10", Frame(t, [direct.SPAWN, pos, direct.SPAWN, direct.SPAWN],
                                        IDLE, IDLE), True, IDLE)
            if pilot.stop:
                break
        self.assertEqual(pilot.stop, "jump_unapplied")
        self.assertIsNone(pilot.jump)

    def test_pilot_waits_past_approach_timeout_for_all_staged_guests(self):
        pilot = direct.Pilot()
        for t in range(1, 1200):
            if t < 127:
                pos = source_position(t)
            elif t < 1150:
                pos = [FLOOR, direct.CHAIR, direct.SPAWN, direct.SPAWN]
            elif t < 1170:
                pos = [FLOOR, FLOOR, FLOOR, direct.SPAWN]
            else:
                pos = [FLOOR]*4
            cmd = pilot.step(direct.SOURCE, Frame(t, pos, IDLE, IDLE), True, IDLE)
            if 126 <= t < 1182:
                self.assertEqual(cmd, IDLE)
            if t >= 1182:
                self.assertEqual(cmd, (0, direct.steer(FLOOR, direct.PORTAL), 0, 0))
        self.assertEqual((pilot.departed, pilot.handback), (126, 1170))
        self.assertIsNone(pilot.stop)

    def test_fixed_rider_banks_from_live_axes_not_elapsed_time(self):
        pilot = direct.Pilot()
        pilot.started, pilot.departed = 50, 126
        # R20 post-step #19 axes at 1978: near upright on an uphill rail.
        pose = "19,-1807,-32701,1022,29056,-2074,-15004,R1"
        self.assertAlmostEqual(direct.bank(pose), 2.01, places=2)
        frame = Frame(2000, [(-145.106, 34.475, 184.465), direct.CHAIR, direct.SPAWN, direct.SPAWN],
                      IDLE, IDLE)
        for axes, expected in ((None, IDLE), (pose[:-1]+"0", IDLE), (pose, (4, 0, 0, 0)),
                               ("19,0,0,-32767,0,32767,0,R1", IDLE),
                               ("19,-32767,0,0,0,32767,0,R1", (8, 0, 0, 0))):
            pilot.platform = axes
            self.assertEqual(pilot.step(direct.SOURCE, frame, True, IDLE), expected)
        self.assertEqual(pilot.step(direct.SOURCE, frame, False, IDLE), IDLE)
        for bad in (pose[:-1]+"2", "19,0,0,0,0,32767,0,R1", "19,32767,0,0,32767,0,0,R1"):
            with self.assertRaises(ValueError):
                direct.bank(bad)

    def test_mounted_arrival_waits_for_refresh_and_settle_then_extends_p1_turn(self):
        for v2, pulse in ((False, 18), (True, 30)):
            pilot = direct.Pilot(guest=True, arrival_v2=v2)
            pilot.started, pilot.departed = 50, 126
            pilot.platform = "19,-6753,31633,5238,-32059,-6748,-580,R1"
            rider = Frame(6193, (direct.PORTAL, direct.CHAIR, direct.SPAWN, direct.SPAWN), IDLE, IDLE)
            self.assertEqual(pilot.step(direct.SOURCE, rider, True, IDLE), IDLE)
            self.assertEqual(pilot.rider_contact, 6193)
            self.assertIsNone(pilot.handback)
            floor = direct.chair.LANDING
            for n in range(1, 549+direct.hub.SETTLE+1):
                points = (floor,)*3+(direct.SPAWN if n < 549 else floor,)
                f = Frame(6194+n, points, IDLE, IDLE)
                self.assertEqual(pilot.step(direct.TARGET, f, True, IDLE), IDLE)
            self.assertEqual(pilot.destination.release, 6743)
            self.assertEqual(pilot.destination.primary_pulse, pulse)
            self.assertEqual(pilot.step(direct.TARGET, f._replace(tick=f.tick+1), True, IDLE), (1, 0, 0, 0))

    def test_mounted_prefix_cannot_certify_walking_exit(self):
        trace = self.folder/"1.trace"
        clock = {t: t for t in range(1, EXIT+1)}
        prefix = RECEIPTS.split("SEAT10 385")[0]
        self.reject("1.trace.seat", RECEIPTS, prefix, self.audit)

        def proof():
            trip = direct.seat_receipts(trace, clock, steering=True, mounted_end=EXIT)
            direct.departure_path(trace, clock, trip)

        self.reject("1.trace.seat", RECEIPTS, prefix, proof)
        self.reject("1.trace.seat", RECEIPTS, prefix.replace("127 RIDER", "128 RIDER"), proof)

    def test_mounted_hit_needs_whole_same_step_return_and_exact_hp_loss(self):
        prefix = [(1, 4, 14), (0, 2, 10), (0, 10, 11), (1, 14, 2),
                  (1, 2, 14), (0, 11, 10), (0, 10, 26), (1, 14, 12)]
        hero = [(1547, e) for e in prefix[:4]]+[(1657, e) for e in prefix[4:]]
        controllers = [(19, 1, 4, 4, 1657), (19, 4, 2, 6, 1657), (20, 1, 2, 8, 1657)]
        hurt = [(3938, e) for e in ((0, 26, 15), (1, 12, 14), (0, 15, 26), (1, 14, 12))]
        for bad in (hurt[:2], hurt[:-1]+[(3939, hurt[-1][1])], hurt[::-1], hurt+hurt):
            with self.assertRaises(ValueError):
                direct.mounted_edges(hero+bad, controllers, prefix, 6198)
        hits = direct.mounted_edges(hero+hurt, controllers, prefix, 6198)
        self.assertEqual(hits, [3938])
        trip = dict(mounted_exit=6198, steering=True, hits=hits,
                    ticks=dict(CONTACT=1546, COMMIT=1547, RIDER=1548))
        frames = {t: Frame(t, (direct.CHAIR,)*4, IDLE, IDLE) for t in (1547, 3937, 3938, 3939)}
        center = ",".join(map(str, direct.CHAIR))
        parts = dict(SCENE=["0"], EGATE=["0"], PLATFORM=["1", "19,32767,0,0,0,32767,0,R1"],
                     WORLD=["12", "12", "2", "0", f"19,new_chaise_russ,YLT_SiegeRusse,110,0,0,{center}",
                            f"20,new_chaise_russ,BNT_SupportDuSi,110,0,0,{center}"])
        before = (12,)*4+(30,)*4
        after = (9, *before[1:])
        hp = {3937: before, 3938: after, 3939: after}
        direct.departure_frame(3938, parts, frames, hp, trip)
        direct.departure_frame(3939, parts, frames, hp, trip)
        for bad in (before, (0, *before[1:]), (9, 9, *before[2:]), (*after[:-1], 29)):
            with self.assertRaises(ValueError):
                direct.departure_frame(3938, parts, frames, {3937: before, 3938: bad}, trip)
        with self.assertRaises(ValueError):
            direct.departure_frame(3939, parts, frames, {3938: after, 3939: before}, trip)

    def test_feedback_with_delayed_controls_and_no_guest_motion(self):
        # A reduced roll model, not native evidence. Go past the first
        # overhang and its opposite-side successor with different lags.
        for lag in (1, 4):
            pilot = direct.Pilot()
            pilot.started, pilot.departed = 50, 126
            pending = [0]*lag
            angle = support = 0
            start = (-92, 6, 178)
            t = 150
            for dest in ((-149, 35, 186), (-174, 35, 199), (-210, -4, 233), (-209, -59, 199)):
                for step in range(1, 151):
                    t += 1
                    key = pending.pop(0)
                    support += ((key == 8)-(key == 4))*160/60
                    angle += .1*(support-angle)
                    x = round(32767*math.cos(math.radians(angle)))
                    z = round(32767*math.sin(math.radians(angle)))
                    pilot.platform = f"19,{x},0,{z},0,32767,0,R1"
                    pos = [interpolate(start, dest, step/150), direct.CHAIR, direct.SPAWN, direct.SPAWN]
                    cmd = pilot.step(direct.SOURCE, Frame(t, pos, (key, 0, 0, 0), IDLE), True, IDLE)
                    self.assertIn(cmd, (IDLE, (4, 0, 0, 0), (8, 0, 0, 0)))
                    pending.append(cmd[0])
                start = dest
            self.assertEqual(len(pilot.banks), 4)
            self.assertLess(pilot.banks[0][1], -50)
            self.assertGreater(pilot.banks[3][1], 40)

    def test_crash_is_negative_even_with_timed_p1_controls(self):
        for steering in (False, True):
            with tempfile.TemporaryDirectory() as tmp:
                folder = Path(tmp)
                capture(folder, crash=True, steering=steering)
                (folder/"summary.json").write_text('{"complete":true}')
                with self.assertRaises(direct.NoDeparture) as caught:
                    direct.audit(folder)
                report = caught.exception.report
                self.assertFalse(report["complete"])
                self.assertEqual(report["stage"], "chair_19_crash")
                self.assertEqual((report["impact"], report["death_view"], report["death"]), (385, 386, 400))
                self.assertEqual(report["receipts"]["roll_loop"], [161, 384])
                self.assertEqual(report["bank_range"], [0, 0])
                self.assertEqual(report["p1_inputs"] > 0, steering)
                if not steering:
                    continue
                for name, old, new in (
                    ("1.trace", "0 26 15", "0 26 10"),
                    ("1.trace.ai", "COLLIDER_TYPE 52", "COLLIDER_TYPE 51"),
                    ("1.trace.ai", "370 20 4", "369 20 4"),
                    ("1.life.log", "DEATH 399 1", "DEATH 399 2"),
                    ("1.life.log", "LIFE 400 1", "LIFE 400 0"),
                    ("host.world.log", "LIFE 400 1", "LIFE 400 0"),
                    ("host.world.log", "32752,-989,0,R1", "32752,-989,0,R2"),
                    ("frames.jsonl", '"chair": "19,', '"chair": "20,'),
                    ("native.input.log", "POLL 3 1 ", "POLL 3 3 "),
                    ("start.json", direct.PILOT, "unknown"),
                ):
                    path = folder/name
                    original = path.read_text()
                    self.assertIn(old, original)
                    path.write_text(original.replace(old, new, 1))
                    with self.subTest(name=name), self.assertRaises((ValueError, RuntimeError)) as error:
                        direct.audit(folder)
                    self.assertNotIsInstance(error.exception, direct.NoDeparture)
                    path.write_text(original)

    def test_roll_proof_through_native_exit_fixture(self):
        # Compress the obstacles onto the reduced fixture's straight rail.
        gates = tuple((source_position(t)[0], angle) for t, angle in
                      ((193, -60), (216, -60), (260, 30), (295, 65)))
        with tempfile.TemporaryDirectory() as tmp, patch.object(direct, "BANKS", gates):
            folder = Path(tmp)
            with contextlib.redirect_stdout(io.StringIO()):
                capture(folder, steering=True)
                proof = direct.audit(folder)
            controls = proof["boarding"]["controls"]
            self.assertEqual((controls["seat"], proof["exit"]["seat"]), (1, 2))
            self.assertGreater(min(controls["left"], controls["right"]), 12)
            path = folder/"1.trace.ai"
            path.write_text(path.read_text().replace("200 20 4 eProc_RotatePersoAroundY", "200 20 4 eProc_Wait"))
            with self.assertRaisesRegex(ValueError, "roll loop"):
                direct.audit(folder)

    def guest_capture(self, **options):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.folder = Path(tmp.name)
        if not options.get("crash"):
            gates = tuple((source_position(t)[0], angle) for t, angle in
                          ((193, -60), (216, -60), (260, 30), (295, 65)))
            course = patch.object(direct, "BANKS", gates)
            course.start()
            self.addCleanup(course.stop)
        with contextlib.redirect_stdout(io.StringIO()):
            capture(self.folder, guest=True, **options)

    def failed_trip(self):
        with self.assertRaises(direct.NoDeparture) as caught:
            self.audit()
        self.assertFalse(caught.exception.report["complete"])
        return caught.exception.report

    def test_guest_signed_effect_and_return_to_independent_control(self):
        self.guest_capture()
        proof = self.audit()
        controls = proof["boarding"]["controls"]
        self.assertEqual((controls["seat"], controls["fixed"]), (2, 1))
        self.assertLess(controls["moving"], controls["neutral"][0])
        self.assertLess(controls["neutral"][0], controls["claim"])
        self.assertLess(controls["release"], proof["boarding"]["support_end"])
        self.assertLess(controls["effects"]["left"]["degrees"], -6)
        self.assertGreater(controls["effects"]["right"]["degrees"], 6)
        self.assertEqual(proof["exit"]["grounded"], {2: 430, 3: 430, 4: 430})
        self.assertGreater(proof["exit"]["exit_movement"]["ticks"][0], 430)
        self.assertEqual([m["seat"] for m in proof["moves"]], [1, 1, 2, 3, 4])
        self.assertTrue(proof["complete"])

    def test_guest_handback_without_exit_is_evidence_only(self):
        self.guest_capture(returned=True)
        report = self.failed_trip()
        self.assertEqual(report["stage"], "chair_19_handback")
        self.assertEqual(report["movement"]["guest_leases"], {2: 2, 3: 3, 4: 4})
        self.assertEqual(report["receipts"]["landing"], 414)
        for name, old, new in (
            ("1.trace.ai", "385 19 1 eProc_HierFreeFather", "385 19 1 eProc_Wait"),
            ("1.trace.ai", "375 19 1 eCond_IsCustomBitSet 1", "375 19 1 eCond_IsCustomBitSet 0"),
            ("1.trace.ai", "374 20 0 CHAIR_AXIS 0", "374 20 0 CHAIR_AXIS 30"),
            ("1.trace.ai", "410 42 1 eProc_SetActionReturn", "410 42 1 eProc_SetMainActor"),
            ("1.trace.seat", "430 HANDBACK", "429 HANDBACK"),
            ("1.movement.log", "MOVE1 432 3 3", "MOVE1 432 3 6"),
            ("1.movement.log", "MOVE1 185 2 2 Seat_10 0 29439 0", "MOVE1 185 2 2 Seat_10 4 29439 4"),
            ("host.world.log", "SAMPLES 185 0 0 0 0", "SAMPLES 185 0 0 2 185"),
            ("host.world.log", "SAMPLES 432 0 0 2 432", "SAMPLES 432 0 0 0 0"),
            ("host.world.log", "MAXHP 430 30 30", "MAXHP 430 30 20"),
            ("start.json", direct.GUEST_PILOT, direct.PILOT),
        ):
            with self.subTest(name=name, old=old):
                self.reject(name, old, new, self.failed_trip)

    def test_delegation_requires_real_poll_driver_and_signed_bank(self):
        self.guest_capture(returned=True)
        for name, old, new in (
            ("inputs.jsonl", '[2, 162, "INPUTT 163 0 162 16385"]\n', ""),
            ("native.input.log", "POLL 3 2 163 2 0 0", "POLL 3 2 163 2 0 1"),
            ("native.input.log", "POLL 3 2 175 2 4", "POLL 3 2 175 3 4"),
            ("native.input.log", "POLL 3 2 175 2 4 0 OK 0\n", ""),
            ("native.input.log", "POLL 3 2 175", "POLL 3 1 175 1 4 0 OK 0\nPOLL 3 2 175"),
            ("relay.input.log", "COMMIT 2 2 2 175", "COMMIT 4 2 2 175"),
            ("relay.input.log", "RECV 1 2 2 175 4", "RECV 1 2 2 175 8"),
            ("1.trace.ai", "175 20 0 CHAIR_DRIVER 2", "175 20 0 CHAIR_DRIVER 3"),
            ("1.trace.ai", "175 20 0 CHAIR_DRIVER 2", "175 20 0 CHAIR_DRIVER 0"),
            ("1.trace.ai", "175 20 0 CHAIR_AXIS", "175 19 0 CHAIR_AXIS"),
            ("1.trace.ai", "184 20 0 CHAIR_AXIS -100", "184 20 0 CHAIR_AXIS 100"),
            ("1.trace.ai", "Seat_10 200 20 0 CHAIR_DRIVER 2\n", ""),
            ("1.trace.ai", "Seat_10 200 20 0 CHAIR_AXIS 0\n", ""),
        ):
            with self.subTest(name=name, old=old):
                self.reject(name, old, new, self.failed_trip)

    def test_isolated_pad_requires_new_neutral_after_lost_poll(self):
        self.guest_capture(returned=True)
        ai, native = self.folder/"1.trace.ai", self.folder/"native.input.log"
        ai.write_text(ai.read_text().replace("200 20 0 CHAIR_DRIVER 2", "200 20 0 CHAIR_DRIVER 0"))
        native.write_text(native.read_text().replace("200 2 0 0 OK 0", "0 0 0 1 OPEN 13"))
        controls = self.failed_trip()["receipts"]["controls"]
        self.assertEqual(controls["neutral"], [163, 201])
        ai.write_text(ai.read_text().replace("213 20 0 CHAIR_DRIVER 2", "213 20 0 CHAIR_DRIVER 0"))
        native.write_text(native.read_text().replace("213 2 0 0 OK 0", "0 0 0 1 OPEN 13"))
        with self.assertRaisesRegex(ValueError, "without fresh neutral"):
            self.audit()

    def test_guest_holds_for_motion_and_neutral_even_if_already_near_gate(self):
        pilot = direct.Pilot(guest=True)
        pilot.started, pilot.departed = 50, 126
        pilot.platform = "19,32767,0,0,0,32767,0,R1"
        pos = [(-145, 34, 184), direct.CHAIR, direct.SPAWN, direct.SPAWN]
        for t in range(500, 513):
            cmd = pilot.step(direct.SOURCE, Frame(t, pos, IDLE, IDLE), True, IDLE)
            self.assertEqual(cmd, IDLE if t < 512 else (0, 4, 0, 0))
        pilot.platform = pilot.platform[:-1]+"0"
        self.assertEqual(pilot.step(direct.SOURCE, Frame(513, pos, IDLE, IDLE), True, IDLE), IDLE)

    def test_guest_driver_axis_and_roll_loop_without_effect_are_insufficient(self):
        self.guest_capture(crash=True, stuck=True)
        with self.assertRaisesRegex(ValueError, "signed guest steering effect"):
            self.audit()

    def test_guest_same_traversal_fall_binds_damage_edges_reaction_and_view(self):
        self.guest_capture(crash=True, fall=385)
        report = self.failed_trip()
        self.assertEqual(report["stage"], "chair_19_crash")
        self.assertEqual((report["impact"], report["death_view"], report["death"]), (385, 385, 400))
        chair = "EDGE 385 Seat_10 19 13 18 0 2 5\n"
        ray = "EDGE 385 Seat_10 1 0 0 0 26 15\n"
        damage = "Seat_10 385 19 2 eProc_ChangeMyComport -1\n"
        hit = "Seat_10 385 1 1 eCond_HitByCollider 1\n"
        for name, old, new in (
            ("1.trace", chair+ray, ray+chair),
            ("1.trace", "EDGE 385 Seat_10 1 0 0 1 2 1", "EDGE 386 Seat_10 1 0 0 1 2 1"),
            ("1.trace.ai", damage+hit, hit+damage),
            ("1.trace.ai", "385 19 2 eProc_SetColliderType", "385 19 2 eProc_Wait"),
            ("1.trace.ai", hit, hit.replace("Collider 1", "Collider 0")),
            ("1.trace.ai", "385 1 1 eProc_ChangeMyComportReflex", "386 1 1 eProc_ChangeMyComportReflex"),
            ("1.life.log", "DEATH_VIEW 385", "DEATH_VIEW 386"),
        ):
            with self.subTest(name=name, old=old):
                self.reject(name, old, new, self.failed_trip)

    def test_guest_late_fall_even_with_matching_reaction_and_view_is_invalid(self):
        self.guest_capture(crash=True, fall=387)
        with self.assertRaisesRegex(ValueError, "Wrong fixed Ray ride"):
            self.audit()

    def test_guest_isolated_pad_on_signed_input_is_a_routing_failure(self):
        self.guest_capture(crash=True, stuck=True, fall=385)
        ai = self.folder/"1.trace.ai"
        ai.write_text(ai.read_text().replace("CHAIR_DRIVER 2", "CHAIR_DRIVER 0")
                      .replace("CHAIR_AXIS -100", "CHAIR_AXIS 0"))
        with self.assertRaisesRegex(ValueError, "driver/axis 0/0 through 384.*native impact 385") as caught:
            self.audit()
        self.assertNotIsInstance(caught.exception, direct.NoDeparture)
        # A late invalid sample or changed lease must fail before this
        # diagnosis, even though routing already failed at the first key.
        for name, old, new, error in (
            ("native.input.log", "POLL 3 2 399 2", "POLL 3 2 399 3", "unsigned chair sample"),
            ("1.movement.log", "MOVE1 399 2 2", "MOVE1 399 2 5", "Wrong P2 lease"),
        ):
            path = self.folder/name
            original = path.read_text()
            self.assertIn(old, original)
            path.write_text(original.replace(old, new))
            with self.assertRaisesRegex(ValueError, error):
                self.audit()
            path.write_text(original)

    def test_guest_shared_crash_requires_complete_wipe_not_solo_recovery(self):
        self.guest_capture(crash=True)
        report = self.failed_trip()
        self.assertEqual(report["stage"], "chair_19_crash")
        self.assertEqual((report["impact"], report["death_view"], report["death"]), (385, 386, 400))
        self.assertEqual((report["p1_inputs"], report["dead_mask"], report["wipe"]), (0, 15, 489))
        self.assertEqual(report["receipts"]["ticks"]["CANCEL"], 400)
        self.assertIn("left", report["receipts"]["controls"]["effects"])
        for name, old, new in (
            ("1.trace", "BOUNDARY 489 WIPE Seat_10 0\n", ""),
            ("1.trace", "489 WIPE", "488 WIPE"),
            ("1.trace", "19 13 18 0 2 5", "19 13 18 0 2 3"),
            ("1.trace.ai", "400 1 1 eProc_PlayerIsDead", "400 2 1 eProc_PlayerIsDead"),
            ("1.trace.ai", "400 1 1 eProc_PlayerIsDead", "399 1 1 eProc_PlayerIsDead"),
            ("1.trace.seat", "400 CANCEL", "386 CANCEL"),
            ("1.trace.seat", "400 CANCEL", "400 UNLINK"),
            ("1.life.log", "DEATH 399 15", "DEATH 399 1"),
            ("1.life.log", "15 0 0 0 4", "15 0 0 0 3"),
            ("1.life.log", "DEATH 399 15", "RECOVER 399 1\nDEATH 399 15"),
            ("host.world.log", "LIFE 489 15", "LIFE 489 14"),
            ("host.world.log", "SAMPLES 480 0 0", "SAMPLES 480 1 480"),
            ("1.movement.log", "MOVE1 397 3 3", "MOVE1 397 3 5"),
            ("final/wipe.txt", "489", "488"),
        ):
            with self.subTest(name=name, old=old):
                self.reject(name, old, new, self.failed_trip)

    def test_default_p1_also_recognizes_new_shared_loss(self):
        with tempfile.TemporaryDirectory() as tmp:
            self.folder = Path(tmp)
            capture(self.folder, crash=True, steering=True, shared=True)
            report = self.failed_trip()
            self.assertGreater(report["p1_inputs"], 0)
            self.assertNotIn("delegated", report["receipts"])
            self.assertEqual(report["wipe_frames"], 90)

    def test_single_launch_reconstructs_gate_without_trusting_failure_file(self):
        with tempfile.TemporaryDirectory() as tmp:
            folder = Path(tmp)
            capture(folder, blocked=True)

            def failure():
                with self.assertRaises(direct.NoDeparture) as caught:
                    direct.audit(folder)
                return caught.exception.report

            report = failure()
            self.assertEqual(report["stage"], "chair_19_rejected")
            self.assertEqual(report["gate_rejections"], 145)
            # First in range at 123. MOVE1 201 is outside common time,
            # so the last grounded sample that can be used is 199.
            self.assertEqual(report["first_grounded_rejection"], 123)
            self.assertEqual(report["longest_grounded_rejection"], 77)
            self.assertEqual(report["portal_ai"], 0)
            for name, old, new in (("1.trace.ai", "160 19 2 eCond_Ou 0", "160 19 2 eCond_Ou 1"),
                                   ("host.world.log", ",R0\n", ",R2\n"),
                                   ("1.movement.log", "767 1 0", "767 4 0")):
                path = folder/name
                original = path.read_text()
                path.write_text(original.replace(old, new))
                self.assertEqual(failure()["stage"], "unresolved")
                path.write_text(original)

    def test_one_launch_with_native_veto_or_cancel_still_fails(self):
        with tempfile.TemporaryDirectory() as tmp:
            folder = Path(tmp)
            capture(folder, blocked=True)
            lines = RECEIPTS.splitlines(keepends=True)
            for event, prefix in (("VETO", lines[:1]), ("CANCEL", lines[:3])):
                (folder/"1.trace.seat").write_text("".join(prefix)+lines[1].replace(
                    "126 COMMIT", "126 VETO" if event == "VETO" else "128 CANCEL"))
                with self.assertRaises(direct.NoDeparture) as caught:
                    direct.audit(folder)
                self.assertEqual(caught.exception.report["stage"], "chair_19_"+event.lower())

    def test_four_peers_exit_chair_release_and_reopened_save(self):
        result = self.audit()
        self.assertTrue(result["diagnostic"] and result["complete"])
        self.assertEqual(result["boarding"], dict(guest=2, fixed=1, mask=14, owner=2, lease=2,
                         socket=2, landing=414, ticks=dict(CONTACT=125, COMMIT=126, RIDER=127,
                                                          UNLINK=385, HANDBACK=430)))
        self.assertEqual(result["exit"]["grounded"], {2: 430, 3: 430, 4: 430})
        self.assertLess(result["exit"]["movement"]["ticks"][1], 125)
        self.assertGreater(result["exit"]["exit_movement"]["ticks"][0], 430)
        self.assertEqual((result["exit"]["seat"], result["exit"]["trigger"], result["exit_tick"],
                          result["arrival"], result["release"]), (2, 511, EXIT, EXIT+1, EXIT+549))
        self.assertEqual([m["seat"] for m in result["moves"]], [1, 1, 2, 3, 4])
        self.assertEqual((result["revision"], result["entry"]), (2, (40, 1, 0)))

    def test_no_sidecar_substitution_or_synthetic_manifest(self):
        path = self.folder/"1.trace.seat"
        (self.folder/"summary.json").write_text(json.dumps(dict(complete=True, receipts=RECEIPTS)))
        try:
            path.unlink()
            with self.assertRaisesRegex(ValueError, "trace.seat"):
                self.audit()
        finally:
            path.write_text(RECEIPTS)
        for name in ("2.trace.seat", "another.trace.seat", "checkpoint-state.entry",
                     "final/restore.txt", "DIAGNOSTIC-SYNTHETIC.txt", "skip-applied.txt"):
            marker = self.folder/name
            try:
                marker.write_text(RECEIPTS)
                with self.subTest(name=name), self.assertRaises(ValueError):
                    self.audit()
            finally:
                marker.unlink()
        for key in ("synthetic", "camera_bypass", "test_checkpoint", "placement", "force_exit"):
            self.reject("start.json", "{", '{"'+key+'":true,', self.audit)

    def test_native_receipts_are_strict_ordered_and_bound(self):
        trace = self.folder/"1.trace"
        clock = {t: t for t in range(1, EXIT+1)}

        def proof():
            return direct.seat_receipts(trace, clock)

        for old, new in (("SEAT10", "SEAT11"), ("guest=2", "guest=3"), ("fixed=1", "fixed=2"),
                         ("mask=14", "mask=2"), ("owner=2", "owner=0"), ("lease=2", "lease=4294967298"),
                         ("socket=2", "socket=3"), ("125 CONTACT", "124 CONTACT"),
                         ("127 RIDER", "128 RIDER"), ("385 UNLINK", "127 UNLINK"),
                         ("430 HANDBACK", "514 HANDBACK"), ("COMMIT", "VETO"),
                         ("HANDBACK", "CANCEL"), ("RIDER", "CONTACT"), ("UNLINK", "HANDOFF"),
                         ("mask=14", "mask=14 extra=1"), (RECEIPTS, RECEIPTS.rstrip()),
                         (RECEIPTS, RECEIPTS*2), (RECEIPTS, ""), (RECEIPTS, RECEIPTS.split("SEAT10 430")[0])):
            with self.subTest(old=old, new=new):
                self.reject("1.trace.seat", old, new, proof)
        for old, new in (("lease=2", "lease=4294967298"), ("owner=2", "owner=7"),
                         ("socket=2", "socket=8")):
            self.reject("1.trace.seat", RECEIPTS, RECEIPTS.replace(old, new), self.audit)

    def test_receipts_cannot_replace_chair_edges_ai_or_rider(self):
        for name, old, new in (
            ("1.trace", "19 13 18 0 1 4", "19 13 18 0 1 2"),
            ("1.trace", "20 13 19 0 2 3", "20 13 20 0 2 3"),
            ("1.trace", "1 0 0 0 10 26", "1 0 0 0 10 25"),
            ("1.trace", "1 0 0 1 1 4", "1 0 0 1 1 5"),
            ("1.trace.ai", "ZDDNoWithPerso 1", "ZDDNoWithPerso 0"),
            ("1.trace.ai", "eCond_Ou 1", "eCond_Ou 0"),
            ("1.trace.ai", "eMetaAction_FrozenWait", "eMetaAction_Wait"),
            ("1.trace.ai", "eCond_IsCustomBitSet 1", "eCond_IsCustomBitSet 0"),
            ("1.trace.seat", "385 UNLINK", "384 UNLINK"),
            ("1.trace.seat", "430 HANDBACK", "425 HANDBACK"),
            ("1.trace.seat", "430 HANDBACK", "431 HANDBACK"),
            ("host.world.log", "-989,0,R1", "-989,0,R0"),
            ("host.world.log", "-989,0,R1", "-989,0,R2"),
            ("host.world.log", "MAXHP 430 30 30", "MAXHP 430 30 31"),
        ):
            with self.subTest(name=name, old=old):
                self.reject(name, old, new, self.audit)

    def test_guest_continuity_and_exact_supported_refresh(self):
        for name, old, new in (
            ("1.movement.log", "MOVE1 160 4 4", "MOVE1 160 4 3"),
            ("1.movement.log", "MOVE1 250 3 3", "MOVE1 251 3 3"),
            ("1.movement.log", "MOVE1 430 2 2", "MOVE1 430 2 7"),
            ("1.movement.log", "MOVE1 431 4 4", "MOVE1 431 4 9"),
            ("1.movement.log", "MOVE1 430 3 3 Seat_10 0 29439 0 767 1 0 "+xyz(FLOOR),
             "MOVE1 430 3 3 Seat_10 0 29439 0 767 1 0 "+xyz(direct.SPAWN)),
            ("1.movement.log", "MOVE1 290 2 2 Seat_10 0 29439 0 767 1",
             "MOVE1 290 2 2 Seat_10 0 29439 0 767 17"),
            ("1.life.log", "420 0 0 15 15", "420 0 0 14 14"),
            ("1.life.log", "420 0 0 15 15 0", "420 0 0 15 15 1"),
        ):
            with self.subTest(name=name, old=old):
                self.reject(name, old, new, self.audit)
        path = self.folder/"1.movement.log"
        original = path.read_text()
        ungrounded = original
        for t in range(431, 443):
            row = f"MOVE1 {t} 3 3 Seat_10 0 29439 0 767 "
            ungrounded = ungrounded.replace(row+"1 ", row+"0 ")
        self.reject(path.name, original, ungrounded, self.audit)

    def test_world_rejects_staged_drift_and_unstable_floor(self):
        frames = {t: Frame(t, source_position(t), IDLE, IDLE) for t in range(126, 431)}
        trip = direct.seat_receipts(self.folder/"1.trace", {t: t for t in range(1, EXIT+1)})
        health = dict.fromkeys(frames, (12,)*4+(30,)*4)
        parts = dict(SCENE=["0"], EGATE=["0"])
        for t, i, check in ((400, 2, 400), (422, 0, 430), (430, 3, 430)):
            original = frames[t].xyz[i]
            frames[t].xyz[i] = (original[0]+.5, *original[1:])
            with self.assertRaisesRegex(ValueError, "staging|handback"):
                direct.departure_frame(check, parts, frames, health, trip)
            frames[t].xyz[i] = original

    def test_native_bypasses_and_wrong_dispatch(self):
        def proof():
            direct.controller(self.folder/"1.trace", {n: n for n in range(1, EXIT+1)}, EXIT)
        for name, old, new in (
            ("1.trace", "EXIT seat_11", "TEST_EXIT seat_11"),
            ("1.trace", "EDGE 126", "PLACED 125 15 2\nEDGE 126"),
            ("1.trace", "EXIT seat_11", "EXIT seat_10"),
            ("1.trace", "0 5 2", "0 5 4"),
            ("1.trace", "EDGE 511", "EDGE 510"),
            ("1.trace", "42 27 33", "42 27 34"),
            ("1.trace.ai", "eCond_Lesser 1", "eCond_Lesser 0"),
            ("1.trace.ai", "eProc_SetUsedExitIdentifier", "eProc_ChangeMyComport"),
            ("1.trace.ai", "eProc_SetHitPointsInit", "eProc_SetHitPoints"),
            ("1.trace.ai", "eFunc_GetHitPoints", "eFunc_GetHitPointsMax"),
            ("1.trace.ai", "6 eCond_Equal 1", "6 eCond_Equal 0"),
            ("1.trace.ai", "6 eProc_ChangeMap", "5 eProc_ChangeMap"),
            ("1.trace.ai", "eProc_ChangeMap", "eProc_ChangeMapNoAutosave"),
            ("1.trace.ai", "eProc_ChangeMap -1", "eProc_ChangeMap -1\nSeat_10 512 19 1 eProc_ChangeMap -1"),
        ):
            with self.subTest(old=old, new=new):
                self.reject(name, old, new, proof)

    def test_contact_requires_active_unique_strict_radius_and_stable_clone(self):
        clock = {t: t for t in range(1, EXIT+1)}
        frames = {}
        with (self.folder/"frames.jsonl").open() as stream:
            for row in map(json.loads, stream):
                if row["tick"] > EXIT:
                    break
                frames[row["tick"]] = Frame(row["tick"], row["xyz"], tuple(row["held"]), row["yaw"])
        active = {511}

        def proof():
            path = self.folder/"1.trace"
            return direct.approach(path, clock, frames, active, set(clock), 511, 56,
                                   direct.seat_receipts(path, clock))
        self.assertEqual(proof()["generation"], 2)
        active.clear()
        with self.assertRaisesRegex(ValueError, "isolated"):
            proof()
        active.add(511)
        x, y, z = direct.PORTAL
        threshold = (x+5, y, z)
        self.assertEqual(math.dist(threshold, direct.PORTAL), 5)
        for t, i, pos in ((510, 0, direct.PORTAL), (511, 1, threshold),
                          (511, 2, direct.PORTAL), (512, 3, direct.PORTAL)):
            original = frames[t].xyz[i]
            frames[t].xyz[i] = pos
            with self.assertRaisesRegex(ValueError, "isolated"):
                proof()
            frames[t].xyz[i] = original
        self.reject("1.movement.log", "MOVE1 511 2 2", "MOVE1 511 2 4294967298", proof)

    def test_summary_cannot_mask_missing_wire_or_landing_evidence(self):
        (self.folder/"summary.json").write_text('{"complete":true}')
        for name, old, new in (
            ("start.json", "diagnostic-start", "earned"),
            ("host.world.log", "OWNERS 510 1 2", "OWNERS 510 1 7"),
            ("frames.jsonl", '"world_sha256": ["', '"world_sha256": ["0'),
            ("relay.input.log", "COMMIT 2 2 2", "COMMIT 2 2 1"),
            ("native.input.log", "POLL 3 2", "POLL 3 3"),
            ("2.interaction.log", "LEVEL 513 1", "LEVEL 514 1"),
            ("2.trace", "548 Seat_11", "547 Seat_11"),
            ("2.movement.log", "MOVE1 560 4 4", "MOVE1 560 4 3"),
        ):
            with self.subTest(name=name):
                self.reject(name, old, new, self.audit)

    def test_reject_wrong_entry_unapplied_or_lost_save(self):
        def proof():
            direct.committed(self.folder, EXIT)
        for name, old, new in (
            ("transition-entry.txt", "40 1", "41 1"),
            ("transition-entry.txt", "40 1", "40 2"),
            ("exit-proof.txt", "Seat_10", "Seat_11"),
            ("final/entry-update.log", "APPLIED 1", "APPLIED 0"),
            ("final/checkpoint.log", "PLAYER", "REJECT"),
        ):
            with self.subTest(name=name):
                self.reject(name, old, new, proof)
        reserve, = self.folder.glob("*.entry.reserve")
        for name in ("checkpoint-state.exit", "final/checkpoint-state.entry", "campaign.json",
                     "campaign.json.recovery", reserve.name):
            path = self.folder/name
            data = path.read_bytes()
            try:
                path.unlink()
                with self.assertRaises((ValueError, FileNotFoundError)):
                    proof()
            finally:
                path.write_bytes(data)


if __name__ == "__main__":
    unittest.main()
