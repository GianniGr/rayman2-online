"""Four private relay peers: native Poloc grant -> Raycap -> cold Raycap restart.

python -B -m qa.mask_handoff --record --scene Poloc_10 --frames 600
python -B -m qa.mask_handoff --record --scene all
python -B -m qa.mask_handoff --record --scene Poloc_40 --dialogue-vote
python -B -m qa.mask_handoff --audit FOLDER

Each scene starts its own empty diagnostic campaign. No guardian or campaign
credit. A short capture reports progress but fails without the entire chain.
Neutral by default. Poloc_40 can wait for dialogue: --dialogue-vote lets
each seat vote once on the same movie token. Only the speaker's seven held
action checks may succeed. Never press Space to leave the Raycap tally.
"""
import argparse
import asyncio
from contextlib import ExitStack, redirect_stdout
import json
import os
from pathlib import Path
import re
import shutil
import sys
import tempfile
from types import SimpleNamespace
from unittest.mock import patch

from campaign.compile_events import parse_trace
from net import host
from net.campaign import validated_entry
from net.protocol import frame_key
from qa import mask_profiles as profiles
from qa.checkpoint_live import world_fields
from qa.ending_handoff import (DIAGNOSTIC, FORBIDDEN, ROOT, RULES, committed, digest,
                               inventory, read_line, require, transfer)
from qa.ending_handoff_live import SUBSCRIBE, pump, receive
from qa.opening_holds import OPENINGS, frames, one_file, trace_token, unique_fields
from qa.playtest_report import _records
from qa.progress_events import FLAGS, WORDS


SCENES = {m.scene: m for m in profiles.MASKS}
MASK_BITS = sum(1 << ((m.key-1) % 32) for m in profiles.MASKS)
RESTART = 120
EXE = ROOT/"patched/build/Release/Rayman2.exe"
FOURTH_SPEAKER = (14, 10, 13)  # NIK_THX_BlaBla, OLD_THX DSG 5 in Poloc_40
HELD = f"{FOURTH_SPEAKER[0]}:1:eCond_PressedBut"
VOTE_MASKS = (0, 1, 3, 7, 15)


def calls(trace, mask):
    """Keep button polling visible on short attempts, even without an exit."""
    writes, changes, buttons, answers = [], [], {}, []
    last = 0
    with trace.with_suffix(".trace.ai").open(encoding="ascii") as stream:
        for line in stream:
            level, local, actor, rule, node, value = line.split()
            tick, actor, rule = int(local), int(actor), int(rule)
            require(level.lower() == mask.scene.lower() and tick >= max(1, last), "Wrong AI visit")
            last = tick
            if node in ("eCond_JustPressedBut", "eCond_PressedBut"):
                require(value in ("0", "1"), "Invalid native button result")
                name = f"{actor}:{rule}:{node}"
                stats = buttons.setdefault(name, dict(first=tick, polls=0, accepted=0))
                stats.update(last=tick, polls=stats["polls"]+1, accepted=stats["accepted"]+int(value))
                if value == "1":
                    answers.append((tick, name))
            if node == "eProc_SetBooleanInArray" and value == "-1":
                writes.append((tick, actor, rule))
            if node.startswith("eProc_ChangeMap"):
                changes.append((tick, actor, rule, node, value))
    return dict(writes=writes, changes=changes, buttons=buttons, answers=answers)


