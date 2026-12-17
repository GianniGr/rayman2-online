"""Offline New Game -> earned upper CP2 -> separate cinematic hub run.

python -B -m qa.new_game_checkpoint buildlogs/evidence/new-game-esbjrodl buildlogs/evidence/upper-scene-lvgen_ta

The first recorder retained the campaign generations and MARKER_SAVE, not
the Learn_10 scratch checkpoint.log. Never manufacture a CAPTURE receipt or
splice the two overlapping wire timelines.
"""
import argparse
import hashlib
import json
import math
from pathlib import Path

from abilities import early_route as early
from abilities.early_route_resume import align, level_clocks
from abilities.jail_route import audit_slide
from campaign import check_learn_hub as hub
from campaign.check_guide import conversations
from campaign.compile_events import parse_trace, require
from campaign.upper_scene_probe import approach
from net.campaign import Campaign
from net.checkpoints import registered_awards, registered_world, valid_entry, weighted_items
from net.progress import Progress, _load
from qa import cage_restart, hub_controls, hub_destination, marker_receipt
from qa.cage_persistence import ROUTE
from qa.checkpoint_live import world_fields
from qa.progress_events import FLAGS, WORDS


# Pin the complete original slot, including coordinates and non-inventory
# state. A mutually consistent replacement and new manifest are not evidence.
UPPER = "39030015ef9446943e273857a5b1a44a9587512f329fddd73aaad5d706f317cb"


def inventory(state):
    fields = world_fields(state)
    return [int.from_bytes(fields[k][-1], "little") for k in FLAGS+WORDS]


def positions(row):
    coords = list(map(float, row.split()[3:]))
    require(len(coords) == 12, "Expected four saved positions")
    return [coords[i:i+3] for i in range(0, 12, 3)]


def cage_generations(slot, grant):
    """Verify both complete generations and the reserve written by that format."""
    cage = _load(slot.backup, "Learn_10")
    upper = _load(slot.path, "Learn_10")
    sealed = slot._earned_record("Learn_10")
    require(cage and upper and grant == cage[0] < upper[0]
            and registered_awards(cage[2]) == registered_awards(upper[2]) == {840}
            and weighted_items(cage[2]) == set() and weighted_items(upper[2]) == hub_destination.AWARDS,
            "Lost earned checkpoint continuity")
    # Legacy runs sealed the first rescue. OSC8 refreshes the reserve when
    # the five Lum items arrive even though the rescue bits have not changed.
    formats = cage[2][:4], upper[2][:4]
    require((formats == (b"OSC5", b"OSC7") and sealed == cage) or
            (formats == (b"OSC8", b"OSC8") and sealed == upper),
            "Mismatched Learn_10 reserve")
    return cage, upper


def handoff(checkpoint, source):
    paths, record, manifest = cage_restart.inputs(checkpoint, 4, False)
    tick, row, state, raw = record
    require(tick == 20449 and hashlib.sha256(raw).hexdigest() == UPPER and
            registered_world(state) and registered_awards(state) == {840} and
            weighted_items(state) == hub_destination.AWARDS, "Changed upper checkpoint")
    require(len(paths) == 6 and manifest["revision"] == 3 and
            json.loads((source/"cage-start.json").read_bytes()) == manifest,
            "Wrong staged checkpoint inventory")
    for path in paths:
        # The campaign JSON itself advances to revision 4 at the EXIT.
        if path.name != "campaign.json":
            require((source/path.name).read_bytes() == path.read_bytes(), "Changed staged "+path.name)
    require((source/"checkpoint.txt").read_bytes() == row and
            (source/"checkpoint-state.bin").read_bytes() == state, "Changed native restore pair")
    require((source/"checkpoint.log").read_text().splitlines() ==
            ["OPENING Learn_10 RELEASE", "RESTORE "+row.decode("ascii").strip()+" WIPE"],
            "Missing or ambiguous upper restore")
    return record


