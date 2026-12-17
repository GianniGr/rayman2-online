"""Fresh four-claim Raycap tally diagnostic. Only --record starts a listener.

python -B -m qa.teensie_cold --check-source buildlogs/evidence/diagnostic-teensie-ly-16yhbxyz
python -B -m qa.teensie_cold --record buildlogs/evidence/diagnostic-teensie-ly-16yhbxyz
python -B -m qa.teensie_cold --audit buildlogs/evidence/diagnostic-teensie-cold-...

Keep all three recordings together. The original direct Bast_22 start gives
no Story credit. Arrows exercise the controls without confirming the tally.
"""
import argparse
import asyncio
from collections import defaultdict, deque
import hashlib
import json
import math
from pathlib import Path
import tempfile
from unittest.mock import patch

from net import checkpoints
from qa import astro_route, health_handoff, ly_handoff as ly, teensie_from_ly as route, teensie_live as live
from qa.ending_handoff import DIAGNOSTIC, committed, digest, inventory, require, transfer
from qa.opening_holds import one_file
from qa.shell_flight import SEATS, SHARED, host_frames, hp, pose, rows


SOURCE = "diagnostic-teensie-ly-16yhbxyz"
MANIFEST = "7f2b3666e42ad2b5a5ff2fafff3cca153184bbe0f92d4078e0fa70f956c9c7b5"
MARKER = f"Fresh Raycap listener from {SOURCE} (direct Bast_22). No Story credit.\n"
LEVEL, ENTRY, EXIT = "Raycap", (220, 1, 1), 11370
TICKS = 360
LABELS = ["1", "2", "3", "4"]
PULSES = {1: (90, 1), 2: (150, 2), 3: (210, 4), 4: (270, 8)}
WIDTH = 30


def slot(folder):
    game = committed(folder)
    require(game.revision == 3 and game.level == LEVEL and game.previous == "Learn_60" and
            game.visited == ("Bast_22", "Learn_60", LEVEL) and game.entry == ENTRY,
            "Expected the original revision 3 Raycap route")
    recovery = route.primary(folder, game)
    require(not recovery["ledgers"] and recovery["tick"] is None, "Unexpected ledger or checkpoint")
    return game, transfer(folder, game, EXIT), recovery


def origin(folder):
    folder = Path(folder).resolve(strict=True)
    path = folder/"handoff.json"
    require(folder.name == SOURCE and not path.is_symlink() and digest(path) == MANIFEST,
            "Expected the retained Teensie transfer manifest")
    # This replays both upstream recordings. A saved verdict is never authority.
    result = route.audit(folder)
    game, raw, _ = slot(folder)
    _, block = health_handoff.decode(raw, LEVEL, EXIT)
    saved, lineage = result["save"], result["lineage"]
    require(result["passed"] is True and result["diagnostic"] is True and result["earned"] is False
            and result["stage"] == "transferred" and result["arrival"] == EXIT+1
            and lineage["source"] == route.SOURCE and lineage["manifest"] == route.MANIFEST
            and lineage["campaign"] == game.campaign_id and lineage["rules"] == digest(ly.RULES)
            and saved["revision"] == 3 and saved["entry"] == list(ENTRY)
            and saved["entry_sha256"] == hashlib.sha256(raw).hexdigest()
            and saved["awards"] == [848, 1095] and checkpoints.registered_awards(raw) == {848, 1095}
            and ly.world_values(raw)[3] == 1, "Unproven transfer, original campaign or awards")
    require(block.presence == block.continuation == 15 and block.epoch == result["epoch"] != lineage["epoch"]
            and block.fixed == (12, 30, 110, 12) and block.rows == tuple((s, *block.fixed) for s in SEATS),
            "Wrong transferred owners or health")
    pinned = {k: v for k, v in route.read(path).items()
              if k.startswith("campaign.json") and not k.endswith(".lock")}
    require(digest(path) == MANIFEST and ly.companions(folder) == pinned, "Changed transfer companions")
    chain = dict(source=SOURCE, manifest=MANIFEST, ly=lineage, host=result["host"], epoch=block.epoch,
                 exit=EXIT, entry_sha256=saved["entry_sha256"], rescue=result["rescue"]["grant"])
    return route.Origin(folder, pinned, raw, block, chain)


def plan(source):
    return dict(mode="diagnostic-teensie-cold", lineage=source.lineage, revision=3, level=LEVEL,
                entry=list(ENTRY), ticks=TICKS, axis=live.AXIS, players=4, width=WIDTH,
                pulses=[[s, *PULSES[s]] for s in SEATS], watch=live.WATCH)


def command(t):
    for seat, (start, key) in PULSES.items():
        if start <= t < start+WIDTH:
            return seat, key
    return 0, 0