def playback(trace, mask, stop, *, partial=False):
    raw = trace.read_bytes()
    visit, = parse_trace(raw)
    boundary = visit["boundary"]
    require(raw.splitlines()[0].lower() == b"visit 1 "+mask.scene.lower().encode(), "Wrong Poloc visit")
    if partial:
        require(not boundary, "Unexpected boundary without exit proof")
    else:
        require(boundary and boundary["event"] == "EXIT" and boundary["target"].lower() == "raycap"
                and boundary["tick"] == stop and not boundary["group"], "Wrong native Poloc exit")
    thx, partner = mask.controller[1:4], mask.partner[1:4]
    edges = [(t, key[1:]) for _, t, key in visit["rows"]]
    require((1, (*thx, 0, 1, 6)) in edges and (1, (1, 0, 0, 1, 1, 14)) in edges and
            any(1 <= t <= 3 and edge == (*partner, 0, 1, 2) for t, edge in edges),
            "Missing native THX, hero or partner startup")
    events = [(t, key[1:], *visit["automatic"][line]) for line, t, key in visit["rows"]
              if line in visit["automatic"]]
    require(len(events) in (1, 2) and events[0] == (3, (*thx, 0, 6, 4), "SCENE", thx[0], 1)
            and not visit["applied"], "Missing or ambiguous Poloc playback")
    release = events[1][0] if len(events) == 2 else stop+1
    require(3 < release <= stop+1 and (len(events) == 1 or events[1][2:] ==
            ("END_SCENE", thx[0], 1)), "Invalid scene release")
    return release, edges


def dialogue_receipt(run, votes, answers, edges, grant, release, request):
    """Bind the four relay decisions to the first native poll and its six successors."""
    require(len(votes) == len(VOTE_MASKS), "Missing unanimous peer vote")
    folder = run/"dialogue"
    accepted = []
    for seat, (last, tick, token, voter, lease, owner) in _records(folder/"accepted.log", b"ACCEPT", 6):
        require(seat <= 4 and (token, voter, lease, owner) == (1, seat, seat, seat)
                and grant <= tick and votes[seat-1] < tick <= last <= votes[seat],
                "Stale or reassigned dialogue vote")
        accepted.append(last)
    require(len(accepted) == 4, "Missing accepted dialogue votes")
    # oso_check_skip_vote records the last completed world tick, just before
    # the current AI frame. One approval must cover this entire movie.
    require((folder/"skip-applied.txt").is_file(), "Missing native dialogue approval")
    marker = (folder/"skip-applied.txt").read_text(encoding="ascii").splitlines()
    require(len(marker) == 1 and re.fullmatch(r"[1-9]\d* 1 poloc_40 15", marker[0].lower()),
            "Wrong native dialogue approval")
    applied = int(marker[0].split()[0])
    require(len(answers) == 7 and all(name == HELD for _, name in answers)
            and votes[-1] <= applied == answers[0][0]-1, "Wrong native dialogue input")
    # The first two captions auto-advance. Each of 314..320 must be
    # acknowledged once inside a separate, completed I3 on the same actor.
    speaker = [(t, edge[4:]) for t, edge in edges if edge[:4] == (*FOURTH_SPEAKER, 0)]
    require(speaker[:1] == [(1, (1, 2))] and
            [edge for _, edge in speaker[1:19]] == [(2, 3), (3, 2)]*9,
            "Missing native dialogue intervals")
    for (tick, _), (start, _), (stop, _) in zip(answers, speaker[5::2], speaker[6::2]):
        require(3 < start < tick < stop < min(request, release), "Dialogue answer outside its prompt")
    return dict(vote_ticks=accepted, approval=applied, dialogue_ticks=[t for t, _ in answers])


def receipt(trace, mask, end, grant, edges, release, votes):
    require(grant, "No live mask grant on Poloc")
    ai = calls(trace, mask)
    require(len(ai["changes"]) == 1, "Missing or competing map request")
    request, *identity = ai["changes"][0]
    require(identity == [mask.partner[1], 1, "eProc_ChangeMap", "-1"] and 3 < request <= end+1,
            "Wrong Raycap requester")
    writers = [uid for t, uid, rule in ai["writes"] if t == grant and rule == 1
               and uid in (mask.partner[1], mask.controller[1])]
    require(writers and grant <= request, "Live grant lacks native mask writer before map request")
    report = dict(grant=grant, writers=writers, request=request, buttons=ai["buttons"])
    if votes is None:
        require(not ai["answers"], "Unexpected movie input")
    else:
        require(mask.partner[1] in writers and not any(
                edge == (*mask.controller[1:4], 0, 4, 8) for _, edge in edges),
                "Missing partner grant or skipped OLD_THX")
        report.update(dialogue_receipt(trace.parent, votes, ai["answers"], edges, grant, release, request))
    return report