def timeline(folder, summary, levels, start, *, players=4):
    """Bind each process to its own native clock and exact wire interval."""
    require(players in (2, 3, 4), "Wrong party size")
    frames = list(map(json.loads, (folder/"frames.jsonl").read_text().splitlines()))
    require(frames and frames[-1][0] == summary["shared_ticks"] and
            all(t == start+i for i, (t, *_) in enumerate(frames)), "Broken party timeline")
    starts = [t for i, (t, name, *_) in enumerate(frames) if not i or frames[i-1][1] != name]
    paths = sorted(folder.glob("*.trace"))
    require(len(paths) == len(levels) and tuple(frames[t-start][1] for t in starts) ==
            tuple(name.lower() for name in levels) and
            set(folder.glob("*.interaction.log")) == {p.with_suffix(".interaction.log") for p in paths},
            "Wrong route or additional native process")
    visits = []
    for i, (path, name, first) in enumerate(zip(paths, levels, starts)):
        visit, = parse_trace(path.read_bytes())
        require(visit["level"] == name and visit["rows"], "Missing native "+name)
        visits.append(visit)
        last = starts[i+1]-1 if i+1 < len(starts) else frames[-1][0]
        rows = path.with_suffix(".interaction.log").read_text().splitlines()
        clocks = [r.split() for r in rows if r.startswith("LEVEL ")]
        native = int(clocks[0][2]) if clocks and start > 1 and not i else 1
        require(native > 0 and len(clocks) >= last-first+1 and all(
            r == ["LEVEL", str(first+j), str(native+j), name] for j, r in enumerate(clocks)),
            "Broken native clock in "+name)
        if name == "Learn_10":
            learn = path, rows, level_clocks(rows, first, last)
        else:
            require(not any(r.startswith("CAGE_") for r in rows), "Cage outside Learn_10")
        if i+1 == len(starts):
            require(visit["boundary"] is None, "Unexpected final boundary")
            continue
        target = levels[i+1].lower()
        box = folder if name == "Learn_10" else folder/name.lower()
        require(int(clocks[-1][1]) == last and visit["boundary"] ==
                dict(tick=last, event="EXIT", target=target, group=0) and
                (box/"transition.txt").read_text().split() == [str(last), target] and
                (box/"exit-proof.txt").read_text().split() == [str(last), name, target, "0"] and
                valid_entry((box/"checkpoint-state.exit").read_bytes(), levels[i+1], last),
                "Unconfirmed native departure from "+name)
    tokens = [s for i, (_, _, s, *_) in enumerate(frames) if s and (not i or frames[i-1][2] != s)]
    require(tokens and summary["votes"] == [tokens]*players, "Missing or repeated party votes")
    return frames, starts, visits, learn


