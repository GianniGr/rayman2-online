"""Four independent sockets from a blank Story slot to the first Mapmonde visit.

python -B -m qa.new_game_route --record
python -B -m qa.new_game_route --record --party-slide
python -B -m qa.new_game_route --audit CAPTURE
python -B -m campaign.hub_resume_probe CAPTURE --roundtrip CAPTURE

No staged entry or checkpoint. The first player leads through Jail_20 and
the second plays the Learn_10 rescue route. The optional party slide sends
the route on all four sockets and requires each native descent to succeed.
"""
import argparse
import asyncio
import json
from pathlib import Path
import shutil
import tempfile
from unittest.mock import patch

from abilities import early_route as early
from campaign import check_learn_hub as hub
from campaign.compile_events import require
from net import host
from qa import new_game_checkpoint as proof
from qa.hub_destination import saved
from qa.parallel_live import ROOT, HOST, host_hash


MAPS = ("jail_10", "jail_20", "learn_10", "mapmonde")


async def record(party_slide=False, *, players=4, traversal=early.Traversal):
    from qa.guide_guests import observe_votes

    require(players in (2, 3, 4) and (players == 4 or not party_slide), "Wrong Story party")
    base = ROOT/"buildlogs/evidence"
    base.mkdir(exist_ok=True, parents=True)
    prefix = "new-game-" if players == 4 else f"new-game-{players}p-"
    folder = Path(tempfile.mkdtemp(prefix=prefix, dir=base))
    print("Evidence", folder, flush=True)
    digest = host_hash(HOST)
    args = host.parse_args(["--story", "--players", str(players), "--capacity", str(players),
                            "--bind", "127.0.0.1", "--port", "0", "--campaign",
                            str(folder/"campaign.json"), "--record-world",
                            "--trace-dir", str(folder), "--stop-file", str(folder/"stop")])
    original, session, environment = host.next_map, host.session, host.engine_environment
    trace = host.engine_trace

    def watch_visit(env, box, level, rules, trace_dir):
        if level.lower() == "jail_20":
            env["OSO_AI_WATCH"] = "18,13,22"
        return trace(env, box, level, rules, trace_dir)

    def watch(*a, **kw):
        env = environment(*a, **kw)
        # Keep the six-page departure and the first rescue's scripted
        # walker in the same recording, including a stalled approach.
        env["OSO_AI_WATCH"] = "55,57,58,78,79,80,81,82"
        env["OSO_GUIDE_WATCH"] = str(folder/"guide.log")
        if players != 4:
            env["OSO_INPUT_AUDIT"] = str(folder)
        return env

    def retain(box, dest):
        for name in ("exit-proof.txt", "transition.txt", "transition-entry.txt", "checkpoint-state.exit",
                     "collectibles.exit", "checkpoint.log", "checkpoint.txt", "checkpoint-state.bin",
                     "skip-applied.txt", "skip.txt", "campaign.log"):
            if (box/name).is_file() and not (dest/name).exists():
                shutil.copyfile(box/name, dest/name)

    async def capture(box, options, closed):
        try:
            if players != 4:
                with patch.dict("os.environ", OSO_INPUT_AUDIT=str(folder)):
                    return await session(box, options, closed)
            return await session(box, options, closed)
        finally:
            # Preserve the last attempted visit even on a timeout. It
            # cannot substitute for a departure or overwrite its receipts.
            tail = folder/"last-visit"
            tail.mkdir()
            retain(box, tail)

    def departure(box, route, *a, **kw):
        source = route.level.lower()
        require(source in MAPS[:-1], "Unexpected departure")
        dest = folder if source == "learn_10" else folder/source
        if dest != folder:
            dest.mkdir()
        retain(box, dest)
        if players != 4:
            shutil.copyfile(folder/"campaign.json", dest/"campaign.before.json")
        return original(box, route, *a, **kw)

    with patch.object(host, "next_map", departure), patch.object(host, "session", capture), \
            patch.object(host, "engine_environment", watch), patch.object(host, "engine_trace", watch_visit), \
            (folder/"accepted.log").open("x", encoding="ascii") as votes, observe_votes(votes):
        engine = asyncio.create_task(host.run(args))
        party = traversal(engine, [])
        try:
            summary = await party.drive(args, folder, False, dialogue=True, p2_rescue=True,
                                         second_cage=True, five_lums=True, long_run=True,
                                         party_slide=party_slide)
        finally:
            (folder/"stop").touch()
            for task in party.tasks:
                task.cancel()
            await asyncio.gather(*party.tasks, return_exceptions=True)
            await asyncio.gather(*(p.client.close() for p in party.peers), return_exceptions=True)
            await engine
    require(host_hash(HOST) == digest, "Host changed during run")
    summary.update(host_sha256=digest, new_game=True, synthetic=False, jail_departure=18)
    (folder/"traversal.json").write_text(json.dumps(summary, indent=2, allow_nan=False))
    print("Stopped", summary["stop"], summary["shared_ticks"], flush=True)
    return folder