async def stream(peer, folder, work, options):
    """Same timed subscriptions and cadence as the transfer, one arrow per socket."""
    with (folder/f"p{peer.slot}.log").open("xb") as log:
        log.write(f"ID {peer.slot}\n".encode())
        peer.writer.write(live.SUBSCRIBE)

        async def send(t=0):
            seat, key = command(t)
            peer.seq += 1
            axis = f" {live.AXIS}" if t else ""
            row = f"INPUTT {peer.seq} {key if seat == peer.slot else 0} {t}{axis}\n".encode()
            peer.writer.write(row)
            await peer.writer.drain()
            log.write(row)

        await send()
        partial, drivers = False, None
        while True:
            try:
                row = await peer._line() if partial else await asyncio.wait_for(peer._line(), .2)
            except asyncio.TimeoutError:
                await send()
                continue
            if not row:
                return
            require(not row.startswith(b"TOKEN "), "Replaced socket claim")
            log.write(row)
            kind, number, *_ = row.decode("ascii").split()
            partial |= kind in SHARED or kind in ("CREDIT", "FLAGS", "CELLS")
            if kind != "WORLD":
                continue
            partial = False
            t = int(number)
            if peer.slot == 1:
                current = (work/"drivers.txt").read_bytes().strip()
                if current != drivers:
                    log.write(b"DRIVERS %d %s\n" % (t, current))
                    drivers = current
            if t % 3 == 0 and t < options["ticks"]:
                await send(t)


def check_copy(folder, source):
    require(ly.companions(folder) == source.files, "Changed campaign companions")
    game, raw, recovery = slot(folder)
    require(game.campaign_id == source.lineage["ly"]["campaign"] and raw == source.entry,
            "Changed campaign or OSP3")
    return recovery


def record(folder):
    source = origin(folder)
    require(digest(live.HOST) == source.lineage["host"], "Use the retained transfer host build")
    run = Path(tempfile.mkdtemp(prefix="diagnostic-teensie-cold-", dir=source.play.parent))
    print("Evidence", run, flush=True)
    try:
        (run/DIAGNOSTIC).write_text(MARKER)
        (run/"route.json").write_text(json.dumps(plan(source), indent=2))
        initial = run/"initial"
        initial.mkdir()
        ly.copy_slot(source.play, initial)
        check_copy(initial, source)
        ly.copy_slot(initial, run)
        check_copy(run, source)
        # Reuse the sanitized, entry-only restart harness. It supplies no level,
        # uses port zero, claims all four sockets and logs the supervisor's env.
        with patch.object(live, "stream", stream):
            route.capture(run, plan(source))
        require(digest(live.HOST) == source.lineage["host"] and
                digest(ly.RULES) == source.lineage["ly"]["rules"], "Changed host or rules")
    except BaseException as exc:
        (run/"failure.txt").write_text(repr(exc), encoding="utf-8")
        raise
    finally:
        (run/"handoff.json").write_text(json.dumps(inventory(run), indent=2))
    return run


def startup(run, source, trace, recovery):
    lines = (run/"host.log").read_text(encoding="utf-8").splitlines()
    require(len(lines) == 9 and lines[0] == "Campaign recovery "+json.dumps(recovery, sort_keys=True)
            and lines[1].startswith("Online campaign Raycap visit 3 save ") and lines[1].endswith("campaign.json")
            and lines[2] == "Waiting for 4 active player(s) on 127.0.0.1"
            and lines[3].startswith("READY ") and 0 < int(lines[3][6:]) <= 65535
            and lines[4] == "Starting Raycap" and lines[5].startswith("Recording Raycap in ")
            and lines[5].endswith(trace.name) and lines[6:8] == ["CAMPAIGN 3 Raycap 1", "Session complete"]
            and lines[8].startswith("Recorded host world ") and lines[8].endswith(one_file(run, "*.world.log").name),
            "Unexpected supervisor history")
    launch, = rows(run/"launch.log")
    epoch = int(launch[1])
    require(0 < epoch < 2**64 and epoch not in (source.block.epoch, source.lineage["ly"]["epoch"])
            and launch == [LEVEL, str(epoch), "1", "15", *LABELS, *LABELS]
            and list(rows(run/"entries.log")) == [route.binding(LEVEL, 0, ENTRY, source.entry)],
            "Wrong listener, driver bindings or OSP3 identity")
    require(list(rows(run/"maps.txt")) == [["1", LEVEL]] and
            list(rows(run/"checkpoint.log")) == [["ENTRY", LEVEL, "PLAYER"]] and
            (run/"checkpoint-state.entry").read_bytes() == source.entry, "Wrong native PLAYER entry")
    lines = (run/"entry-update.log").read_text().splitlines()
    live.applied(lines, LEVEL.lower(), source.entry)
    require(lines == (source.play/"final/entry-update.log").read_text().splitlines()[-6:],
            "Wrong clean pre-actor World")
    expected = [["OHP1", "ENTRY", LEVEL, "0", "0", "0", "0", *map(str, source.block.fixed)]]
    expected += [["OHP1", "UNMATCHED", LEVEL, "0", s, s, s, "0", "0", "0", "0"] for s in LABELS[1:]]
    survey = list(rows(run/"survey.log"))
    require(survey[:4] == expected and not any(r[0].startswith("OHP") for r in survey[4:]),
            "Wrong fixed health or inherited guest HP")
    # Guest matching differs across listeners, but the registered World and
    # fixed actor survey immediately following OHP1 must be identical.
    upstream = list(rows(source.play/"survey.log"))
    start = upstream.index(["SURVEY", LEVEL, "ENTRY"])
    require(survey[4:] == upstream[start:], "Changed native World or health survey")
    return epoch