def rescue(learn, visit, frames, grant, actor, *, shared=False):
    """Check the two P2 impacts and the full break on the original LEVEL clock."""
    path, rows, clocks = learn
    hits = [(t, key[5:]) for _, t, key in visit["rows"] if key[1:5] == (actor, 27, 36, 0)]
    require([edge for _, edge in hits] == [(1, 2), (2, 6), (6, 2), (2, 5),
            (5, 3), (3, 7), (7, 8), (8, 4)], "Missing native cage break")
    wound, award = hits[3][0], hits[4][0]
    require(hits[0][0] == hits[1][0] < hits[2][0] < wound < award and
            all(t == award for t, _ in hits[4:]) and clocks.get(award) == grant,
            "Grant outside native break")
    data = "840 0 128 0 1" if actor == 78 else "841 128 384 1 2"
    awards = [r for r in rows if r.startswith(("CAGE_GRANT ", "CAGE_REPEAT "))]
    if shared:
        require([r.split()[3] for r in awards] == ["78", "64"] and
                all(r.startswith("CAGE_GRANT ") for r in awards), "Unexpected shared grant order")
        awards = [r for r in awards if r.split()[3] == str(actor)]
    require(awards ==
            [f"CAGE_GRANT Learn_10 {award} {actor} {data}"], "Wrong native cage grant")
    rules = [r.split() for r in rows if r.startswith("CAGE_RULE ") and r.split()[3] == str(actor)]
    require(all(len(r) == 8 and r[1] == "Learn_10" and int(r[2]) in clocks for r in rules) and
            all(int(a[2]) <= int(b[2]) and a[5] == b[4] for a, b in zip(rules, rules[1:])) and
            [r for r in rules if r[4] != r[5]] == [
        f"CAGE_RULE Learn_10 {t} {actor} {change}".split()
        for t, change in ((hits[0][0], "1 6 0 0"), (hits[2][0], "6 2 0 1"),
                          (wound, "2 5 2 1"), (award, "5 4 2 0"))], "Wrong cage reaction or owner")
    pending, reads, fire = None, [], []
    for line in path.with_suffix(".impact.log").read_text().splitlines():
        event = line.split()
        if event[3] != str(actor):
            continue
        tick = int(event[2])
        require(event[:2] == ["IMPACT", "Learn_10"] and tick in clocks and
                event[4:6] == ["27", "36"] and event[7:] == ["10", "2", "1"], "Wrong P2 impact")
        if event[6] == "CWRITE":
            require(pending in (None, tick), "Overlapping cage impacts")
            pending = tick
        else:
            require(event[6] == "CREAD" and pending and 0 <= tick-pending <= 4, "Stale cage impact")
            shots = [t for t, level, scene, _, held, _ in frames if level == "learn_10" and
                     not scene and 0 <= clocks[pending]-t <= 120 and held[1] & early.FIRE]
            require(shots and (not reads or shots[-1] > clocks[reads[-1]]), "Missing applied P2 fire")
            fire.append(shots[-1])
            reads.append(tick)
            pending = None
    require(reads == [wound, award] and pending is None, "Missing paired cage impacts")
    return fire


def marker(life, history, record):
    """The trigger keeps its live position; the other seats use its prior support."""
    tick, row, _, _ = record
    receipts = [r.split() for r in life if r.startswith("MARKER_SAVE ")]
    require(len(receipts) == 1 and len(receipts[0]) == 13, "Missing or ambiguous MARKER_SAVE")
    receipt = receipts[0]
    mask, players = marker_receipt.party(history[tick])
    item, = [v.split(b",") for v in history[tick][b"WORLD"][4:] if v.startswith(b"65,")]
    anchor, prior = list(map(float, receipt[7:10])), list(map(float, receipt[10:]))
    require(receipt[:7] == ["MARKER_SAVE", "Learn_10", str(tick), "65", "2", "15", "0"] and
            mask == 15 and item[1:3] == [b"GenCheckpoint", b"CHR_CheckP"] and
            math.dist(anchor, list(map(float, item[6:9]))) < .001 and
            math.dist(anchor, players[2]) <= 1.50001 and
            positions(row) == [prior, list(players[2]), prior, prior] and
            marker_receipt.traversed(history, tick, 2, prior, False), "Unverified P2 marker landing")