def controls(frames, summary, rewards, lums):
    """Replay the adaptive driver against the agreed samples, not simulated positions."""
    pilot = early.Pilot(dialogue=True, revision=summary["revision"], p2_rescue=True,
                        cage_lum=True, second_cage=True)
    for tick, level, scene, xyz, held, sent in frames:
        expected = ((0,)*4 if tick >= summary["rescue"] else
                    pilot.controls(level, scene, xyz, False, rewards.get(tick), lums.get(tick)))
        if summary.get("party_slide") and level == "jail_20":
            expected = (expected[0],)*4
        require(not pilot.stop and list(expected) == sent, f"Unexpected New Game controls at {tick}")
    require(pilot.p2_active and pilot.page == 9, "No native guide handoff to P2")


def dialogue(path, start, end):
    """A speaker can consume all six presses while the movie misses replies."""
    presses, replies, consumed, requests = [], [], [], []
    with path.with_suffix(".trace.ai").open(encoding="ascii") as stream:
        for line in stream:
            level, frame, actor, rule, operation, value = line.split()
            tick = int(frame)
            if tick < start:
                continue
            require(level == "Learn_10" and tick <= end, "Wrong rescue AI clock")
            if (actor, rule, operation, value) == ("58", "1", "eCond_PressedBut", "1"):
                presses.append(tick)
            elif (actor, rule, operation, value) == ("58", "2", "eProc_ChangeOneCustomBit", "-1"):
                replies.append(tick)
            elif (actor, rule, operation, value) == ("57", "3", "eCond_IsCustomBitSet", "1"):
                consumed.append(tick)
            elif operation in ("eProc_ChangeMap", "eProc_ChangeMapNoAutosave"):
                requests.append((tick, actor, rule, operation, value))
    require(len(presses) == len(consumed) == 6 and
            all(press < reply <= ack < following and reply in replies
                for press, reply, ack, following in zip(presses, [p+1 for p in presses],
                                                         consumed, presses[1:]+[end])),
            "Missing or overlapping rescue acknowledgments")
    require(requests == [(end, "55", "1", "eProc_ChangeMap", "-1")],
            "Missing controller 55 departure")
    return dict(presses=presses, consumed=consumed, request=end)


