"""Offline direct Rhop_10 EXIT diagnostic. Never grants an award or a flight pass."""
from hashlib import sha256
import json
from pathlib import Path
from types import SimpleNamespace

from campaign.compile_events import require
from net.checkpoints import valid_entry
from qa import health_handoff as health


ASSISTED_HOST = "4e460529bc28ee4eff9aed46d67514bd774a9ecbef4d5d793e36ab0a6491dc19"
ASSISTANCE = {
    "assisted.json": "f227a244e1328b7dff83db4576a696b3f77f0d6a31b7af869dbd4c91d48f2fa5",
    "assisted.log": "f3406bcdb0ae3cd8bcd364e5e34063b34d1560e90ba7484f84d16329faec07c7",
}


def marked(folder):
    return folder.name.startswith("assisted-") or any((folder/n).exists() for n in ASSISTANCE)


def files(folder, plan, visit, restart=False):
    from qa import razor_live as live
    boundary = visit["boundary"] or {}
    exiting = boundary.get("event") == "EXIT"
    blocked = live.FORBIDDEN + (("razor-victory.txt", "transition.tmp") if exiting else live.RECEIPTS)
    for name in blocked:
        if name != "wipe.txt" or exiting:
            require(not (folder/name).exists(), f"unexpected {name}")
    assisted = marked(folder) or plan["host_sha256"] == ASSISTED_HOST
    if assisted:
        require(exiting and plan["host_sha256"] == ASSISTED_HOST and plan.get("pilot") == live.BANK
                and plan["frames"] == 52000, "wrong assisted route")
        for name, pin in ASSISTANCE.items():
            require(sha256((folder/name).read_bytes()).hexdigest() == pin, "changed "+name)
        meta = json.loads((folder/"assisted.json").read_bytes())
        require(meta["diagnostic"] is True and meta["earned"] is False
                and meta["executable"] == plan["host_sha256"], "wrong assistance flags")
    if not exiting:
        return None
    tick = boundary["tick"]
    require(not restart and boundary["target"].lower() == "end_10" and boundary["group"] == 0
            and 5012 < tick <= plan["frames"] and not visit["credits"], "wrong direct EXIT")
    lines = []
    for name, text in (("exit-proof.txt", f"{tick} rhop_10 end_10 0"),
                       ("transition.txt", f"{tick} end_10"), ("transition-entry.txt", f"{tick} 240 1 0")):
        data = (folder/name).read_bytes().decode("ascii")
        require(data.lower() in (text+"\n", text+"\r\n"), "mismatched "+name)
        lines.append(data)
    raw = (folder/"checkpoint-state.exit").read_bytes()
    require(valid_entry(raw, "End_10", tick), "invalid outgoing checkpoint")
    _, hp = health.decode(raw, "End_10", tick)
    values = {(field, cell): int.from_bytes(data, "little")
              for _, _, _, field, _, _, _, _, cell, data in health.SCRIPT.iter_unpack(raw[64:1520])}
    return SimpleNamespace(tick=tick, assisted=assisted, proof=lines[0], transition=lines[1], hp=hp,
                           flags=[values[i, 0] for i in health.FIELDS],
                           cells=[values[42, i] for i in range(1, 46)])


def world(x, t, rows, frame):
    # ModeChangeLevel omits registers on the final tick, never borrow older values.
    if t == x.tick-1:
        require(list(map(int, rows.get(b"FLAGS", ()))) == x.flags and
                list(map(int, rows.get(b"CELLS", ()))) == x.cells, "stale EXIT registers")
    if t == x.tick:
        require(not frame.dead and b"FLAGS" not in rows and b"CELLS" not in rows
                and x.hp.presence == x.hp.continuation == 15
                and [row[:3] for row in x.hp.rows] == list(zip(range(1, 5), frame.health, frame.limits)),
                "wrong departing party or publication")


def delivery(r, first, last):
    sampled = set()
    for t in range(first, last+1):
        f = r.frames[t]
        gen, seq = f.samples[:2]
        source, mask = r.peers[0].sent.get(seq, (0, None))
        require(gen == 1 and source > 0 and mask == f.keys[0] and 0 < t-source <= 15,
                f"missing or stale pilot sample at {t}")
        sampled.add(seq)
    return [(seq, src, mask) for seq, (src, mask) in r.peers[0].sent.items()
            if first <= src <= last and mask and seq not in sampled]