def party(folder, frames, rewards, snapshots, *, lums=None, checkpoint=None):
    """Match both recordings to their own host. Only native EXIT can lack World arrays."""
    world, = folder.glob("*.world.log")
    owners, history, host_lums = None, {}, {}
    with world.open("rb") as stream:
        host = hub_destination.host_frames(stream, frames[0][0], frames[-1][0])
        for i, (t, level, scene, xyz, held, sent) in enumerate(frames):
            f = next(host, None)
            require(f, f"Missing host frame at {t}")
            state, extra = f[b"STATE"], f[b"EXTRA"]
            points = [list(map(float, p)) for p in (state[:3], state[4:7], extra[1:4], extra[6:9])]
            owners = owners or list(map(int, f[b"OWNERS"]))
            require(len(owners) == len(set(owners)) == 4 and min(owners) > 0 and
                    list(map(int, f[b"OWNERS"])) == owners and state[3] == b"1" and extra[0] == b"12" and
                    f[b"LIFE"][0] == b"0" and xyz == points and int(f[b"SCENE"][0]) == scene and
                    list(map(int, f[b"KEYS"][:4])) == held and len(sent) == 4, f"Party mismatch at {t}")
            if checkpoint and checkpoint-89 <= t <= checkpoint:
                history[t] = f
            if b"FLAGS" not in f and b"CELLS" not in f:
                require(i+1 < len(frames) and frames[i+1][1] != level and t not in rewards,
                        "Missing in-visit inventory")
                continue
            flags, cells = list(map(int, f[b"FLAGS"])), list(map(int, f[b"CELLS"]))
            if t in snapshots:
                require(flags+cells == inventory(snapshots[t]), f"Saved World differs at {t}")
            if level == "learn_10":
                require(rewards.get(t) == [flags[3], cells[26]] and not cells[35] & 4096,
                        f"Host rescue mismatch at {t}")
                lum = [flags[2], cells[43], cells[36]]
                host_lums[t] = lum
                if lums is None:
                    require(lum[:2] == [4, 16252928], "Lost restored Lums")
                n = bin(cells[43]).count("1")
                require(list(map(int, f[b"CREDIT"])) == [n, 0, n or -1], "Wrong host Lum credit")
            elif level == "mapmonde":
                hub_destination.inventory(flags[3], cells)
            else:
                require(flags[2:4] == [255, 0] and not (cells[26] or cells[43] or cells[35] & 4096),
                        "Pre-owned Learn_10 progress in Jail")
    require(lums is None or lums == host_lums, "Host and peer Lum receipts differ")
    return owners, history, host_lums