def clocks(trace, level, base, stop):
    """AI uses engine-local frames; only BOUNDARY is on the relay clock."""
    tick = base
    with trace.with_suffix(".interaction.log").open(encoding="ascii") as stream:
        for line in stream:
            if line.startswith("LEVEL "):
                tick += 1
                require(line.lower().split() == ["level", str(tick), str(tick-base), level.lower()],
                        f"Unexpected native clock at {tick}")
    require(tick == stop, "Incomplete native visit clock")


def application(run, raw):
    require((run/"checkpoint-state.entry").read_bytes() == raw, "Wrong staged entry")
    events = (run/"checkpoint.log").read_text(encoding="ascii").lower().splitlines()
    require([s for s in events if s.startswith(("entry ", "restore ", "reject ", "revisit "))] ==
            ["entry raycap player"], "Unexpected native restore path")
    lines = (run/"entry-update.log").read_bytes().splitlines(keepends=True)
    require(len(lines) == 6 and lines[0].strip().lower() == b"entry raycap" and
            lines[3].strip() == b"APPLIED 1", "Missing Raycap pre-actor application")
    for phase, at in ((1, 1), (2, 4)):
        require(frame_key(lines[at]) == (b"FLAGS", phase) and
                frame_key(lines[at+1]) == (b"CELLS", phase), "Incomplete pre-actor World")
    fields = world_fields(raw)
    values = [int.from_bytes(fields[k][-1], "little") for k in FLAGS+WORDS]
    require(not int(lines[2].split()[2+34]) & MASK_BITS and
            list(map(int, lines[4].split()[2:]+lines[5].split()[2:])) == values,
            "Pre-owned mask or changed pre-actor World")


def streams(run, count, game, mask, end=0, release=0, votes=None):
    """Compare every peer's subscribed projection, including the grant frame."""
    bit = 1 << ((mask.key-1) % 32)
    grant = None
    with ExitStack() as stack:
        peers = []
        for seat in range(1, 5):
            stream = stack.enter_context((run/f"peer-{seat}.log").open("rb"))
            header = [f"ID {seat}", "ROSTER 15", *(f"NAME {i} Player {i}" for i in range(1, 5)),
                      "GENERATIONS 1 2 3 4"]
            require(all(read_line(stream) == s.encode() for s in header), f"Wrong P{seat} roster")
            peers.append(stream)
        for t, row in frames(one_file(run, "*.world.log"), count):
            require(row["OWNERS"] == ["1", "2", "3", "4"] and row["STATE"][3] == "1"
                    and row["EXTRA"][0] == "12" and row["LIFE"] == ["0"]*5
                    and min(map(int, row["WORLD"][:2]+row["EXTRA"][4::5])) > 0,
                    f"Lost or dead seat at {t}")
            require(row["SCENE"] == [str(int(3 <= t < release))] and
                    row["EGATE"] == ["0"] and row["KEYS"][:4] == ["0"]*4,
                    f"Wrong scene, gate or controls at {t}")
            # Registration can close on the outgoing engine's final snapshot.
            require(t == end < count or {"FLAGS", "CELLS"} <= row.keys(), f"Missing World at {t}")
            if "CELLS" in row:
                owned = int(row["CELLS"][34]) & MASK_BITS
                if t <= end and owned and grant is None:
                    require(t >= 3, "Pre-owned mask")
                    grant = t
                require(owned == (bit if grant or t > end else 0), f"Wrong or lost mask at {t}")
            expected = []
            if t == 1 or t == end+1:
                level = mask.scene if t <= end else game.level
                suffix = "" if t <= end else "".join(f" {v}" for v in game.entry)
                expected.append(f"LEVEL {t} {level}{suffix}")
            expected.append(f"LIFE {t} 0 0")
            for kind in ("FLAGS", "CELLS", "MAXHP", "SCENE", "EGATE", "EXTRA", "KEYS",
                         "ACTIVE", "STATE", "WORLD"):
                if kind == "ACTIVE":
                    expected.append(f"ACTIVE {t} 15")
                elif kind in row:
                    expected.append(f"{kind} {t} "+" ".join(row[kind]))
            for line in expected:
                encoded = line.encode("ascii")
                for seat, stream in enumerate(peers, 1):
                    require(read_line(stream) == encoded, f"P{seat} disagrees at {t} on {line.split()[0]}")
            # The relay announces changes after flushing a paired WORLD.
            # Require all peers to see the same seat-by-seat accumulation.
            if votes is not None and peers[0].peek(1)[:1] == b"V":
                # SceneVotes.marker clears the ballot when route.first advances
                # past the last WORLD. announce can still use the outgoing
                # movie token until LEVEL end+1. This is not a fifth vote.
                if len(votes) == len(VOTE_MASKS) and t == end < count and release == end+1:
                    reset = f"VOTE {end} 1 15 0".encode("ascii")
                    require(all(read_line(peer) == reset for peer in peers), "Wrong exit vote reset")
                    continue
                require(3 <= t < release and len(votes) < len(VOTE_MASKS), "Unexpected vote status")
                status = f"VOTE {t} 1 15 {VOTE_MASKS[len(votes)]}".encode("ascii")
                require(all(read_line(peer) == status for peer in peers), f"Wrong peer vote at {t}")
                votes.append(t)
        require(all(not stream.read(1) for stream in peers), "Extra peer data")
    return grant


