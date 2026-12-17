"""Opt-in native controls after the earned Bast_20 opening (four WGL windows).

python -B -m qa.lake_controls --check-source
python -B -m qa.lake_controls --record
python -B -m qa.lake_controls --verify DIRECTORY

Only --record launches anything. Scripts use the regression keyboard in each
private runtime, through Join Game. No replay, ballot, direct socket input,
checkpoint override or replacement for the strict viewport audit.
"""
import argparse
import asyncio
from contextlib import redirect_stdout
from itertools import groupby
import json
import math
import os
from pathlib import Path
import tempfile
from unittest.mock import patch

from net import host, server
from qa import hub_destination as hub, lake_scene_view as view
from qa.astro_route import INPUT_LIFETIME, mailboxes
from qa.checkpoint_live import require
from qa.controls_live import Frame, IDLE, motion
from qa.input_samples import timelines
from qa.opening_holds import unique_fields
from qa.private_live import join_keys
from qa.shell_flight import SEATS, pose, rows
from view.scene_receipt_profiles import frames as viewport_frames


MODE = "lake-controls-v2"
# At +24 frames the first four connections arrived within 43 ms in
# 6dqye7vp, and window 3 won P1 in 0ler4hyq. Allow two seconds per
# admission and budget for different menu clocks while waiting for P4.
STAGGER = 120
TICKS = 1620
# seat, directional mask, first keyboard frame, number of inclusive reads
PLAN = ((1, 1, 2200, 36), (1, 2, 2298, 36), (2, 1, 2460, 28),
        (3, 1, 2620, 28), (4, 1, 2780, 28))

# poll_inputs compares monotonic() (GetTickCount64 on the recording
# Python) but audit_ns() stamps QPC. Bound the difference by one 64 Hz
# quantum, independent of the platform later reading the WGL journal.
MIN_EXPIRY_NS = round(server.RELEASE_AFTER*1_000_000_000) - 15_625_000


def keyboard(port, seat):
    base, tail = join_keys(port).rsplit("850 855 ENTER\n", 1)
    require(not tail and seat in SEATS, "Changed Join Game script")
    start = 850 + STAGGER*(seat-1)
    script = base + f"{start} {start+5} ENTER\n"
    for driver, mask, first, count in PLAN:
        if driver == seat:
            script += f"{first} {first+count-1} {('UP', 'DOWN')[mask-1]}\n"
    return script


async def session(folder, work):
    """Keep the private WGL launch, port and shutdown with a longer controls clock."""
    launch, environment = view.launch, host.engine_environment
    logs = folder/"logs"
    logs.mkdir()

    def watch(*args):
        # Story strips inherited OSO options. Restore only private diagnostics.
        return dict(environment(*args), OSO_INPUT_AUDIT=str(logs), OSO_PROFILE=str(work/"host.profile"))

    def window(guest, work, port, replay, *, ticks):
        require(not replay, "Controls require a new Story session")
        window_id = int(guest.name)
        paths = {f"OSO_{kind.upper()}_LOG": str(logs/f"client-{window_id}.{kind}.log")
                 for kind in ("edge", "prediction", "sample")}
        paths["OSO_INPUT_AUDIT"] = ""  # the relay and host alone own the mailbox journals
        # Popen copies the environment synchronously, before the next launch.
        with patch.dict(os.environ, paths), patch.object(view, "join_keys", lambda p: keyboard(p, window_id)):
            return launch(guest, work, port, replay, ticks=ticks)

    with patch.dict(os.environ, OSO_INPUT_AUDIT=str(logs)), patch.object(host, "engine_environment", watch), \
            patch.object(view, "launch", window):
        return await view.session(folder, work, None, ticks=TICKS)