def fresh(folder, record):
    summary = json.loads((folder/"traversal.json").read_bytes())
    require(all(summary[k] is True for k in ("new_game", "dialogue", "p2_rescue", "cage_lum",
                                             "second_cage", "long_run")) and
            all(summary[k] is False for k in ("learn_entry", "follow", "camera_bypass")) and
            summary.get("synthetic", False) is False and not summary.get("resume") and
            summary["rescue"] is summary["arrival"] is None and summary["stop"] == "second cage attack unconfirmed"
            and not (folder/"cage-start.json").exists(), "Not the fresh New Game attempt")
    if (folder/"checkpoint.log").exists():
        actions = (folder/"checkpoint.log").read_text().splitlines()
        require(actions[:1] == ["ENTRY Learn_10 PLAYER"] and not any(
            r.startswith(("RESTORE ", "REJECT ", "ENTRY ", "REVISIT ")) for r in actions[1:]),
            "Conflicting Learn_10 entry")
    frames, starts, visits, learn = timeline(folder, summary, ROUTE, 1)
    path, _, clocks = learn
    _, jail, first = starts
    require((folder/"jail_20/checkpoint.log").read_text().splitlines() == ["ENTRY Jail_20 PLAYER"]
            and not (folder/"jail_10/checkpoint.log").exists() and
            list(visits[0]["automatic"].values()) == [("SCENE", 15, 1)] and
            list(visits[1]["automatic"].values()) == [("SCENE", 15, jail), ("END_SCENE", 15, jail)] and
            list(visits[2]["applied"].values()) == [("SCENE", 3, first), ("END_SCENE", 3, first)],
            "Unexpected entry or opening sequence")
    release, = [t for line, t, _ in visits[1]["rows"]
                if visits[1]["automatic"].get(line) == ("END_SCENE", 15, jail)]
    grille, = [t for _, t, k in visits[1]["rows"] if k[1:] == (28, 17, 21, 0, 2, 3)]
    pipe, = [t for _, t, k in visits[1]["rows"] if k[1:6] == (18, 13, 14, 0, 3) and k[6] in (4, 5)]
    slide = audit_slide(sorted(folder.glob("*.trace"))[1], release, first-1)[0]
    require(release < grille < pipe and any(f[4][0] & early.FIRE for f in frames[jail+release-2:jail+grille-1])
            and slide["status"] == "reached pipe end" and slide["arrival"] <= jail+pipe-1,
            "Missing P1 grille or pipe traversal")
    rewards, lums = (early.read_receipts(folder/name) for name in ("rewards.jsonl", "lum.jsonl"))
    require(list(rewards) == list(lums) == list(range(first, len(frames)+1)), "Incomplete peer inventory")
    with (folder/"rewards.jsonl").open() as receipts:
        grant = early.reward_receipt(receipts, allow_second=True)
    at = grant["grant"]
    require(grant["before"] == 0 and "second" not in grant and all(
        v == ([0, 0] if t < at else [1, 128]) for t, v in rewards.items()), "Wrong original rescue")
    tutorial = early.tutorial(frames[first-1:], [r.split() for r in path.read_text().splitlines()],
                              summary["votes"], p2_rescue=True)
    guides = early.guide_votes(conversations(visits[-1], frames[first-1:]), summary["votes"], frames[first-1:], True)
    fire = rescue(learn, visits[-1], frames, at, 78)
    require(len(guides) == 3 and tutorial["release"] < fire[0], "Missing guide handoff")
    pilot = early.Pilot(dialogue=True, revision=summary["revision"], p2_rescue=True, second_cage=True)
    for t, level, scene, xyz, _, sent in frames:
        require(not pilot.stop and list(pilot.controls(level, scene, xyz, False, rewards.get(t), lums.get(t))) == sent
                and pilot.p2_active == (t >= tutorial["release"]), f"Changed New Game controls at {t}")
    require(pilot.stop == summary["stop"], "Unconfirmed end of first attempt")
    tick = record[0]
    contacts = early.fixed_lum_contacts(align(clocks, path.with_suffix(".credit.log").read_text().splitlines()), lums)
    require(contacts.keys() == early.LEARN_LUM_KEYS.keys() and
            early.lum_receipt(lums, at, onward=True)["hit"] == contacts[81] and
            at < min(contacts.values()) <= max(contacts.values()) < tick < len(frames),
            "Missing five P2 contacts before the upper save")
    slot = Progress.for_campaign(folder/"campaign.json", 3)
    earned, upper = cage_generations(slot, at)
    life = path.with_suffix(".life.log").read_text().splitlines()
    require(upper == record and
            positions(earned[1]) == frames[at-1][3] and
            [r for r in life if r.startswith(("CAGE_SAVE ", "CAGE2_SAVE "))] ==
            [f"CAGE_SAVE {at} CAGE {at-first+1}"], "Missing original cage reserve")
    incoming = (folder/"jail_20/checkpoint-state.exit").read_bytes()
    prior = (folder/"jail_10/checkpoint-state.exit").read_bytes()
    require(slot.entry.read_bytes() == incoming and not slot.revisit and
            [p.read_bytes() for p in folder.glob("campaign.json.*.osc.entry") if p != slot.entry] == [prior],
            "Unmatched Jail transfers")
    snapshots = {1: prior, jail: prior, first: incoming, at: earned[2], tick: record[2]}
    owners, history, _ = party(folder, frames, rewards, snapshots, lums=lums, checkpoint=tick)
    marker(life, history, record)
    return dict(new_game=True, starts=starts, owners=owners, first_cage=at, p2_contacts=contacts,
                stop=summary["stop"], shared_ticks=len(frames), host_sha256=summary["host_sha256"])