def audit(r, out, sidecar):
    from qa import razor_flight as flight, razor_intermission as ri, razor_pilot as pilot, relay_timing
    x, h, ride = r.transfer, out["observed"], out["flight"]
    out.update(assisted=x.assisted, departure_files_verified=True, input_audit_required=True,
               strict_input_verified=False, boundary=r.visit["boundary"])
    require(not r.death and all(len(s) == 4 for s in r.living.values())
            and all(p.vehicles == out["vehicle_rows"] for p in r.peers), "lost EXIT seat or VEHICLE")
    out["verified_returns"] = ri.rebounds(r, h)
    paths = set(r.folder.glob("*intermission*.log")) | set(r.folder.glob("*.osri1"))
    require(len(paths) == 1 and (sidecar is None or Path(sidecar).resolve() == next(iter(paths)).resolve()),
            "missing, ambiguous or foreign EXIT OSRI1")
    # Reuse the full Pair 24 native C2, lethal, repeated #55 and #61 verifier.
    # Only export milestones, never propagate the victory reader's authority.
    with flight.live.one_file(r.folder, "*.world.log").open("rb") as wire, paths.pop().open("rb") as native:
        end = flight.victory.audit(r.visit, r.calls, wire, r.combat, r.impact, x.proof, x.transition,
                                   shots=r.shots, native=native, scales=ri.lines(r.folder/"scaling.log"))
    lethal = end["terminal"]["frame"]
    require(end["departure"] == r.last and end["controller"] == lethal+1
            and end["playback"] == lethal+2 and end["arena"] == h["reset_candidate"]
            and r.ops[r.last, 61] == [(1, op, -1) for op in
                                      ("eMetaAction_FrozenWait", "eProc_ChangeMap", "eProc_KillPerso")],
            "wrong lethal, controller or map timing")
    ri.check_timeline(r, h, shared_required=True, ending=end)
    movie = h["movie"]
    r.ending_start = end["controller"]
    require(all(r.frames[t].vehicle is None for t in range(r.ending_start, r.last+1))
            and not any(t > movie["board"] for t, *_ in r.ride), "unexpected exit ride or scene input")
    # razor_roundtrip.movie_cleanup pairs #51's unique kill and #20 reactivation.
    on, = [t for (t, uid), ops in r.ops.items() if uid == 51 and (6, "eProc_KillPerso", -1) in ops]
    events = dict(start=movie["play"]-1, reactivate=on, ready=h["phase8"])
    args = flight.host_mount(r, events, ride)
    first, last = ride["installed"], ride["last_flight"]
    require(ride["board"] == movie["board"] and last == lethal and len(args[1]) == 1
            and len(flight.main_queue(r, ride, *args)[2]) == 1, "unexpected EXIT handback")
    out["life"] = ri.check_life(r, h)
    flight.party(r, events, last, None)
    out.update(first_arena_verified=True, native_second_arena=True, host_mount_observed=True,
               native_mount_verified=True, native_departure_verified=True,
               departure={k: end[k] for k in ("terminal", "controller", "playback", "flash", "exit_tick")})
    missing = out["missing"]
    ride["missed_active"] = delivery(r, first, last)
    if ride["missed_active"]:
        missing.append(f"{len(ride['missed_active'])} active mounted sends without samples")
    timing = ride["timing"] = pilot.observe(r)
    require((timing["first"], timing["last"]) == (first, last) and not timing["silent_ticks"]
            and not timing["source_over_15"] and not timing["outside_mount_unmatched"],
            "missing, stale or unmatched mounted timing")
    stats = relay_timing.analyze(r.folder, first, last)
    ride["delivery"] = {k: stats[k] for k in ("active", "sampled_by_seat", "dropped", "excluded")}
    if not stats["active"] or stats["excluded"] or any(stats["dropped"].values()):
        missing.append("incomplete mounted relay delivery")
    flight.pilot(r, ride, *args, shared=True, input_audit=True)
    out["strict_input_verified"] = out["mounted_pilot_verified"] = not missing
    missing.append("terminal EXIT is neither physical handback nor WIPE")