def saved(run, mask, end):
    game = committed(run)
    require(game.revision == 2 and game.previous == mask.scene and game.level.lower() == "raycap"
            and game.entry and game.visited == (game.previous, game.level), "Wrong committed route")
    info = host.recovery_report(run/"campaign.json", game)
    require(info.get("entry") == "primary" and info["tick"] is None and not info["pending_ledger"]
            and not info["completed"], "Not a clean map-entry recovery")
    raw = transfer(run, game, end)
    require(profiles.saved(game.level, raw)["masks"] == [mask.key], "Wrong durable mask")
    application(run, raw)
    return game, raw


def check_run(run, mask, count, restart=False, *, dialogue_vote=False):
    require(not dialogue_vote or (not restart and mask.scene == "Poloc_40"), "Wrong dialogue visit")
    require(dialogue_vote or not (run/"dialogue").exists(), "Unexpected dialogue evidence")
    paths = sorted(run.glob("*.trace"))
    require(len(paths) == (1 if restart else 2), "Missing Raycap handoff or unexpected visit")
    end = 0
    if not restart:
        proof = (run/"exit-proof.txt").read_text(encoding="ascii").lower().split()
        require(proof[1:] == [mask.scene.lower(), "raycap", "0"], "Missing natural exit proof")
        end = int(proof[0])
        require(3 < end <= count-60 and
                (run/"transition.txt").read_text().lower().split() == [str(end), "raycap"],
                "Short Raycap window or wrong transition")
    game, raw = saved(run, mask, end or None)
    recap, = parse_trace(paths[-1].read_bytes())
    require(recap["level"].lower() == "raycap" and not recap["boundary"], "Wrong Raycap visit")
    trace_token(paths[-1], "Raycap", OPENINGS["Raycap"], 52)
    clocks(paths[-1], game.level, end, count)
    lines = (run/"host.log").read_text(encoding="utf-8").splitlines()
    expected = [] if restart else [f"CAMPAIGN 1 {mask.scene} 1",
                                    f"Changing level {mask.scene} -> {game.level}"]
    expected += [f"CAMPAIGN 2 {game.level} {end+1}", "Session complete"]
    require([s for s in lines if s.startswith(("CAMPAIGN ", "Changing level ", "Session complete",
             "Team wipe", "Resuming "))] == expected, "Wrong supervisor sequence")
    if restart:
        streams(run, count, game, mask)
        return game, raw
    before = committed(run/"before")
    require(before.level == mask.scene and before.revision == 1 and before.entry is None and
            before.campaign_id == game.campaign_id and before.previous is None, "Not a fresh campaign")
    boundary, *entry = map(int, (run/"transition-entry.txt").read_text().split())
    require(boundary == end and validated_entry(entry) == game.entry and
            (run/"checkpoint-state.exit").read_bytes() == raw, "Changed departure or entry")
    clocks(paths[0], mask.scene, 0, end)
    release, edges = playback(paths[0], mask, end)
    votes = [] if dialogue_vote else None
    grant = streams(run, count, game, mask, end, release, votes)
    return game, raw, dict(receipt(paths[0], mask, end, grant, edges, release, votes), exit=end, arrival=end+1,
                           shared_ticks=count, raycap_ticks=count-end)