def restored(folder, record):
    tick, row, state, _ = record
    summary = json.loads((folder/"traversal.json").read_bytes())
    require(summary["synthetic"] is False and summary["stop"] == "transfer" and not summary.get("new_game"),
            "Expected a restored Learn_10 transfer")
    frames, starts, visits, learn = timeline(folder, summary, ("Learn_10", "Mapmonde"), tick+1)
    status = hub.transfer(visits, frames, summary, learn[1])
    end, arrival = status["exit_tick"], starts[1]
    require(status["path"] == "cinematic" and not status["portal"] and
            summary["votes"] == [[status["scene"]]]*4 and summary["arrival"] == arrival == end+1 and
            summary["shared_ticks"] >= arrival+30 and frames[0][3] == positions(row),
            "Missing restored party or unanimous cinematic arrival")
    movie, = status["playback"]
    playback = summary["playback"]
    skip, token, name, mask = (folder/"skip-applied.txt").read_text().split()
    require(movie["actor"] == 57 and learn[2].get(movie["tick"]) == playback and
            status["gate"] == [(movie["tick"]-2, 4)] and learn[2].get(status["gate"][0][0]) == summary["rescue"] and
            playback <= int(skip) <= end and (int(token), name, mask) == (status["scene"], "Learn_10", "15"),
            "Wrong ending playback or vote application")
    hub_controls.rescue_progress(folder, summary, tick)
    at = summary["rescue"]
    rescue(learn, visits[0], frames, at, 64)
    rewards = early.read_receipts(folder/"rewards.jsonl")
    pilot = early.Pilot(learn_entry=True, dialogue=True, revision=18, p2_rescue=True, second_cage=True)
    route = pilot.lum.downstream
    route.index = len(route.path)-1
    snapshots = {tick+1: state, arrival: (folder/"checkpoint-state.exit").read_bytes()}
    owners, _, host_lums = party(folder, frames, rewards, snapshots)
    for t, _, scene, xyz, held, sent in frames:
        require(not (held[0] or held[2] or held[3]) and (t < playback or not any(held)) and
                (not scene or playback <= t <= end), "Unexpected restored inputs or scene")
        # This recorder only persisted the host's Lum channel on the restart.
        key = approach(route, pilot, xyz[1], rewards[t], host_lums[t]) if tick+45 <= t < at else 0
        require(not pilot.stop and sent == [0, key, 0, 0], f"Changed restored controls at {t}")
    save = hub.saved_hub(folder, status)
    game, *_ = hub_destination.saved(folder, True)
    require(save["revision"] == 4 and game.visited == ROUTE+("Mapmonde",) and
            list(map(int, (folder/"transition-entry.txt").read_text().split())) == [end, *game.entry],
            "Wrong first Mapmonde commit")
    return dict(status, save=save, rescue=at, playback_tick=playback, arrival=arrival, restored_owners=owners,
                restored_ticks=len(frames), campaign_id=game.campaign_id)


def audit(checkpoint, source):
    """New Game folder first, restored hub folder second. Return hub transfer status plus provenance."""
    checkpoint, source = Path(checkpoint), Path(source)
    for folder in (checkpoint, source):
        require(not hub.synthetic(folder) and not any((folder/name).exists() for name in
                ("wipe.txt", "campaign-rules-error.txt")), "Synthetic evidence, wipe or campaign error")
    record = handoff(checkpoint, source)
    original = fresh(checkpoint, record)
    status = restored(source, record)
    game = Campaign(checkpoint/"campaign.json", None, inspect=True)
    require(game.source == "campaign" and game.campaign_id == status["campaign_id"], "Changed campaign identity")
    # hub_controls reserves top-level new_game for the single-session audit.
    return dict(status, new_game_checkpoint=True, uninterrupted=False, restored=True, checkpoint=record[0],
                first_cage=original["first_cage"], p2_contacts=original["p2_contacts"], original=original)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("checkpoint", type=Path)
    cli.add_argument("source", type=Path)
    print(json.dumps(audit(**vars(cli.parse_args()))))