def audit(folder, *, require_slide=False):
    summary = json.loads((folder/"traversal.json").read_bytes())
    slide = summary.get("party_slide", False)
    require(type(slide) is bool and (slide or not require_slide), "Missing four-seat slide attempt")
    require(summary.get("new_game") is True and summary["stop"] == "transfer" and not hub.synthetic(folder)
            and all(summary[k] is True for k in ("dialogue", "p2_rescue", "cage_lum", "second_cage"))
            and not any(summary.get(k) for k in ("learn_entry", "resume", "camera_bypass", "follow", "synthetic"))
            and not (folder/"cage-start.json").exists(), "Not an uninterrupted New Game")
    frames, starts, visits, learn = proof.timeline(folder, summary, (*proof.ROUTE, "Mapmonde"), 1)
    path, clock, paired = learn
    require(not any(row.startswith(("RESTORE ", "REJECT ", "REVISIT "))
                    for row in (folder/"checkpoint.log").read_text().splitlines()),
            "Unexpected Learn_10 restore")
    if not visits[1]["departure"]:
        early.observe(folder, require_exit=True, require_party=slide)
    status = hub.transfer(visits, frames, summary, clock)
    require(status["path"] == "cinematic" and summary["arrival"] == starts[3] and
            len(summary["votes"]) == 4 and all(v.count(status["scene"]) == 1 for v in summary["votes"]),
            "Missing shared ending")
    rewards, lums = (early.read_receipts(folder/name) for name in ("rewards.jsonl", "lum.jsonl"))
    snapshots = {starts[i+1]: (folder/name/"checkpoint-state.exit").read_bytes()
                 for i, name in enumerate(MAPS[:2])}
    snapshots[starts[3]] = (folder/"checkpoint-state.exit").read_bytes()
    owners, _, _ = proof.party(folder, frames, rewards, snapshots, lums=lums)
    require(rewards.keys() == lums.keys() and min(rewards) == starts[2] and
            max(rewards) in (starts[3]-1, starts[3]-2), "Wrong Learn_10 inventory interval")
    controls(frames, summary, rewards, lums)
    tutorial = early.tutorial(frames[starts[2]-1:starts[3]-1],
                              [line.split() for line in path.read_text().splitlines()],
                              summary["votes"], p2_rescue=True)
    with (folder/"rewards.jsonl").open() as receipts:
        grants = early.reward_receipt(receipts, allow_second=True)
    local = {w: n for n, w in paired.items()}
    movie = status["playback"][-1]
    require(movie["actor"] == 57, "Wrong first-rescue movie")
    spoken = dialogue(path, movie["tick"], local[status["exit_tick"]])
    require(grants["before"] == 0 and grants["final"] == 2 and summary["rescue"] == grants["second"]
            and [r.split()[2:] for r in clock if r.startswith("CAGE_GRANT ")] == [
                [str(local[grants["grant"]]), "78", "840", "0", "128", "0", "1"],
                [str(local[grants["second"]]), "64", "841", "128", "384", "1", "2"]],
            "Incorrect native cage grants")
    for actor, grant in ((78, grants["grant"]), (64, grants["second"])):
        proof.rescue(learn, visits[2], frames, grant, actor, shared=True)
    contacts = early.fixed_lum_contacts(path.with_suffix(".credit.log").read_text().splitlines(),
                                       {local[t]: values for t, values in lums.items()})
    require(contacts.keys() == early.LEARN_LUM_KEYS.keys() and
            local[grants["grant"]] < min(contacts.values()) <= max(contacts.values()) < local[grants["second"]],
            "Missing P2 Lum contacts")
    game, *_ = saved(folder)
    require(tuple(s.lower() for s in game.visited) == MAPS and game.revision == 4, "Wrong saved route")
    return dict(starts=starts, shared_ticks=len(frames), owners=owners, grants=grants,
                 tutorial=tutorial, dialogue=spoken, exit_tick=status["exit_tick"], new_game=True,
                native_contacts=contacts, scene=status["scene"], save=hub.saved_hub(folder, status),
                 party_slide=slide, jail_departure=visits[1]["departure"])


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    mode = cli.add_mutually_exclusive_group(required=True)
    mode.add_argument("--record", action="store_true")
    mode.add_argument("--audit", type=Path)
    cli.add_argument("--party-slide", action="store_true", help="Require all four controlled descents")
    args = cli.parse_args()
    folder = args.audit or asyncio.run(record(args.party_slide))
    print("PASS New Game to Mapmonde", json.dumps(audit(folder, require_slide=args.party_slide)))