def audit(folder):
    folder = Path(folder)
    meta = json.loads((folder/"handoff.json").read_bytes(), object_pairs_hook=unique_fields)
    require(isinstance(meta, dict) and meta.get("version") == 1 and meta.get("mode") == "diagnostic-start" and
            type(meta.get("frames")) is int and 1 <= meta["frames"] <= 216000 and
            (folder/DIAGNOSTIC).is_file() and meta.get("scene") in SCENES and
            re.fullmatch("[0-9a-f]{64}", str(meta.get("host_sha256"))) and
            meta.get("rules_sha256") == digest(RULES) and meta.get("files") == inventory(folder),
            "Invalid diagnostic recording or changed inventory")
    mask = SCENES[meta["scene"]]
    dialogue_vote = meta.get("dialogue_vote", False)
    require(type(dialogue_vote) is bool, "Invalid dialogue mode")
    game, raw, report = check_run(folder/"play", mask, meta["frames"], dialogue_vote=dialogue_vote)
    fresh, replay = check_run(folder/"restart", mask, RESTART, True)
    require(fresh.snapshot == game.snapshot and replay == raw, "Restart used a different save")
    return dict(diagnostic=True, guardian_credit=False, scene=mask.scene, key=mask.key, players=4,
                script_signal=mask.signal, input="dialogue-vote" if dialogue_vote else "neutral",
                revision=game.revision, restart_ticks=RESTART, host_sha256=meta["host_sha256"], **report)


async def voting_peer(reader, writer, greeting, path, seat):
    """Vote on the next paired frame after the preceding seats' relay acknowledgment."""
    movie = turn = False
    scene = owned = None
    bit = 1 << ((SCENES["Poloc_40"].key-1) % 32)
    with path.open("xb") as out:
        out.write(greeting)
        while line := await reader.readline():
            out.write(line)
            if line.startswith(b"LEVEL "):
                movie = line.split() == [b"LEVEL", b"1", b"Poloc_40"]
            elif line.startswith(b"VOTE "):
                turn = line.split()[2:] == [b"1", b"15", str(VOTE_MASKS[seat-1]).encode()]
            elif line.startswith(b"SCENE "):
                _, tick, token = line.split()
                scene = tick if token == b"1" else None
            elif line.startswith(b"CELLS "):
                fields = line.split()
                owned = fields[1] if int(fields[2+34]) & MASK_BITS == bit else None
            elif movie and turn and line.startswith(b"WORLD ") and line.split()[1] == scene == owned:
                writer.write(b"SKIP "+scene+b" 1\n")
                await writer.drain()
                # This socket never votes again, including on Raycap.
                while data := await reader.read(65536):
                    out.write(data)
                return