def record():
    require(os.name == "nt", "Recording requires Windows WGL builds")
    view.recording()
    build = view.fingerprint("host")
    require(build == view.fingerprint("guest"), "Installed build mismatch")
    folder = Path(tempfile.mkdtemp(prefix="lake-controls-", dir=view.SOURCE.parent))
    print("Evidence", folder, flush=True)
    view.stage(folder)
    clean = {k: v for k, v in os.environ.items() if not k.upper().startswith(("OSO_", "R2_"))}
    with tempfile.TemporaryDirectory(prefix="oso-lake-controls-") as work, \
            patch.dict(os.environ, clean, clear=True), (folder/"host.txt").open("x") as log, redirect_stdout(log):
        port = asyncio.run(asyncio.wait_for(session(folder, Path(work)), 185))
    view.campaign_files(view.SOURCE)
    require(build == view.fingerprint("host") == view.fingerprint("guest"), "Build changed during recording")
    (folder/"run.json").write_text(json.dumps(dict(mode=MODE, port=port, build=build,
                                                   source=view.SOURCE.name, world=view.WORLD_SHA, entry=view.ENTRY_SHA)))
    return folder


def local_edges(guest, row, port, epoch, ready, last):
    """Match the actual acquired-key transitions to this window's script."""
    seat = row.seat
    path = guest/"keys"
    require(not path.is_symlink() and path.read_text(encoding="ascii") == keyboard(port, seat),
            f"P{seat} wrong private keyboard")
    playing = (r for r in rows(guest/"frames") if r[2] == "mode=9")
    menu = int(next(playing)[0])
    first = next(int(r[0]) for r in playing if r[3] == "lvl=Bast_20")
    edges = list(rows(guest.parent/"logs"/f"client-{row.client}.edge.log"))
    plan = [p for p in PLAN if p[0] == seat]
    require(len(edges) == 2*len(plan), f"P{seat} missing or extra keyboard edge")
    holds = []
    for n, (_, mask, flip, count) in enumerate(plan):
        down, up = edges[2*n:2*n+2]
        start, before, key, press, rev, local = map(int, down[1:])
        end, old, released, lift, rev2, other = map(int, up[1:])
        require(down[0] == up[0] == "EDGE" and local == other == seat and rev == rev2 == epoch
                and (before, key, old, released) == (0, mask, mask, 0)
                and end-start == count and abs(first+start-menu-flip) <= 3
                and ready+hub.SETTLE < press < lift < last
                and (not holds or start > holds[-1][1] and press > holds[-1][3]),
                f"P{seat} wrong or premature acquired-key edge at {press}")
        holds.append((start, end, press, lift, mask))
    for (rev, seq), (mask, source, step) in row.sent.items():
        expected = next((h for h in holds if h[0] <= step < h[1]), None)
        require((not expected and not mask) or
                (expected and rev == epoch and expected[4] == mask and expected[2] <= source <= expected[3]),
                f"P{seat} send {seq} outside acquired-key interval")
    return holds


