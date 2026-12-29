"""First-clear Jail_20: separate the native trigger, relay approval and skip application."""
import math

from abilities import early_route as early
from abilities.jail_route import audit_slide
from campaign.compile_events import require
from qa.hub_destination import host_frames


# The earlier checkpoint recorder retained neither the AI watch nor skip.txt.
# Never fall back to an unlocked descent just because a new capture lost AUTO.
EARLY = "f699941178961cc54493625ea1263128bea780adeaec307fe2141fe40c1410dc"
UNLOCKED = {
    EARLY,
    "8f074278a0806e46e8db78ea3b93d032788d5d6ac3dbb3706dd39960aed27500",
    "f9e23fd984241020e3e06e3ff854e2241d92c4f6e81d715d04cb9e361e280196",
    "08c6ea3758e1a8bf92c738fb45a06b1f21abde1f9641936f5b2be5a9749e5659",
    "99b45643c887cfe5b4393f78af9d975dc2d46cfb88a47d1802fd657587d9bf28",
    "81224041fab2440e2b4c9652751fe6ca76f303933b852f16838de6b4ebf85af7",
    "801da9dd433c1085ffb234ae12cb8da4b70ff714bdfc86e00b9627ef9b7787bd",
    "523e6a8e7fb2fc8c0995a096b0d5a81275f45ec7ae96b97e90e1f23c1efc1f4d",
}


def request(path, play, last):
    """Only #13's native autosaving request on the final *local* clock qualifies."""
    changes = []
    with path.with_suffix(".trace.ai").open(encoding="ascii") as stream:
        for row in stream:
            name, tick, actor, rule, operation, value = row.split()
            require(name == "Jail_20" and 0 <= int(tick) <= last, "Wrong Jail AI clock")
            if operation.startswith("eProc_ChangeMap"):
                changes.append((int(tick), actor, rule, operation, value))
            if int(tick) >= play and (actor, rule, operation) == ("18", "2", "eCond_JustPressedBut"):
                require(value == "0", "First-clear Jail Enter accepted")
    require(changes == [(last, "13", "1", "eProc_ChangeMap", "-1")], "Missing natural Jail #13 exit")


def first_clear(folder, frames, jail, learn, players):
    """Check both I4r2 selectors. Teardown can omit inventory only at EXIT."""
    world, = folder.glob("*.world.log")
    owners = list(range(1, players+1))+[0]*(4-players)
    with world.open("rb") as stream:
        hosts = host_frames(stream, 1, learn)
        for t in range(1, learn+1):
            host = next(hosts, None)
            require(host, f"Missing Jail host frame at {t}")
            if t < jail:
                continue
            require({b"OWNERS", b"SCENE", b"STATE", b"LIFE"} <= host.keys() and
                    list(map(int, host[b"OWNERS"])) == owners and
                    host[b"SCENE"] == [str(frames[t-1][2]).encode()] and
                    host[b"LIFE"][0] == b"0", f"Unpaired Jail audience at {t}")
            if t == learn-1 and b"FLAGS" not in host and b"CELLS" not in host:
                continue
            cells = list(map(int, host.get(b"CELLS", ())))
            require(b"FLAGS" in host and len(cells) == 45 and not (cells[34] & 2 or cells[37] & 8),
                    f"Missing first-clear Jail bits 1090/1188 at {t}")
    return owners


def accepted(folder, frames, players, scenes, departure):
    """observe_votes logs only new votes accepted by the unmodified SceneVotes.vote."""
    peers = {s: [] for s in range(1, players+1)}
    unanimous = {}
    previous = 0
    with (folder/"accepted.log").open(encoding="ascii") as stream:
        for line in stream:
            tag, *fields = line.split()
            last, source, token, seat, lease, owner = map(int, fields)
            require(tag == "ACCEPT" and seat in peers and seat == lease == owner and
                    previous <= last and 1 <= source <= last <= len(frames) and
                    frames[source-1][2] == token == frames[last-1][2] and
                    (token != departure["token"] or last <= departure["approval"]),
                    "Stale or reassigned relay vote")
            peers[seat].append((source, token))
            unanimous[token] = last
            previous = last
    for seat in peers:
        require(peers[seat] == [(t+90+seat*7, token) for t, _, token in scenes],
                f"Wrong P{seat} accepted votes")
    return unanimous


def applications(folder, frames, players, departure=None, written=None):
    """Every occurrence requires votes. Only a proven closed #18 gate lacks an application."""
    scenes = [(t, name, token) for t, name, token, *_ in frames
              if token and (t == 1 or frames[t-2][2] != token)]
    require(scenes and len(scenes) == len({s[2] for s in scenes}), "Repeated native scene")
    if players != 4:
        require(written and set(written) == set(range(1, players+1)), "Missing voting socket")
        for seat in range(1, players+1):
            require(written[seat] == [(t+90+seat*7, token) for t, _, token in scenes],
                    f"Wrong P{seat} votes")
    if departure:
        unanimous = accepted(folder, frames, players, scenes, departure)
        closed = (departure["start"], "jail_20", departure["token"])
        require(scenes[2:3] == [closed], "Missing first-clear vote")
        scenes.remove(closed)
    applied = (folder/"skip-applied.txt").read_text().splitlines()
    require(len(scenes) == len(applied), "Missing or unexpected native votes")
    for (begin, name, token), row in zip(scenes, applied):
        t, value, level, audience = row.split()
        tick = int(t)
        require(begin+90+7*players <= tick <= len(frames) and frames[tick-1][1:3] == [name, token]
                and (not departure or unanimous[token] <= tick)
                and (int(value), level.lower(), int(audience)) == (token, name, (1 << players)-1),
                f"Wrong native vote at {tick}")
    for i, name in enumerate(("jail_10", "jail_20"), 1):
        require((folder/name/"skip-applied.txt").read_text().splitlines() == applied[:i],
                "Changed opening votes")
    if departure and (folder/"last-visit").is_dir():
        require((folder/"last-visit/skip-applied.txt").read_text().splitlines() == applied,
                "Changed final native applications")