async def session(scratch, run, mask, count, dialogue_vote=False):
    args = SimpleNamespace(bind="127.0.0.1", port=0, players=4, capacity=4, persistent=True,
                           campaign=run/"campaign.json", level=mask.scene, rules=RULES,
                           frames=count, trace_dir=run, record_world=True, pause_budget=15)
    closed = asyncio.Event()
    engine = asyncio.create_task(host.session(scratch, args, closed))
    peers, tasks = [], [engine]
    try:
        while not args.port:
            if engine.done():
                await engine
                raise RuntimeError("Host stopped before READY")
            await asyncio.sleep(.02)
        for seat in range(1, 5):
            reader, writer = await asyncio.open_connection(args.bind, args.port)
            writer.write(b"JOIN\n")
            await writer.drain()
            greeting = await reader.readline()
            peers.append((reader, writer, greeting))
            require(greeting == b"ID %d\n" % seat, f"Wrong P{seat} greeting")
        for seat, (reader, writer, greeting) in enumerate(peers, 1):
            writer.write(SUBSCRIBE+b"FLAGS\nCELLS\n"+(b"VOTES\n" if dialogue_vote else b""))
            await writer.drain()
            path = run/f"peer-{seat}.log"
            job = (voting_peer(reader, writer, greeting, path, seat) if dialogue_vote
                   else receive(reader, greeting, path))
            tasks.append(asyncio.create_task(job))
        tasks.append(asyncio.create_task(pump(peers)))
        await asyncio.gather(*tasks)
    finally:
        closed.set()
        for task in tasks:
            if not task.done():
                task.cancel()
        await asyncio.gather(*tasks, return_exceptions=True)
        for _, writer, _ in peers:
            writer.close()
        await asyncio.gather(*(w.wait_closed() for _, w, _ in peers), return_exceptions=True)


def capture(run, mask, count, dialogue_vote=False):
    original = host.next_map

    def observe(root, route, permission=None):
        # Preserve evidence consumed by next_map and Checkpoints.change_map.
        before = run/"before"
        before.mkdir()
        for name in ("campaign.json", "campaign.json.recovery"):
            shutil.copyfile(run/name, before/name)
        for name in ("exit-proof.txt", "transition.txt", "transition-entry.txt", "checkpoint-state.exit"):
            if (root/name).is_file():
                shutil.copyfile(root/name, run/name)
        return original(root, route, permission)

    clean = {k: v for k, v in os.environ.items() if not k.upper().startswith(("OSO_", "R2_"))}
    with tempfile.TemporaryDirectory(prefix="oso-mask-") as tmp:
        scratch = Path(tmp)
        for key in ("USERPROFILE", "HOME", "APPDATA", "LOCALAPPDATA", "TMP", "TEMP", "TMPDIR"):
            clean[key] = tmp
        watch = [mask.controller[1], mask.partner[1]]
        if mask.scene == "Poloc_40":
            watch.append(FOURTH_SPEAKER[0])
        clean.update(OSO_ENTRY_TRACE="1", OSO_PROFILE=str(scratch/"profile"),
                     OSO_AI_WATCH=",".join(map(str, watch)))
        with ExitStack() as stack, patch.dict(os.environ, clean, clear=True), patch.object(host, "next_map", observe), \
                host.campaign_writer(run/"campaign.json"), \
                (run/"host.log").open("x", encoding="utf-8") as log, redirect_stdout(log):
            if dialogue_vote:
                from qa.guide_guests import observe_votes
                dialogue = run/"dialogue"
                dialogue.mkdir()
                accepted = stack.enter_context((dialogue/"accepted.log").open("x", encoding="ascii"))
                stack.enter_context(observe_votes(accepted))
            try:
                asyncio.run(asyncio.wait_for(session(scratch, run, mask, count, dialogue_vote), 180+count/20))
            finally:
                for name in (*FORBIDDEN, "checkpoint.log", "entry-update.log", "checkpoint-state.entry"):
                    if (scratch/name).is_file():
                        target = dialogue if dialogue_vote and name == "skip-applied.txt" else run
                        shutil.copyfile(scratch/name, target/name)


def partial_report(play, mask, count, dialogue_vote=False):
    """Report where a bounded run stopped without promoting it to a receipt."""
    src = one_file(play, "*.trace")
    clocks(src, mask.scene, 0, count)
    release, edges = playback(src, mask, count, partial=True)
    votes = [] if dialogue_vote else None
    grant = streams(play, count, None, mask, count, release, votes)
    ai = calls(src, mask)
    if dialogue_vote:
        ai["vote_status_ticks"] = votes
    if mask.scene == "Poloc_40":
        # Captions 314..320 issue /e5: (DSG 9) before /e4: (custom bit 29).
        # Only I3 rule 1 polls held action 0x199224. I3 alone also covers
        # ordinary timed captions; older recordings did not watch this actor.
        since = None
        for tick, edge in edges:
            if edge[:4] == (*FOURTH_SPEAKER, 0):
                since = tick if edge[4:] == (2, 3) else None
        held = ai["buttons"].get(HELD)
        ai["dialogue_since"] = since
        ai["held_action_wait_observed"] = bool(since and held and held["last"] == count
                                               and (count, HELD) not in ai["answers"])
    return dict(scene=mask.scene, script_signal=mask.signal, key=mask.key, shared_ticks=count,
                scene_active=release > count, first_mask_tick=grant, **ai)