def receives(folder, owners, last):
    """Direct WGL sockets: keep wire sources, but only acknowledge leased writes."""
    owners = tuple(map(int, owners))
    require(len(owners) == len(set(owners)) == 4 and min(owners) > 0 and last > 0, "Invalid lake roster")
    received = {seat: {} for seat in SEATS}
    commits, last_recv, last_source, written, edge = {}, {}, {}, {}, {}
    stale, retired, closed, required = set(), set(), set(), set()
    previous_ns = previous_tick = 0
    for kind, ns, slot, lease, number, key, clock, field, status in rows(folder/"relay.input.log"):
        ns, seat, owner, seq, mask, tick, value = map(int, (ns, slot, lease, number, key, clock, field))
        require(seat in SEATS and owner == owners[seat-1] and seat not in closed, "Wrong WGL relay lease")
        require(previous_ns <= ns and previous_tick <= tick <= last, "Invalid WGL relay clock")
        previous_ns, previous_tick = ns, tick
        history = received[seat]
        pair = seat, seq
        current = len(history)
        prior = history[current][1] if current else 0
        if kind == "RECV":
            # Menu, transition and shutdown heartbeats can still quote the
            # previous WORLD. Preserve it for comparison with the guest SENT.
            require(seq == current+1 and 0 <= mask < server.MENU and 0 <= value <= tick
                    and (not value or value >= last_source.get(seat, 0)) and
                    ((status == "OK" and value and tick-value <= server.INPUT_AGE)
                     or (status == "STALE" and not mask)), f"Invalid P{seat} receive {seq}")
            history[seq] = value, mask, tick
            last_recv[seat] = ns
            if value:
                last_source[seat] = value
            if status == "STALE":
                stale.add(pair)
            # Only idle repeats may be coalesced. Never drop a movement,
            # jump, or its first release from the receipt-to-commit chain.
            if mask or prior:
                required.add(pair)
            if status == "STALE" or (prior ^ mask) & ~server.JUMP:
                edge.pop(seat, None)
            if mask & server.JUMP and not prior & server.JUMP:
                edge[seat] = seq, ns
            continue
        require(kind == "COMMIT" and current, "Invalid WGL relay event")
        if not seq:
            require(not (mask or value or prior) and written.get(seat) == 0 and
                    ((status == "EXPIRED" and ns-last_recv[seat] >= MIN_EXPIRY_NS)
                     or (status == "CLOSED" and tick == last)), f"Invalid P{seat} neutral cleanup")
            if status == "CLOSED":
                closed.add(seat)
            written.pop(seat)
            edge.pop(seat, None)
            continue
        require(seq in history, f"P{seat} commit without receive {seq}")
        source, sent, at = history[seq]
        if status == "STALE":
            # At teardown publish_input can revoke the same last neutral
            # sequence once. Never overwrite the original leased commit.
            require(seq == current and pair not in retired and mask == sent == value == 0
                    and (pair in stale or (tick == last and pair in commits)),
                    f"Invalid P{seat} stale cleanup {seq}")
            retired.add(pair)
        else:
            # JumpEdges may retain an original press over a newer key-up.
            # Its source belongs to that press, not to the mailbox clock.
            # 50 ms server deadline + one coarse Windows clock quantum.
            press, start = edge.get(seat, (0, 0))
            require(pair not in stale and pair not in commits and value == owner and mask == sent
                    and 0 < source <= at <= tick <= source+server.INPUT_AGE
                    and ((status == "OK" and seq == current) or
                         (status == "EDGE" and seq == press and ns-start <= 66_000_000)),
                    f"Invalid P{seat} gameplay commit {seq}")
            commits[pair] = tick, owner, mask
        written[seat] = mask
        edge.pop(seat, None)
    require(commits and required <= commits.keys() and not any(written.values()), "Missing WGL input or release commit")
    return received, commits


def bind(logs, frames, keys, samples, clients):
    """Validate sends, the relay's lease and native reads, including neutral releases."""
    received, commits = receives(logs, frames[1]["OWNERS"], max(frames))
    polls = mailboxes(logs, len(frames), complete=True)
    for seat, row in clients.items():
        owner = int(frames[1]["OWNERS"][seat-1])
        sent = {n: (source, key) for (_, n), (key, source, _) in row.sent.items()}
        require(owner == row.generation and all(sent.get(n) == pair[:2] for n, pair in received[seat].items())
                and all(n in received[seat] for n, (_, mask) in sent.items() if mask),
                f"P{seat} foreign or missing relay input")
        previous = 0
        first_read = None
        for t, packet in samples.items():
            generation, n = packet[2*seat-2:2*seat]
            key = keys[t][seat-1]
            poll = polls.get((t, seat))
            if not n:
                require(not (generation or key) and not (poll and poll[2]), f"P{seat} unsampled keys at {t}")
                first_read = None
                continue
            committed, lease, raw = commits.get((seat, n), (0, 0, 0))
            source, mask = sent.get(n, (0, 0))
            # oso_mailbox_keys starts age 0 on the first native read, not
            # the source WORLD. Only consecutive, already acknowledged idle
            # repeats may outlast the source bound. mailboxes checks age < 15.
            if n != previous:
                first_read = t
            idle_repeat = (not key and first_read is not None and 0 < t-first_read < INPUT_LIFETIME
                           and row.returned.get(n) == first_read)
            require(generation == owner == lease and n >= previous and mask == raw == key
                    and 0 < source <= committed < t and (t <= source+INPUT_LIFETIME or idle_repeat)
                    and poll == (n, owner, key), f"P{seat} stale or unbound sample {n} at {t}")
            previous = n