def tally(trace, frames, source):
    visit = live.boat_exit.visit(trace, LEVEL, 1, TICKS)
    require(not any(visit[k] for k in ("boundary", "applied", "automatic", "releases", "placements")),
            "Interrupted or overridden Raycap tally")
    live.trace_token(trace, LEVEL, live.OPENINGS[LEVEL], TICKS)
    require(not live.watched(trace, LEVEL, TICKS), "Unexpected upstream controller")
    require(list(rows(trace.with_suffix(".life.log"))) ==
            [["LIFE", str(t), "0", "0", "0", "0", "0"] for t in range(60, TICKS+1, 60)]
            and not any(r[0].startswith("CAGE_") for r in rows(trace.with_suffix(".interaction.log"))),
            "Interrupted life timeline or repeated award")
    world = ly.world_values(source.entry)
    current, maximum = source.block.fixed[:2]
    require(len(frames) == TICKS, "Incomplete Raycap control window")
    for t, f in frames.items():
        require(f.keys() == SHARED | {"OWNERS", "SAMPLES", "CREDIT", "FLAGS", "CELLS", "HEADING"}
                and f["OWNERS"] == LABELS and f["STATE"][3] == "1" and f["EXTRA"][0] == "12"
                and f["LIFE"] == ["0"]*5 and f["SCENE"] == f["EGATE"] == ["0"]
                and f["CREDIT"] == ["0", "0", "-1"] and f["HEADING"] == ["1"]
                and f["WORLD"][3] == "0" and sum(a.startswith("12,Gen_NIK,NIK_Gen_Raycap,")
                                                  for a in f["WORLD"][4:]) == 1
                and all(math.dist(p, live.RAYCAP_SPAWN) < .2 for p in pose(f)),
                f"Interrupted Raycap party at {t}")
        require(route.world(f) == world and hp(f) == (current,)*4+(maximum,)*4,
                f"Changed World or party HP at {t}")
    movement = iter(rows(trace.with_suffix(".movement.log")))
    for t, f in frames.items():
        for seat in SEATS[1:]:
            r = next(movement, [])
            key = f["KEYS"][seat-1]
            require(len(r) == 14 and r[:6] == ["MOVE1", str(t), str(seat), str(seat), LEVEL, key]
                    and r[7] == key and not int(key) & ~int(r[6])
                    and math.dist(tuple(map(float, r[11:])), pose(frames[max(1, t-1)])[seat-1]) < .02,
                    f"Wrong P{seat} native control or lease at {t}")
    require(next(movement, None) is None, "Extra guest movement")


def controls(run, frames):
    # P1 is polled after publication for the following step. No other poll
    # may be hidden by a second write to the same seat before FRAME.
    clock = [(r[0], r[2]) for r in rows(run/"native.input.log")]
    expected = []
    for t in frames:
        expected.extend(("POLL", s) for s in LABELS if t > 1 or s != "1")
        expected.append(("FRAME", str(t)))
    require(clock in (expected, expected+[("POLL", "1")]), "Unexpected native polling order")
    writes = defaultdict(deque)
    received, relay = astro_route.relay_inputs(run, LABELS, writes=writes)
    polls = astro_route.mailboxes(run, TICKS, complete=True, writes=writes, paired=frames)
    commits = {(s, n): (received[s][n][0], key, tick) for (s, n), (tick, owner, key) in relay.items() if owner}
    commands = {t: command(t) for t in range(0, TICKS, 3)}
    levels = {1: ["1", LEVEL, *map(str, ENTRY)]}
    peers = {}
    for seat in SEATS:
        proof = live.peer_check(run, seat, frames, levels, commands, polls, commits, None, None)
        names, sent = [], {}
        for r in rows(run/f"p{seat}.log"):
            if r[0] == "NAME":
                names.append(r)
            elif r[0] == "INPUTT":
                sent[int(r[1])] = int(r[3]), int(r[2])
        require(names == [["NAME", s, "Player", s] for s in LABELS]
                and sent == {n: (src, key) for n, (src, key, _) in received[seat].items()},
                f"P{seat} wrong names or unpaired sends")
        start, key = PULSES[seat]
        held, released = [], False
        for t, f in frames.items():
            seq = int(f["SAMPLES"][2*seat-1])
            poll = polls.get((t, seat))
            if not seq:
                require((t <= astro_route.INPUT_LIFETIME and
                         (poll is None or isinstance(poll, tuple) and poll[1:] == (0, 0))) or poll == "OPEN",
                        f"P{seat} missing owned sample at {t}")
                continue
            src, mask = sent[seq]
            if mask:
                require(not released and mask == key and start < t <= start+WIDTH+15, "Misrouted arrow")
                held.append(t)
            elif held:
                require(src >= start+WIDTH, "Early release")
                released = True
        require(proof["samples"] >= TICKS*.9 and 20 <= len(held) <= WIDTH+12
                and released and held[-1]+30 < TICKS, f"P{seat} incomplete arrow and release")
        peers[seat] = dict(samples=proof["samples"], key=key, first=held[0], last=held[-1], held=len(held))
    return peers