def audit(path, summary, frames, starts, visits, players):
    """Called after timeline has bound LEVEL, group-zero EXIT, proof, checkpoint and peer votes."""
    folder = path.parent
    box = folder/"jail_20"
    jail, learn = starts[1:3]
    visit = visits[1]
    events = list(visit["automatic"].values())
    opening = [("SCENE", 15, jail), ("END_SCENE", 15, jail)]
    shared = events != opening
    token = jail+1 if shared else 0  # Second director serial, not the playback tick.
    require(list(visits[0]["automatic"].values()) == [("SCENE", 15, 1)] and
            not visit["applied"] and not visit["placements"] and
            events == opening + ([("SCENE", 18, token)] if shared else []) and
            list(visits[2]["applied"].values()) == [("SCENE", 3, learn), ("END_SCENE", 3, learn)],
            "Wrong native openings or Jail departure")
    intro, release, *movie = [t for line, t, _ in visit["rows"] if line in visit["automatic"]]
    grille, = [t for _, t, k in visit["rows"] if k[1:] == (28, 17, 21, 0, 2, 3)]
    pipe = [(t, k[2:]) for _, t, k in visit["rows"] if k[1] == 18]
    world = [(t, k[2:]) for _, t, k in visit["rows"] if k[1] == 13]
    require([edge for _, edge in pipe] == [(13, 14, 0, 1, 3), (13, 14, 0, 3, 4)] and
            [edge for _, edge in world] == [(2, 12, 0, 1, 3), (2, 12, 0, 3, 2)],
            "Wrong first-clear #18 or #13 path, revisit or native skip")
    play = pipe[1][0]
    lock = jail+play-1
    slider = visit.get("jail_slider")
    seat = slider["seat"] if slider else 1
    require(1 <= seat <= players and (not slider or slider["owner"] == slider["lease"] == seat),
            "Wrong uninterrupted Jail slider identity")
    require(0 < intro < release < grille < pipe[0][0] < play < learn-jail and
            world[1][0] < play and movie == ([play] if shared else []) and
            visit["rows"][-1][1] <= learn-jail and
            any((any(k & early.FIRE for k in f[4]) if slider else f[4][0] & early.FIRE)
                for f in frames[jail+release-2:jail+grille-1]),
            "Missing grille or pipe trigger")
    for local, (_, _, scene, _, held, sent) in enumerate(frames[jail-1:learn-1], 1):
        expected = jail if intro <= local < release else token if local >= play else 0
        require(type(scene) is int and scene == expected and
                (not shared or local < play or not any(held+sent)), "Wrong Jail scene interval or inputs")
    require(frames[learn-1][1:3] == ["learn_10", learn], "Missing next-tick Learn opening")
    if not shared:
        require("jail_departure" not in summary and not (folder/"accepted.log").exists() and
                summary.get("host_sha256") in UNLOCKED,
                "Missing shared #18 departure")
        if summary["host_sha256"] == EARLY:
            require(players == 4 and len(visits) == 3 and not path.with_suffix(".trace.ai").exists()
                    and not (box/"skip.txt").exists(), "Not the early checkpoint recorder")
            return None
    request(path, play, learn-jail)
    require((box/"transition-entry.txt").read_text().split() == [str(learn-1), "0", "0", "0"] and
            (box/"checkpoint.log").read_text().splitlines() == ["ENTRY Jail_20 PLAYER"],
            "Wrong native Jail entry")
    marker = (box/"skip.txt").read_bytes()
    if not shared:
        require(marker.split() == b"0 0 - 0 0 0 0 0".split(), "Unexpected legacy Jail approval")
        return None
    require(summary.get("jail_departure", 18) == 18 and
            math.dist(frames[lock-2][3][seat-1], early.PIPE_END) < 6, "Missing pre-lock slider waypoint")
    reports = audit_slide(path, release, learn-1, players=players, frames=frames, visit=visit)
    party = summary.get("party_slide", False)
    require(not party or players == 4, "Expected four-seat slide")
    claimed = reports if party else [reports[seat-1]]
    require(all(r["status"] == "reached pipe end" and jail+grille-1 < r["arrival"] < lock
                for r in claimed), "Missing controlled pre-lock descent")
    owners = first_clear(folder, frames, jail, learn, players)
    # SceneVotes.marker publishes only unanimous, current-lease votes. Read the
    # departure copy: the live relay resets skip.txt when Learn_10 loads.
    approval = int(marker.partition(b" ")[0])
    audience = " ".join(map(str, owners))
    require(lock+90+7*players <= approval < learn and
            marker == f"{approval} {token} Jail_20 {(1 << players)-1} {audience}\n".encode("ascii"),
            "Missing authenticated #18 approval")
    result = dict(token=token, start=lock, approval=approval, exit=learn-1,
                  skipped=False, arrivals=[r["arrival"] for r in claimed])
    if slider:
        result["slider"] = seat
    if players == 4:
        applications(folder, frames, players, result)
    return result