def headings(logs):
    result = set()
    for tag, t, seat, actor, level, mask, owner, seq, axis, x, y in rows(view.one_file(logs, "*.heading.log")):
        t, seat, mask, seq, axis = map(int, (t, seat, mask, seq, axis))
        require(tag == "HEADING1" and level == view.BAST and seat in SEATS, "Wrong native heading visit")
        if mask and seq:
            angle = (axis-1)*math.tau/65536
            require(1 <= axis <= 65536 and actor == owner and
                    math.dist((float(x), float(y)), (math.cos(angle), math.sin(angle))) < .0005,
                    f"P{seat} invalid native camera axis at {t}")
            result.add((t, seat, mask, int(owner), seq))
    return result


def local_draws(guest, seat, ready):
    """Only native local-camera draws; repeated wire or native clocks add no support."""
    result = {}
    native = -1
    paired = set(view.samples(guest/"FLAGS", channel=b"FLAGS")) & set(view.samples(guest/"CELLS", channel=b"CELLS"))
    for draw in viewport_frames(guest/"playback.log"):
        if draw.tick < ready:
            continue
        require(draw.seat == seat and not draw.token and draw.state in (0, 2)
                and (draw.camera, draw.camera_i, draw.hero_r, draw.target_hero) == (2, 1, 4, 1),
                f"P{seat} lost local control viewport at {draw.tick}")
        if draw.tick not in paired or draw.tick in result or draw.native == native:
            continue
        result[draw.tick] = draw.hero
        native = draw.native
    return result


def movement(frames, samples, clients, edges, draws, axes, ready):
    """Account for every nonzero host tick, not just a successful subwindow."""
    spans = [list(group) for held, group in groupby(frames.values(), key=lambda f: f.held) if held != IDLE]
    require(len(spans) == len(PLAN), "Missing, fragmented or extra host input")
    shared = set.intersection(*(set(d) for d in draws.values()))
    moves = []
    previous = ready
    require(all(hub.guests_idle(frames[ready], frames[t]) for t in range(ready, spans[1][-1].tick+1)),
            "Guest drift during P1 reversal")
    for (seat, mask, _, _), window in zip(PLAN, spans):
        i = seat-1
        row = clients[seat]
        start, end, press, lift, _ = edges[seat][int(mask == 2)]
        a, b = window[0].tick, window[-1].tick
        require(window[0].held == tuple(mask if j == seat else 0 for j in SEATS)
                and len(window) >= (24 if seat == 1 else hub.PULSE)
                and previous+hub.SETTLE < press < a <= b < max(frames) and 0 < b+1-lift <= INPUT_LIFETIME,
                f"P{seat} wrong order, pulse or neutral interval at {a}")
        neutral = range(press-hub.SETTLE, press)
        require(all(frames[t].held == IDLE for t in neutral) and all(
                len({r.readbacks[t] for t in neutral if t in r.readbacks}) >= 3 for r in clients.values()),
                f"P{seat} missing four-way neutral handoff")
        # The down and up edges must each lead to an applied packet. An
        # expired mailbox that happens to stop movement is not a key-up.
        first, release = (samples[t][2*i+1] for t in (a, b+1))
        sent = {n: value for (_, n), value in row.sent.items()}
        require(first in sent and release in sent and start <= sent[first][2] < end
                and sent[release][0] == 0 and sent[release][1] >= lift and sent[release][2] >= end
                and release in row.returned and row.returned[release] == b+1,
                f"P{seat} missing fresh press or acknowledged release at {a}")
        seen, steering = set(), set()
        for f in window:
            t = f.tick
            owner, n = samples[t][2*i:2*i+2]
            require(n in sent and start <= sent[n][2] < end and sent[n][1] >= press,
                    f"P{seat} recycled command at {t}")
            if row.readbacks.get(t) == n and n in row.returned and t in draws[seat]:
                seen.add(n)
            if (t, seat, mask, owner, n) in axes:
                steering.add(t)
        require(len(seen) >= 3 and len(steering) >= 3, f"P{seat} missing local ACKs or native steering")
        move = motion(window, i)
        require(move["moved"] and all(math.dist(f.xyz[j][:2], window[0].xyz[j][:2]) <= .02
                for f in window for j in range(4) if j != i), f"P{seat} missing independent movement")
        overlap = view.span(shared, a, b+1, f"P{seat} shared local views")
        rendered = [draws[seat][f.tick][:2] for f in window if f.tick in draws[seat]]
        require(sum(math.dist(p, q) > .001 for p, q in zip(rendered, rendered[1:])) >= 3
                and math.dist(rendered[0], rendered[-1]) > .05, f"P{seat} static local hero during steering")
        # The native viewport includes the predicted hero. Compare settled
        # endpoints, not an interpolated in-flight pose to the raw target.
        before = max((t for t in draws[seat] if press-15 <= t < press), default=None)
        after = min((t for t in draws[seat] if b+20 <= t <= b+hub.RELEASE), default=None)
        require(before and after and all(math.dist(draws[seat][t], frames[t].xyz[i]) < .02
                for t in (before, after)) and math.dist(draws[seat][before][:2], draws[seat][after][:2]) > .05,
                f"P{seat} no settled local actor displacement")
        move.update(edge_ticks=[press, lift], neutral=press-previous-1, first_seq=first, release_seq=release,
                    acknowledgements=len(seen), steering_ticks=len(steering), shared=overlap,
                    viewport_ticks=[before, after])
        moves.append(move)
        previous = max(lift, b)
    require(hub.reversal(*moves[:2]), "No opposing P1 displacement")
    require(max(frames)-previous >= hub.RELEASE, "Missing final neutral tail")
    return moves