def audit(run):
    run = Path(run).resolve(strict=True)
    files = inventory(run)
    require(files == route.read(run/"handoff.json"), "Changed restart inventory")
    source = origin(run.parent/SOURCE)
    require((run/DIAGNOSTIC).read_text() == MARKER and
            json.dumps(route.read(run/"route.json"), sort_keys=True) == json.dumps(plan(source), sort_keys=True),
            "Changed diagnostic plan or linkage")
    initial = {k[8:]: v for k, v in files.items() if k.startswith("initial/")}
    require(initial == source.files, "Unrelated pre-launch campaign")
    check_copy(run/"initial", source)
    recovery = check_copy(run, source)
    trace = one_file(run, "*.trace")
    final = {k[6:]: v for k, v in files.items() if k.startswith("final/")}
    require(set(final) == {"checkpoint.log", "checkpoint-state.entry", "entry-update.log", "maps.txt", "game.log"}
            and all(files.get(k) == v for k, v in final.items()), "Changed final native receipts")
    allowed = {*source.files, *final, DIAGNOSTIC, "route.json", "host.log", "survey.log", "launch.log",
               "entries.log", "campaign.json.host.lock", "relay.input.log", "native.input.log", "shot.log",
               one_file(run, "*.world.log").name, *(f"p{s}.log" for s in SEATS), trace.name,
               *(trace.with_suffix("."+s).name for s in ("trace.ai", "interaction.log", "life.log",
                                                          "movement.log", "heading.log", "pool.log"))}
    require(all(k in allowed or k.startswith(("initial/", "final/")) for k in files),
            "Unexpected file, failure, restore or transition")
    # OSO_SHOT_LOG records the menu cursor and Raycap text from the same
    # generated actor pool as shots. Neither has a seat or a parent shot.
    if "shot.log" in files:
        require(list(rows(run/"shot.log")) == [
            "SHOT Menu 1 ALLOC 0 1 0 0 0 0 popolopoi_menu ARG_CurseurMenu".split(),
            "SHOT Menu 61 RELEASE 0 1 0 0 0 0 _ _".split(),
            "SHOT Raycap 184 ALLOC 3 2 0 0 0 0 alphabet CHG_TexteMenu".split()],
            "Unexpected pool activity in Raycap tally")
    epoch = startup(run, source, trace, recovery)
    frames = host_frames(run)
    tally(trace, frames, source)
    peers = controls(run, frames)
    return dict(passed=True, diagnostic=True, earned=False, campaign_credit=False, lineage=source.lineage,
                campaign=source.lineage["ly"]["campaign"], revision=3, level=LEVEL, entry=ENTRY, epoch=epoch,
                restart="entry", awards=[848, 1095], fixed=source.block.fixed, unmatched=[2, 3, 4],
                hp=hp(frames[1]), owners=list(SEATS), shared_ticks=TICKS, peers=peers)


def main(argv=None):
    cli = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter,
                                  allow_abbrev=False)
    mode = cli.add_mutually_exclusive_group(required=True)
    mode.add_argument("--check-source", type=Path)
    mode.add_argument("--record", type=Path, metavar="TRANSFER")
    mode.add_argument("--audit", type=Path, metavar="RUN")
    args = cli.parse_args(argv)
    try:
        if args.check_source:
            print("Verified diagnostic source only", json.dumps(origin(args.check_source).lineage))
        else:
            print(json.dumps(audit(args.audit or record(args.record)), indent=2, allow_nan=False))
        return 0
    except route.ERRORS as exc:
        print("NOT VERIFIED:", exc)
        return 1


if __name__ == "__main__":
    raise SystemExit(main())