def record(mask, count, dialogue_vote=False):
    require(not dialogue_vote or mask.scene == "Poloc_40", "Dialogue vote requires Poloc_40")
    profiles.scene_script(profiles.image(profiles.levels(), mask.scene), mask)
    binary, rules = digest(EXE), digest(RULES)
    base = ROOT/"buildlogs/evidence"
    base.mkdir(parents=True, exist_ok=True)
    folder = Path(tempfile.mkdtemp(prefix=f"diagnostic-mask-{mask.scene}-", dir=base))
    print("Mask evidence", folder, flush=True)
    (folder/DIAGNOSTIC).write_text(f"Direct {mask.scene} start; no guardian credit.\n", encoding="ascii")
    play, restart = folder/"play", folder/"restart"
    play.mkdir()
    capture(play, mask, count, dialogue_vote)
    if not (play/"exit-proof.txt").is_file():
        print("Incomplete observations", json.dumps(partial_report(play, mask, count, dialogue_vote)), flush=True)
        raise ValueError(f"No natural Raycap exit in {count} ticks")
    check_run(play, mask, count, dialogue_vote=dialogue_vote)
    restart.mkdir()
    for path in play.glob("campaign.json*"):
        if not path.name.endswith(".lock"):
            require(path.is_file() and not path.is_symlink(), "Invalid campaign companion")
            shutil.copyfile(path, restart/path.name)
    capture(restart, mask, RESTART)
    require((binary, rules) == (digest(EXE), digest(RULES)), "Host or rules changed")
    meta = dict(version=1, mode="diagnostic-start", scene=mask.scene, frames=count, dialogue_vote=dialogue_vote,
                host_sha256=binary, rules_sha256=rules, files=inventory(folder))
    (folder/"handoff.json").write_text(json.dumps(meta, indent=2), encoding="ascii")
    return audit(folder)


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--audit", type=Path, help="Recheck a recording offline")
    mode.add_argument("--record", action="store_true", help="Use the already-built Windows host")
    parser.add_argument("--scene", choices=(*SCENES, "all"))
    parser.add_argument("--dialogue-vote", action="store_true", help="Vote once per seat on Poloc_40 dialogue")
    parser.add_argument("--frames", type=int, help="Total Poloc + Raycap budget per scene (default 9000)")
    args = parser.parse_args(argv)
    if args.dialogue_vote and (not args.record or args.scene != "Poloc_40"):
        parser.error("--dialogue-vote requires --record --scene Poloc_40")
    if args.audit and (args.scene or args.frames is not None):
        parser.error("--scene and --frames require --record")
    if args.record and (os.name != "nt" or not args.scene):
        parser.error("--record requires Windows and --scene")
    if args.frames is not None and not 1 <= args.frames <= 216000:
        parser.error("--frames must be 1..216000")
    selected = SCENES if args.scene == "all" else [args.scene]
    status = 0
    for scene in selected:
        try:
            result = audit(args.audit) if args.audit else record(SCENES[scene], args.frames or 9000, args.dialogue_vote)
            print("PASS diagnostic mask handoff", json.dumps(result), flush=True)
        except (OSError, RuntimeError, ValueError, KeyError, TypeError, asyncio.TimeoutError) as exc:
            print(f"NOT VERIFIED {scene or args.audit}: {exc}", file=sys.stderr, flush=True)
            status = 1
    return status


if __name__ == "__main__":
    sys.exit(main())