def controls(folder, result, frames):
    logs = folder/"logs"
    keys = {t: tuple(map(int, f["KEYS"])) for t, f in frames.items()}
    samples = {t: tuple(map(int, f["SAMPLES"])) for t, f in frames.items()}
    clients = {r.seat: r for r in timelines(samples, keys, logs, 4, require_controls=True)}
    ready = result["shared_native_release"]["first"]
    edges, draws = {}, {}
    for seat in SEATS:
        info, row = result["seats"][seat], clients[seat]
        require(row.client == info["window"] == seat, f"P{seat} wrong window; check Join timing")
        guest = folder/str(seat)
        edges[seat] = local_edges(guest, row, result["port"], info["epochs"][view.BAST], ready, max(frames))
        draws[seat] = local_draws(guest, seat, ready)
    bind(logs, frames, keys, samples, clients)
    states = {t: Frame(t, pose(f), keys[t][:4], keys[t][4:8]) for t, f in frames.items()}
    return movement(states, samples, clients, edges, draws, headings(logs), ready)


def verify(folder):
    run = json.loads((folder/"run.json").read_bytes(), object_pairs_hook=unique_fields)
    require(set(run) == {"mode", "port", "build", "source", "world", "entry"}
            and type(run["port"]) is int and 1 <= run["port"] <= 65535 and view.CODE.fullmatch(run["build"])
            and (run["mode"], run["source"], run["world"], run["entry"])
            == (MODE, view.SOURCE.name, view.WORLD_SHA, view.ENTRY_SHA)
            and not folder.name.startswith("diagnostic-") and not list(folder.glob("DIAGNOSTIC-*")),
            "Expected a new four-window lake controls restart")
    view.recording()
    time, frames = view.restart_timeline(folder, controls=True, ticks=TICKS)
    result = view.verify_windows(folder, run, time, frames, view.TRIGGER)
    require(result["local_cast_and_camera_playback"] == result["native_release"] == "observed",
            "Strict movie and native handback required")
    result["moves"] = controls(folder, result, frames)
    result["guest_input_control"] = "observed"
    return result


def main(argv=None):
    cli = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    mode = cli.add_mutually_exclusive_group(required=True)
    mode.add_argument("--check-source", action="store_true")
    mode.add_argument("--record", action="store_true")
    mode.add_argument("--verify", type=Path)
    args = cli.parse_args(argv)
    if args.check_source:
        time = view.recording()[0]
        result = dict(source=view.SOURCE.name, revision=7, arrival=time.arrival, plan=PLAN, windows_checked=0)
    else:
        folder = args.verify or record()
        result = verify(folder)
        if args.record:
            (folder/"result.json").write_text(json.dumps(result, indent=2, allow_nan=False))
    print(json.dumps(result, indent=2, allow_nan=False))


if __name__ == "__main__":
    main()
