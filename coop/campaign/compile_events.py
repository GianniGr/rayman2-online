"""Compile reviewed native AI edges. Support explicit native visit boundaries."""
import argparse
import csv
from collections import Counter
import hashlib
import json
from pathlib import Path
import re

EVENTS = {"BOSS", "SCRIPT", "END_BOSS", "END_SCRIPT", "PHASE",
          "GATHER", "SCENE", "SCENE_TO_EXIT", "END_SCENE", "FINALE"}

# Native Learn_10 instance -> unsigned scene tag, first local handle, DSG0 page count.
GUIDES = {54: (0xa0000000,505,9), 79: (0xc0000000,515,7), 63: (0xe0000000,524,3)}
LEARN_MOVIES = (57,67,68,69)
GUARDIAN_GROUP = 1159
TEMPLE_EVENTS = ("BEGIN", "CONTACT", "KEY", "DEACTIVATED", "END")


def require(ok, message):
    if not ok:
        raise ValueError(message)


def number(s, maximum, low=0):
    require(re.fullmatch(r"0|[1-9][0-9]{0,9}", s) and low <= int(s) <= maximum,
            "invalid numeric field " + repr(s))
    return int(s)


def level(s):
    require(re.fullmatch(r"[A-Za-z0-9_]{1,15}", s) and s.lower() != "menu",
            "invalid level " + repr(s))
    return s


def new_visit(name):
    return dict(level=name, rows=[], applied={}, automatic={}, entries=[], retired=[], removed=[],
                controller_bits=[], guardian=[], temple=[], placements=[], releases=[], dialogue=[],
                credits=None, boundary=None)


def edge_key(edge):
    # Native levels can differ in casing between the installed directory,
    # an AI destination and a fresh engine launch. Keep the original in CSV.
    return (edge[0].lower(),) + edge[1:]


def learn_playback(rows,actor,frame):
    """The ending controller can start inside the step that locks the hero."""
    state,ready,pending=0,False,False
    for _,tick,key in rows[:-1]:
        _,source,family,model,channel,old,new=key
        if source==73 and not channel:
            if (family,model)!=(26,39):
                state=0
            elif old==1 and new in (3,4):
                state=new
            elif old==state and (old,new) in ((3,2),(4,2),(2,5)):
                state=new
            else:
                state=0
            if state not in (2,5):
                pending=False
        elif source==actor and not channel:
            pending=ready and tick==frame and state in (2,5) and (family,model,old,new)==(20,29,6,4)
            ready=(family,model,old,new)==(20,29,1,6)
        elif source==1 and channel:
            pending=False
    return pending


def guardian_record(visit, fields, previous, pending, sequence):
    """Native observations consume no rule slot and never create an EDGE."""
    require(visit and visit["level"].lower() == "helic_30" and len(fields) == 5,
            "invalid guardian record")
    frame = number(fields[1], 0xffffffff, 1)
    group, token = number(fields[3], 999999999, 1), number(fields[4], 0xffffffff, 1)
    records = visit["guardian"]
    order = ("BEGIN", "DEACTIVATED", "END")
    require(len(records) < len(order) and fields[2] == order[len(records)] and
            frame >= previous and group == GUARDIAN_GROUP, "out-of-order guardian record")
    if not records:
        scenes = [e for e,_,_ in visit["applied"].values() if e in ("SCENE","SCENE_TO_EXIT","END_SCENE")]
        require(not sequence and scenes == ["SCENE", "END_SCENE"] and pending and frame == previous and
                visit["rows"][-1][2][1:] == (14,11,13,0,1,2), "missing guardian pursuit")
        intro = [(tick, key[2:], visit["applied"].get(line))
                 for line, tick, key in visit["rows"] if key[1] == 30 and not key[4]]
        require([key for _,key,_ in intro] in (
                    [(16,20,0,1,6), (16,20,0,6,4), (16,20,0,4,2)],
                    [(16,20,0,1,6), (16,20,0,6,4), (16,20,0,4,8), (16,20,0,8,2)]),
                "missing guardian intro playback")
        scene, handoff = intro[0][2], intro[-1][0]
        require(scene and scene[:2] == ("SCENE",2) and intro[-1][2] == ("END_SCENE",2,scene[2])
                and handoff < frame and any(t == handoff and k[1:] == (1,0,0,1,14,4)
                                            for _,t,k in visit["rows"]), "missing guardian handoff")
    else:
        require(token == records[0]["token"] and frame > records[-1]["frame"],
                "changed guardian token or repeated frame")
        if fields[2] == "END":
            require(len(visit["controller_bits"]) == 1 and
                    records[-1]["frame"] < visit["controller_bits"][0]["frame"] <= frame,
                    "guardian end without controller shutdown")
    records.append(dict(frame=frame, event=fields[2], group=group, token=token))
    return frame


def check_guardian_visit(visit):
    """Check only the observed prefix. A wipe or capture limit can interrupt any stage."""
    records = visit["guardian"]
    if not records:
        return
    begin = records[0]
    token = begin["token"]
    for event, group, serial in visit["applied"].values():
        require(event not in ("BOSS", "SCRIPT", "END_BOSS", "END_SCRIPT", "PHASE", "FINALE")
                and group != GUARDIAN_GROUP and serial != token, "conflicting guardian rule or token")
    require(all(serial != token for _,_,serial in visit["automatic"].values()),
            "guardian token reused for scene")
    require(not any(r["actor"] == 14 for r in visit["retired"] + visit["removed"]),
            "guardian deactivation is not retirement")
    body = [(t, key[2:]) for _,t,key in visit["rows"] if key[1] == 14 and not key[4]]
    require(body[0] == (begin["frame"], (11,13,0,1,2)), "not first guardian pursuit")
    state, hits, last = 2, 0, begin["frame"]
    for tick, (family, model, _, old, new) in body[1:]:
        require((family,model) == (11,13) and old == state and 2 <= new <= 7 and hits < 3,
                "discontinuous guardian behavior")
        if new in (5,7):
            require(2 <= old <= 4 and tick > last and new == (7 if hits == 2 else 5),
                    "invalid guardian reaction")
            hits, last = hits + 1, tick
        state = new
    bits = visit["controller_bits"]
    require(not bits or (len(bits) == 1 and len(records) >= 2 and
                         bits[0]["frame"] > records[1]["frame"]), "unexpected guardian controller bit")
    if len(records) >= 2:
        deactivated = records[1]["frame"]
        require(hits == 3 and last < deactivated, "guardian deactivated without three reactions")
        world = [(t,k[2:]) for _,t,k in visit["rows"]
                 if t >= begin["frame"] and k[1] == 13 and not k[4]]
        controller = (2,12,0,4,5)
        require(world and world[-1][1] == controller and world[-1][0] < deactivated
                and all(key != controller for _,key in world[:-1]),
                "missing or changed guardian controller")


def temple_record(visit, fields, previous, sequence):
    """Passive, end-of-frame Water_20 observations. The last field is a seat mask."""
    require(visit and visit["level"].lower() == "water_20" and len(fields) == 5
            and fields[3] == "1158" and not sequence, "invalid temple record or active sequence")
    frame = number(fields[1], 0xffffffff, 1)
    survivors = number(fields[4], 15, 1)
    records = visit["temple"]
    event = fields[2]
    require(len(records) < len(TEMPLE_EVENTS) and event == TEMPLE_EVENTS[len(records)]
            and frame >= previous, "out-of-order temple record")
    if not records:
        require(survivors & 1, "temple opener needs the linked hero")
    else:
        prior = records[-1]
        gap = frame - prior["frame"]
        require(not (survivors & ~prior["survivors"]) and
                (gap or survivors == prior["survivors"]), "changed temple survivors")
        # A drop can contact on the opening step. B2 fades before the key;
        # the write and kill share one flush, then two control samples follow.
        if event == "KEY":
            require(gap > 0, "temple key before fade")
        elif event == "DEACTIVATED":
            require(gap == 0, "temple kill outside key frame")
        elif event == "END":
            require(gap >= 2, "temple end before stable control")
    records.append(dict(frame=frame, event=event, key=1158, survivors=survivors))
    return frame


def check_temple_visit(visit):
    """Replay only the attested prefix. A miss or wipe can silence the observer
    while native EDGE logging continues. Never infer a missing receipt from AI."""
    records = visit["temple"]
    if not records:
        return
    require(not visit["applied"] and not visit["releases"] and not visit["credits"],
            "temple diagnostics mixed with applied rules or release")
    require(not any(r["actor"] in (23, 38) for r in visit["retired"] + visit["removed"]),
            "temple deactivation is not retirement")
    times = {r["event"]: r["frame"] for r in records}
    world, body, ice = 1, 1, 2
    hero = [None, None]  # Last observed intelligence/reflex; unchanged AI emits no edge.
    opened = impact = returned = None
    for _, frame, edge in visit["rows"]:
        _, actor, family, model, channel, old, new = edge
        if frame > records[-1]["frame"]:
            require("KEY" not in times or actor not in (23, 38), "temple actor after kill")
            continue
        if actor == 1:
            require((family, model) == (0, 0), "wrong temple hero")
            hero[channel] = new
            # B8 and B5 restore intelligence 2, then reflex 4. Ignore the
            # earlier map-entry return and unrelated gameplay transitions.
            if channel and new == 4 and body in (8, 5) and frame <= times.get("KEY", frame):
                require(old == 2 and returned is None and hero[0] in (None, 2),
                        "invalid temple hero return")
                returned = frame
            continue
        if actor == 13:
            require((family, model) == (2, 12), "wrong temple level controller")
            if not channel:
                # Only 1->3 is required. Later hint edges never prove a win.
                require(old == world and (old, new) in ((1, 3), (3, 4), (4, 2), (2, 5)),
                        "discontinuous temple level controller")
                world = new
            continue
        if actor not in (23, 38):
            continue
        require(world != 1 and not channel, "temple actor before cold entry or wrong channel")
        if actor == 38:
            require((family, model) == (10, 22) and old == ice and
                    (old, new) in ((2, 6), (6, 1), (1, 5), (5, 3)),
                    "discontinuous temple ice behavior")
            if old == 6:
                require(opened, "temple drop before fight")
            elif old == 1:
                require(body in (3, 4), "temple contact outside combat")
                impact = frame
            ice = new
            continue
        require((family, model) == (13, 16) and old == body and
                (old, new) in ((1, 6), (6, 7), (7, 8), (8, 3), (3, 4), (4, 3),
                               (3, 9), (9, 2), (2, 5)), "discontinuous temple guardian behavior")
        if old == 8:
            require(returned and returned < frame and hero[0] in (None, 2) and hero[1] == 4,
                    "missing temple intro handoff")
            opened, returned = frame, None
        elif old == 3:
            require(new == (9 if impact else 4), "temple reaction without matching contact")
        elif old == 2:
            # Ice 5->3 may trail 23's reaction but must precede B2's clear.
            require(ice == 3, "temple fade before ice settled")
        body = new
    require(opened == times["BEGIN"], "missing temple opening edge")
    if "CONTACT" in times:
        require(impact == times["CONTACT"], "missing temple ice contact edge")
    if "KEY" in times:
        require(body == 5 and returned == times["KEY"], "missing temple B5 handoff")
    if "END" in times and records[-1]["survivors"] & 1:
        require(hero[0] in (None, 2) and hero[1] == 4, "lost temple hero control")


def ski_rescue_edge(visit, opening, token):
    """#55 has to follow #54's rescue, then hand back after all twelve captions."""
    rows = visit["rows"]
    start = (55,23,31,0,6,4)
    if opening:
        cast = [k[1:] for _,_,k in rows if k[1] in (54,55,57)]
        return (rows[-1][2][1:] == start and
                [e for e in cast if e[0] == 55] == [(55,23,31,0,1,6), start] and
                cast[-4:] == [(54,18,22,0,3,7), (54,18,22,0,7,8), (57,25,33,0,1,2), start] and
                all(tag[2] != token for tag in visit["automatic"].values()))
    first = next(line for line, tag in visit["automatic"].items() if tag == ("SCENE",55,token))
    edges = [k[1:] for line,_,k in rows if line >= first and k[1] in (1,55,58)]
    captions = [(58,23,34,0,2,3), (58,23,34,0,3,2)]*12
    before = [start, *captions, (1,0,0,0,2,10), (1,0,0,1,4,14), (55,23,31,0,4,2)]
    cleanup = [(58,23,34,0,2,1), (58,23,34,0,1,2)]
    after = [(1,0,0,0,10,2), (1,0,0,1,14,4)]
    return rows[-1][2][1:] == after[-1] and edges in (before+after, before+cleanup+after)


def ski_movie_edge(visit, opening):
    """Only #46's landing movie, through Ray's own return after the cast."""
    actors = [(t, key[1:]) for _, t, key in visit["rows"] if key[1] in (1, 36, 46, 47)]
    start = [(36,20,26,0,4,13), (36,20,26,0,13,14),
             (1,0,0,0,11,10), (1,0,0,0,10,3), (1,0,0,1,2,3),
             (47,28,35,0,1,2), (46,27,34,0,3,4)]
    if opening:
        controller = [edge for _,edge in actors if edge[0] == 46]
        return (controller == [(46,27,34,0,1,3), start[-1]]
                and [edge for _,edge in actors[-len(start):]] == start)
    # The skip track goes through I8. Neither I4->8 nor the controller
    # reaching I2 proves that the fixed hero has regained control.
    body = [edge for _,edge in actors if edge[0]==46]
    if body[-2:] == [(46,27,34,0,4,8), (46,27,34,0,8,2)]:
        prefix, state = [(46,27,34,0,4,8)], 8
    else:
        prefix, state = [], 4
    expected = [start[-1], *prefix, (1,0,0,0,3,10), (1,0,0,1,3,14),
                (46,27,34,0,state,2), (1,0,0,0,10,2), (1,0,0,1,14,4)]
    return [edge for _,edge in actors[-len(expected):]] == expected


def ski_waypoint_edge(visit, opening, token):
    """#72's clear branch: only #68 has I3 with no I9 replay."""
    rows = visit["rows"]
    ctrl = (68, 23, 31, 0)
    if opening:
        cast = [k[1:] for _, _, k in rows if k[1] in (68, 72)]
        return (rows[-1][2][1:] == ctrl+(3, 4) and
                cast[-3:] == [(72, 29, 38, 0, 1, 2), ctrl+(1, 3), ctrl+(3, 4)] and
                all(previous != token for _, _, previous in visit["automatic"].values()))
    first = next(line for line, tag in visit["automatic"].items() if tag == ("SCENE", 68, token))
    return waypoint_return(rows, first, ctrl, (55, 68, 74, 77))


def vulca_playback(visit, actor, token, opening):
    """Only #61/#70. Both use the same OLD_THX table as choice #65."""
    rows = visit["rows"]
    ctrl = (actor, 19, 24, 0)
    if opening:
        body = [edge[1:] for _, _, edge in rows if edge[1] == actor and not edge[4]]
        return (rows[-1][2][1:] == ctrl+(3, 4) and body[-2:] == [ctrl+(1, 3), ctrl+(3, 4)]
                and all(previous != token for _, _, previous in visit["automatic"].values()))
    first = next(line for line, tag in visit["automatic"].items() if tag == ("SCENE", actor, token))
    return waypoint_return(rows, first, ctrl, (61, 65, 70))


def learn_waypoint(visit, token, opening):
    """Globox babies only. I5 is the native approach, not playback."""
    rows = visit["rows"]
    ctrl = (51, 20, 29, 0)
    if opening:
        body = [e[1:] for _, _, e in rows if e[1] == 51 and not e[4]]
        return (rows[-1][2][1:] == ctrl+(5, 4) and
                body[-3:] == [ctrl+(1, 3), ctrl+(3, 5), ctrl+(5, 4)] and
                all(t != token for _, _, t in visit["automatic"].values()))
    first = next(line for line, tag in visit["automatic"].items() if tag == ("SCENE", 51, token))
    return (sum(line >= first and e[1] == 1 for line, _, e in rows)==4 and
            waypoint_return(rows, first, ctrl, (49, 51, *LEARN_MOVIES), approach=5))


def waypoint_return(rows, first, ctrl, controllers, approach=3):
    """OLD_THX E104, controller return and fixed hero control in that order."""
    edges = [(frame, edge[1:]) for line, frame, edge in rows if line >= first and
             (edge[1] == 1 or (edge[1] in controllers and not edge[4] and edge[5] != 1))]
    body = [e for _, e in edges if e[0] != 1]
    via = 8 if body[1:2] == [ctrl+(4, 8)] else 4
    if body != [ctrl+(approach, 4)] + ([ctrl+(4, 8)] if via == 8 else []) + [ctrl+(via, 2)] or len(edges) < 6:
        return False
    (t, intel), (u, reflex), (v, end), (w, walk), (x, back) = edges[-5:]
    return (t == u == v and w == x and rows[-1][2][1:] == back and
            intel[:4] == (1, 0, 0, 0) and intel[5] == 10 and 1 <= intel[4] <= 46 and
            reflex[:4] == (1, 0, 0, 1) and reflex[5] == 14 and 1 <= reflex[4] <= 16 and
            end == ctrl+(via, 2) and (walk, back) in (
                ((1, 0, 0, 0, 10, 2), (1, 0, 0, 1, 14, 4)),
                ((1, 0, 0, 0, 10, 39), (1, 0, 0, 1, 14, 15))))


def glob20_playback(visit, token, tail=None):
    """Spielberg does not set R14. Its I2 tail can follow the last hero EDGE."""
    rows = visit["rows"]
    ctrl = (63, 35, 47, 0)
    if tail is None:
        body = [edge[1:] for _, _, edge in rows if edge[1] == 63 and not edge[4]]
        return (rows[-1][2][1:] == ctrl+(3, 4) and body[-2:] == [ctrl+(1, 3), ctrl+(3, 4)]
                and all(previous != token for _, _, previous in visit["automatic"].values()))
    via, control = tail
    if via not in (4, 6) or control not in (2, 39):
        return False
    first = next(line for line, tag in visit["automatic"].items() if tag == ("SCENE", 63, token))
    edges = [edge[1:] for line, _, edge in rows if line >= first and edge[1] in (1, 63)]
    body = [e for e in edges if e[0] == 63]
    if body != [ctrl+(3, 4)] + ([ctrl+(4, 6)] if via == 6 else []) + [ctrl+(via, 2)]:
        return False
    after = edges.index(ctrl+(4, 6))+1 if via == 6 else 1
    hero = (1, 0, 0)
    if hero+(0, 10, 3) in edges[after:]:
        landing = [hero+(0, 2, 10), ctrl+(via, 2), hero+(0, 10, 3), hero+(1, 4, 3),
                   hero+(0, 3, 41), hero+(1, 3, 1), hero+(0, 41, 2), hero+(1, 1, 4)]
        ticks = [t for line, t, e in rows if line >= first and e[1] in (1, 63)][after:]
        return (control == 2 and edges[after:] == landing and
                ticks == [ticks[0]]*4 + [ticks[0]+1]*4)
    release = [e for e in edges[after:] if not e[3]]
    if len(release) < 3:
        return False
    enter, a, b = release[-3:]
    walk = (1, 0, 0, 0, 10, control)
    if {a, b} != {ctrl+(via, 2), walk} or edges.count(walk) != 1:
        return False
    changed = [e for e in edges[edges.index(walk)+1:] if e[3]]
    return (enter[:4] == (1, 0, 0, 0) and 1 <= enter[4] <= 46 and enter[5] == 10 and
            (not changed or (len(changed) == 1 and changed[0][:4] == (1, 0, 0, 1)
                             and changed[0][5] == (4 if control == 2 else 15))))


def razor_movie_edge(visit, opening, token):
    """C2 only: the native Ray reflex precedes reactivation and the mount."""
    rows = visit["rows"]
    start = (51, 15, 39, 0, 6, 4)
    if opening:
        cast = [edge[1:] for _, _, edge in rows if edge[1] in (20, 51) and not edge[4]]
        return (rows[-1][2][1:] == start and len(cast) >= 3 and
                cast[-3][:4] == (20, 16, 19, 0) and cast[-3][4] in (2, 4, 13, 18, 19) and
                cast[-3][5] == 24 and cast[-2:] == [(51, 15, 39, 0, 1, 6), start] and
                all(tag[2] != token for tag in visit["automatic"].values()))
    first = next(line for line, tag in visit["automatic"].items() if tag == ("SCENE", 51, token))
    edges = [edge[1:] for line, _, edge in rows if line >= first and edge[1] in (1, 20, 24, 51)]
    skipped = edges[1:2] == [(51, 15, 39, 0, 4, 8)]
    expected = [start] + ([(51, 15, 39, 0, 4, 8)] if skipped else [])
    # A P1 survivor may be in the native landing sequence on the exact
    # opening step. Do not accept an unrelated I37 or an unpaired recoil.
    p = next(t for line,t,_ in rows if line == first)
    landing = [(t, *k[4:]) for line,t,k in rows if line < first and t >= p-1 and k[1]==1] == [
        (p-1,0,2,3), (p-1,1,4,3), (p,0,3,41), (p,1,3,1), (p,0,41,37), (p,1,1,4)]
    expected += [(1, 0, 0, 0, 37 if landing else 2, 10), (1, 0, 0, 1, 4, 14),
                 (51, 15, 39, 0, 8 if skipped else 4, 2),
                 (1, 0, 0, 0, 10, 2), (1, 0, 0, 1, 14, 4)]
    if landing:
        expected += [(1,0,0,0,2,37), (1,0,0,0,37,2)]
    via_wait = (24, 17, 22, 0, 1, 21) in edges
    if via_wait:
        expected.append((24, 17, 22, 0, 1, 21))
    expected += [(1, 0, 0, 1, 4, 2), (1, 0, 0, 0, 2, 10),
                 (24, 17, 22, 0, 21 if via_wait else 1, 13), (24, 17, 22, 1, 1, 3)]
    return edges == expected and rows[-1][2][1:] == expected[-1]


def razor_outro(visit, token, *, exiting=False):
    """Validate director edges only. Damage provenance remains an OSRV1 check."""
    chain = [edge[1:] for _, _, edge in visit["rows"]
             if edge[1] in (20, 55, 61) and (edge[1] != 20 or not edge[4])]
    tail = [(55,15,39,0,1,6), (55,15,39,0,6,4)]
    if exiting:
        tail.append((61,35,44,0,1,2))
    elif visit["rows"][-1][2][1:] != tail[-1] or any(
            tag[2] == token for tag in visit["automatic"].values()):
        return False
    return (len(chain) > len(tail) and chain[-len(tail):] == tail and
            chain[-len(tail)-1] in ((20,16,19,0,9,12), (20,16,19,0,15,12)))


def jail_playback(visit, token):
    """Clone edges are filtered by the director. Require their own paired sample."""
    rows = [edge[1:] for _, _, edge in visit["rows"]]
    source, family, model, channel, old, new = rows[-1]
    controller = [edge for edge in rows if edge[0]==18 and not edge[3]]
    receiver = [edge for edge in rows if edge[0]==13 and not edge[3]]
    ray = [edge for edge in rows if edge[0]==1]
    return ((source,family,model,channel,new)==(18,13,14,0,4) and old in (3,9)
            and controller[-2:]==[(18,13,14,0,1,old), rows[-1]]
            and receiver[-1:]==[(13,2,12,0,3,2)]
            and (visit.get("jail_slider", {}).get("line")==visit["rows"][-1][0] or
                 ([edge for edge in ray if not edge[3]][-1:]==[(1,0,0,0,41,39)]
                  and [edge for edge in ray if edge[3]][-1:]==[(1,0,0,1,1,15)]))
            and all(value!=token for _,_,value in visit["automatic"].values()))


# Native I2 on these three controllers is cleanup, not scene release.
TEMPLE_MOVIES = {
    ("water_20",37): (16,21,36,20186,"poloc_10"),
    ("plum_10",111): (32,45,110,20322,"poloc_20"),
    ("helic_20",66): (23,28,68,20401,"helic_30"),
}


def temple_playback(visit, actor, track=None):
    family, model, _, last, _ = TEMPLE_MOVIES[visit["level"].lower(), actor]
    rows = [k[1:] for _,_,k in visit["rows"] if k[1]==actor]
    if not rows or any(k[:4] != (actor,family,model,0) for k in rows):
        return False
    via = rows[0][-1]
    if via != 3 and not (actor == 111 and via == 9):
        return False
    path = [(1,via),(via,4)]
    if track is None:
        return visit["rows"][-1][2][1]==actor and [k[4:] for k in rows]==path
    if track == 20187:
        path.append((4,8))
    elif track != last:
        return False
    return [k[4:] for k in rows] in (path, path+[(path[-1][1],2)])


def rodeo_playback(visit, track=None):
    rows = [k[1:] for _,_,k in visit["rows"] if k[1]==62]
    path = [(62,22,29,0,1,3),(62,22,29,0,3,4)]
    if track is None:
        return rows == path and visit["rows"][-1][2][1:] == path[-1]
    if track == 20123:
        return rows == path + [(62,22,29,0,4,6)]
    return track == 20125 and rows in (path, path + [(62,22,29,0,4,2)])


def parse_trace(raw):
    """Preserve physical source line numbers and explicit restart boundaries."""
    visits = []
    visit = None
    previous = -1
    pending = None
    phase = None
    visit_frame = None
    movie = entry = guide = None
    g20 = None
    slide = False
    for line, row in enumerate(raw.decode("ascii").splitlines(), 1):
        p = row.split()
        require(not slide or p[:4]==["AUTO",str(previous),"SCENE","18"],
                "interrupted Jail slide")
        slide = False
        require(not g20 or p == ["AUTO", str(previous), "END_SCENE", "63", str(movie[1])],
                "interrupted GLob_20 handback")
        require(phase is None or p[:1] == ["APPLIED"], "unconfirmed phase diagnostics")
        require(not visit or not visit["credits"] or visit["boundary"] or p[:1]==["BOUNDARY"],
                "uncommitted credits dismissal")
        require(not visit or not visit.get("temple_exit") or visit["boundary"] or p[:1]==["BOUNDARY"],
                "uncommitted temple departure")
        require(not visit or not visit.get("rodeo_exit") or visit["boundary"] or p[:1]==["BOUNDARY"],
                "uncommitted mounted departure")
        if p[:1] == ["VISIT"]:
            require(len(p) == 3, "bad VISIT at line %d" % line)
            visit_frame = previous = number(p[1], 0xffffffff)
            visit = new_visit(level(p[2]))
            movie = entry = guide = None
            visits.append(visit)
            pending = None
            continue
        require(not visit or not visit["boundary"], "records after committed boundary")
        if visit and visit["temple"] and visit["temple"][-1]["event"] == "KEY":
            # EOF/restart can truncate the diagnostic pair, but no ordinary
            # records can run between two writes from the same flush.
            require(p[:1] in (["TEMPLE"], ["BOUNDARY"]), "interrupted temple kill receipt")
        if p[:1] == ["TEMPLE"]:
            require(visit_frame == 1, "temple requires a cold native visit")
            previous = temple_record(visit, p, previous, movie or entry or guide)
            pending = None
            continue
        if p[:1] == ["GUARDIAN"]:
            require(visit_frame is not None, "guardian requires a native visit")
            previous = guardian_record(visit, p, previous, pending, movie or entry or guide)
            pending = None
            continue
        if p[:1] == ["RELEASE"]:
            require(visit and len(p) == 6 and not movie and not entry and not guide,
                    "invalid release or active native sequence")
            frame, group = number(p[1], 0xffffffff), number(p[2], 999999999, 1)
            token, fighters = number(p[3], 0xffffffff, 1), number(p[4], 15, 1)
            phases = number(p[5], 0xffffffff)
            require(frame >= previous and all(r["token"] != token for r in visit["releases"]),
                    "out-of-order or duplicate release")
            applied = visit["applied"].values()
            scenes = [e for e, _, _ in applied if e in ("SCENE", "END_SCENE", "SCENE_TO_EXIT")]
            require(not scenes or scenes[-1] == "END_SCENE", "release during scene")
            if visit["guardian"]:
                terminal = visit["guardian"][-1]
                require(terminal["event"] == "END" and not phases and
                        (group, token) == (terminal["group"], terminal["token"]),
                        "release without matching guardian end")
            else:
                events = [e for e, g, t in applied if t == token and g == group and e != "FINALE"]
                require(not (group == 9001 and visit["level"].lower() == "helic_30" and "BOSS" in events),
                        "diagnostic guardian lock cannot release")
                require(len(events) == phases + 2 and events[0] in ("BOSS", "SCRIPT")
                        and events[-1] == "END_" + events[0] and all(e == "PHASE" for e in events[1:-1]),
                        "release without matching native encounter")
            visit["releases"].append(dict(frame=frame, group=group, token=token,
                                          fighters=fighters, phases=phases))
            previous, pending = frame, None
            continue
        if p[:1] == ["CREDITS"]:
            require(visit and len(p)==5 and not entry and
                    movie==(number(p[2],65536,1),number(p[3],0xffffffff,1)),
                    "credits require matching native playback")
            visit["credits"]=dict(tick=number(p[1],0xffffffff,1),caller=number(p[4],65536,1))
            continue
        if p[:1] == ["TEMPLE_EXIT"]:
            require(visit and len(p)==6 and movie and not entry and not guide,
                    "orphan temple departure")
            tick, actor, proxy, token, track = (number(v,0xffffffff,1) for v in p[1:])
            spec = TEMPLE_MOVIES.get((visit["level"].lower(),actor))
            require(spec and proxy==spec[2] and movie==(actor,token) and tick>=previous and
                    temple_playback(visit,actor,track), "wrong temple cast or plan")
            visit["temple_exit"] = dict(tick=tick,actor=actor,proxy=proxy,token=token,track=track)
            pending = None
            continue
        if p[:1] == ["RODEO_EXIT"]:
            require(visit and visit["level"].lower()=="rodeo_60" and len(p)==6 and
                    not entry and not guide, "orphan mounted departure")
            tick, caller, token, track, pilot = (number(v,0xffffffff,1) for v in p[1:])
            require(movie==(62,token) and pilot<=4 and tick>=previous and
                    (caller,track) in ((61,20125),(62,20123)) and rodeo_playback(visit,track),
                    "wrong mounted exit chain")
            visit["rodeo_exit"] = dict(tick=tick,caller=caller,token=token,track=track,pilot=pilot)
            pending = None
            continue
        if p[:1] == ["BOUNDARY"]:
            require(visit and len(p) == 5 and p[2] in ("EXIT","TEST_EXIT","WIPE","FINALE","DISMISS"),
                    "invalid native boundary")
            tick, event, target, group = number(p[1],0xffffffff,1), p[2], level(p[3]), number(p[4],999999999)
            if movie and movie[0]==62 and visit["level"].lower()=="rodeo_60":
                receipt = visit.get("rodeo_exit")
                require(tick>=previous and not group and ((event=="WIPE" and not receipt) or
                        (event=="EXIT" and target.lower()=="raycap" and receipt and receipt["tick"]==tick)),
                        "wrong mounted exit boundary")
            if movie and (visit["level"].lower(),movie[0]) in TEMPLE_MOVIES:
                dest = TEMPLE_MOVIES[visit["level"].lower(),movie[0]][4]
                receipt = visit.get("temple_exit")
                require(tick>=previous and not group and ((event=="WIPE" and not receipt) or
                        (event=="EXIT" and target.lower()==dest and receipt and receipt["tick"]==tick)),
                        "wrong temple exit boundary")
            if visit["guardian"]:
                require(tick >= previous and not group, "invalid guardian boundary")
            if visit["temple"]:
                require(tick >= previous and not group, "invalid temple boundary")
            require((event == "FINALE") == bool(group), "invalid terminal group")
            if visit["credits"]:
                require(event in ("DISMISS","FINALE") and visit["credits"]["tick"]==tick,
                        "credits boundary mismatch")
            else:
                require(event!="DISMISS" and (event!="FINALE" or not (movie or entry)),
                        "unsupported dismissal or finale during native sequence")
            require((target.lower() == visit["level"].lower()) == (event in ("WIPE","FINALE","DISMISS")),
                    "invalid boundary target")
            if movie and movie[0]==18 and visit["level"].lower()=="jail_20":
                require(tick>=previous and (event=="WIPE" or (event=="EXIT" and target.lower()=="learn_10")),
                        "wrong Jail departure boundary")
            if movie and movie[0]==55 and visit["level"].lower()=="rhop_10":
                require(tick>=previous and not group and (event=="WIPE" or
                        (event=="EXIT" and target.lower()=="end_10" and
                         razor_outro(visit, movie[1], exiting=True))), "wrong Razor departure boundary")
            visit["boundary"] = dict(tick=tick, event=event, target=target, group=group)
            pending = None
            continue
        if p[:1] in (["RETIRED"],["REMOVED"]):
            removed=p[0]=="REMOVED"
            require(visit and len(p)==(7 if removed else 6),"invalid boss retirement")
            frame = number(p[1],0xffffffff)
            require(frame>=previous,"out-of-order boss retirement")
            record=dict(frame=frame,actor=number(p[2],65536,1),
                family=number(p[3],999999999),model=number(p[4],999999999),
                maximum=number(p[-1],255,1))
            if removed:
                record["hp"]=number(p[5],record["maximum"],1)
            visit["removed" if removed else "retired"].append(record)
            previous,pending = frame,None
            continue
        if p[:1]==["CONTROL_BIT"]:
            require(visit and visit["level"].lower()=="helic_30" and
                    p[2:]==["13","2","12","17"],"invalid guardian controller bit")
            frame=number(p[1],0xffffffff,1)
            last=next((key for _,_,key in reversed(visit["rows"]) if key[1:5]==(13,2,12,0)),None)
            require(frame>=previous and last and last[5:]==(4,5),"unpaired guardian controller bit")
            visit["controller_bits"].append(dict(frame=frame,actor=13,family=2,model=12,bit=17))
            previous,pending = frame,None
            continue
        if p[:1] == ["PLACED"]:
            require(visit and len(p)==4, "invalid regroup record")
            frame, alive, moved = number(p[1],0xffffffff), number(p[2],15), number(p[3],15)
            require(frame >= previous and not (moved & ~alive), "invalid regroup placement")
            visit["placements"].append((frame,alive,moved))
            previous, pending = frame, None
            continue
        if p[:1] == ["PHASE"] and len(p) == 4:
            require(pending and number(p[3],65535,1) == visit["rows"][-1][2][-1],
                    "invalid native phase edge")
            phase = ("PHASE", number(p[1],999999999,1), number(p[2],0xffffffff,1))
            continue  # Derived diagnostics never create mapping evidence.
        if p[:1] == ["ENTRY"]:
            require(len(p)==4 and pending and number(p[1],0xffffffff)==previous,
                    "orphan or invalid scripted entry")
            actor = number(p[3],65536,1)
            _,source,_,_,channel,old,new = visit["rows"][-1][2]
            if p[2]=="BEGIN":
                require(not entry and actor==source and not channel and old==4 and new==2,
                        "invalid scripted entry transition")
                entry = actor
            else:
                require(p[2]=="END" and entry==actor and
                        ((not channel and actor==source and old==2) or (channel and new==4)),
                        "scripted entry handoff mismatch")
                entry = None
            visit["entries"].append((previous,p[2],actor))
            # A single hero reflex can also release a nested movie.
            if not (movie and channel and old==14 and new==4):
                pending = None
            continue
        if p[:1] == ["DIALOGUE"]:
            require(len(p) == 5 and pending and not movie and not entry and
                    number(p[1], 0xffffffff) == previous, "orphan or overlapping dialogue")
            actor, token = number(p[3], 65536, 1), number(p[4], 0xffffffff, 1)
            level_name, source, family, model, channel, old, new = visit["rows"][-1][2]
            require(level_name.lower() == "learn_10" and source == actor and actor in GUIDES and
                    (not guide or guide[0] == actor) and
                    (family, model, channel) == (23, 32, 0), "unexpected guide identity")
            if p[2] in ("BEGIN", "NEXT"):
                require((old, new) == (4, 11) and (p[2] == "NEXT") == bool(guide) and
                        all(row["token"] != token for row in visit["dialogue"]),
                        "wrong guide page or reused token")
                if guide:
                    prior = next((edge[5:] for _, _, edge in reversed(visit["rows"][:-1])
                                  if edge[1:5] == (actor, 23, 32, 0)), None)
                    require(prior == (11, 4), "missing guide redraw")
                tag, _, count = GUIDES[actor]
                ordinal = guide[2]+1 if guide else 1
                tagged = token >= 0xa0000000
                require(ordinal <= count and (not guide or tagged == guide[3]) and
                        ((tagged and (token & 0xff000000) == (tag | ordinal<<24) and token & 0xffffff)
                         or (not tagged and actor==54)), "wrong guide token or ordinal")
                guide = actor, token, ordinal, tagged
                action = "SCENE" if p[2] == "BEGIN" else "NEXT_PAGE"
            else:
                require(guide and token == guide[1] and ((p[2] == "END" and (old, new) == (11, 5))
                        or (p[2] == "CANCEL" and (old, new) not in ((11, 5), (11, 4), (4, 11)))),
                        "invalid guide release")
                guide = None
                action = "END_SCENE"
            visit["automatic"][pending] = action, actor, token
            visit["dialogue"].append(dict(frame=previous, event=p[2], actor=actor, token=token))
            pending = None
            continue
        if p[:1] == ["G20_RETURN"]:
            require(len(p) == 5 and visit and visit["level"].lower() == "glob_20" and
                    movie == (63, number(p[2], 0xffffffff, 1)) and not guide and not entry,
                    "unowned GLob_20 handback")
            frame = number(p[1], 0xffffffff)
            g20 = (number(p[3], 6), number(p[4], 39))
            require(frame >= previous and glob20_playback(visit, movie[1], g20),
                    "wrong GLob_20 track or control")
            pending, previous = line, frame
            continue
        if p[:1] == ["JAIL_SLIDE"]:
            require(len(p)==6 and pending==line-1 and visit and visit["level"].lower()=="jail_20"
                    and not (entry or movie or guide or visit.get("jail_slider"))
                    and visit["rows"][-1][2][1:] in ((18,13,14,0,3,4),(18,13,14,0,9,4))
                    and number(p[1],0xffffffff,1)==previous and
                    previous-number(p[2],previous,1)<=1, "invalid Jail slide edge or wait")
            require(re.fullmatch(r"[1-9][0-9]{0,19}",p[5]) and int(p[5])<2**64,
                    "invalid Jail slider lease")
            visit["jail_slider"] = dict(line=pending, frame=int(p[2]), seat=number(p[3],4,2),
                                        owner=number(p[4],0xffffffff,1), lease=int(p[5]))
            slide = True
            continue
        if p[:1] == ["AUTO"]:
            require(len(p)==5 and pending and number(p[1],0xffffffff)==previous,
                    "orphan or invalid automatic scene")
            actor,token = number(p[3],65536,1),number(p[4],0xffffffff,1)
            name,source,family,model,channel,old,new = visit["rows"][-1][2]
            if p[2]=="SCENE":
                playback = actor==source and not channel and old in (5,6) and new==4
                if name.lower()=="rodeo_60" and actor==62:
                    playback = not entry and rodeo_playback(visit) and all(
                        tag[2]!=token for tag in visit["automatic"].values())
                if (name.lower(),actor) in TEMPLE_MOVIES:
                    playback = not entry and temple_playback(visit,actor)
                if name.lower()=="ski_60" and actor==46:
                    playback = ski_movie_edge(visit, True)
                if name.lower()=="ski_10" and actor==55:
                    playback = not entry and ski_rescue_edge(visit, True, token)
                if name.lower()=="ski_10" and actor==68:
                    playback = not entry and ski_waypoint_edge(visit, True, token)
                if name.lower()=="rhop_10" and actor==51:
                    playback = razor_movie_edge(visit, True, token)
                if name.lower()=="rhop_10" and actor==55:
                    playback = not entry and razor_outro(visit, token)
                if name.lower()=="jail_20" and actor==18:
                    playback = not entry and jail_playback(visit, token)
                if name.lower()=="vulca_20" and actor in (61,70):
                    playback = not entry and vulca_playback(visit, actor, token, True)
                if name.lower()=="learn_10" and actor==51:
                    playback = not entry and learn_waypoint(visit, token, True)
                if name.lower()=="glob_20" and actor==63:
                    playback = not entry and glob20_playback(visit, token)
                if (name.lower()=="learn_10" and actor in LEARN_MOVIES and
                        (source,family,model,channel,new)==(1,0,0,1,14)):
                    playback=learn_playback(visit["rows"],actor,previous)
                if (name.lower()=="helic_30" and actor==25 and
                        (source,family,model,channel,new)==(1,0,0,1,14) and visit["controller_bits"]):
                    start = visit["controller_bits"][-1]["frame"]
                    relevant = [(t,k[1:]) for _,t,k in visit["rows"][:-1] if t>=start and
                                ((k[1]==25 and not k[4]) or (k[1]==1 and k[4]))]
                    controllers = [k for _,k in relevant if k[0]==25]
                    playback = (relevant[-1:]==[(previous,(25,16,20,0,6,4))] and
                                controllers[-2:]==[(25,16,20,0,1,6),(25,16,20,0,6,4)])
                require(not movie and not guide and playback,
                        "invalid playback transition")
                movie = actor,token
            else:
                returned = ((not channel and actor==source and old==4) or (channel and old==14))
                if movie==(actor,token) and not channel and actor==source and (old,new)==(8,2):
                    # The automatic OLD_THX skip track remains active in I8.
                    # Require this movie's own 6->4, 4->8 and 8->2 edges.
                    start = next(line for line, tag in reversed(visit["automatic"].items())
                                 if tag==("SCENE",actor,token))
                    changes = [k[2:] for ln,_,k in visit["rows"]
                               if ln>=start and k[1]==actor and not k[4]]
                    returned = changes == [(family,model,0,6,4), (family,model,0,4,8),
                                           (family,model,0,8,2)]
                if (name.lower(),actor) in TEMPLE_MOVIES:
                    returned = False
                if name.lower()=="ski_60" and actor==46:
                    returned = ski_movie_edge(visit, False)
                if name.lower()=="ski_10" and actor==55:
                    returned = movie==(actor,token) and ski_rescue_edge(visit, False, token)
                if name.lower()=="ski_10" and actor==68:
                    returned = movie==(actor,token) and ski_waypoint_edge(visit, False, token)
                if name.lower()=="vulca_20" and actor in (61,70):
                    returned = movie==(actor,token) and vulca_playback(visit, actor, token, False)
                if name.lower()=="learn_10" and actor==51:
                    returned = movie==(actor,token) and learn_waypoint(visit, token, False)
                if name.lower()=="glob_20" and actor==63:
                    returned = g20 is not None
                    g20 = None
                if name.lower()=="rhop_10" and actor==51:
                    returned = movie==(actor,token) and razor_movie_edge(visit, False, token)
                require(name.lower()!="jail_20" or actor!=18, "Jail departure ends at transfer")
                require(name.lower()!="rodeo_60" or actor!=62, "mounted departure ends at transfer")
                require(name.lower()!="rhop_10" or actor!=55, "Razor departure ends at transfer")
                require(p[2]=="END_SCENE" and movie==(actor,token) and returned,
                        "automatic scene handoff mismatch")
                movie = None
            visit["automatic"][pending] = p[2],actor,token
            pending = None
            continue
        if p[:1] == ["APPLIED"]:
            require(len(p) == 5 and pending is not None and
                    number(p[1], 0xffffffff) == previous and p[2] in EVENTS,
                    "orphan or invalid APPLIED at line %d" % line)
            visit["applied"][pending] = (p[2], number(p[3], 999999999, 1),
                                          number(p[4], 0xffffffff, 1))
            require(phase == (visit["applied"][pending] if p[2] == "PHASE" else None),
                    "native phase diagnostic mismatch")
            phase = None
            pending = None
            continue
        require(len(p) == 9 and p[0] == "EDGE", "bad trace line %d" % line)
        frame = number(p[1], 0xffffffff)
        name = level(p[2])
        if visit is None:
            visit = new_visit(name)
            visits.append(visit)
        require(frame >= previous and visit["level"] == name,
                "missing VISIT at host restart or map change")
        require(not visit["temple"] or frame > visit["temple"][-1]["frame"],
                "edge after temple frame flush")
        previous, pending = frame, line
        actor = number(p[3], 1000000, 1)
        family, model = (number(v, 999999999) for v in p[4:6])
        channel = number(p[6], 1)
        old, new = number(p[7], 65535), number(p[8], 65535, 1)
        require(old != new, "unchanged behavior")
        visit["rows"].append((line, frame, (name, actor, family, model, channel, old, new)))
    require(phase is None, "unfinished phase diagnostic")
    require(not g20, "unfinished GLob_20 handback")
    require(not slide, "unfinished Jail slide")
    require(visits, "empty trace")
    require(not visit["credits"] or visit["boundary"],"unfinished credits dismissal")
    for visit in visits:
        check_guardian_visit(visit)
        check_temple_visit(visit)
        for opening,(event,actor,_) in visit["automatic"].items():
            if event=="SCENE" and visit["level"].lower()=="rodeo_60" and actor==62:
                require(visit["boundary"] and not any(i>=opening for i in visit["applied"]),
                        "unfinished or mixed mounted movie")
            if event=="SCENE" and (visit["level"].lower(),actor) in TEMPLE_MOVIES:
                require(visit["boundary"] and not any(i>=opening for i in visit["applied"]),
                        "unfinished or mixed temple movie")
    return visits


def edges(raw):
    for visit in parse_trace(raw):
        for line, _, edge in visit["rows"]:
            yield line, edge


def reviews(raw):
    labels = {}
    for line in raw.splitlines():
        p = line.split()
        if not p or p[0].startswith("#"):
            continue
        require(len(p) == 4 and re.fullmatch("[a-f0-9]{64}", p[0])
                and p[2] in EVENTS, "expected SHA256 line EVENT group")
        key = (p[0], number(p[1], 0xffffffff, 1))
        require(key not in labels, "duplicate annotation")
        labels[key] = (p[2], number(p[3], 999999999, 1))
    return labels


def replay(sequence, wiped=False, boundary=None):
    outer = scene = terminal = final = None
    until_exit = False
    for event, group in sequence:
        require(not final, "mapped event after finale")
        if event in ("SCENE","SCENE_TO_EXIT"):
            require(scene is None, "overlapping scenes")
            scene = group
            until_exit = event == "SCENE_TO_EXIT"
        elif event == "END_SCENE":
            require(scene == group and not until_exit, "unmatched scene end")
            scene = None
        elif event in ("BOSS", "SCRIPT"):
            require(outer is None, "overlapping encounters")
            outer, terminal = (event, group), None
        elif event == "PHASE":
            require(outer and outer[1] == group, "phase outside its encounter")
        elif event in ("END_BOSS", "END_SCRIPT"):
            require(outer == (event[4:], group), "unmatched encounter end")
            outer, terminal = None, group
        elif event == "FINALE":
            require(not scene and not outer and terminal == group,
                    "finale needs a matching explicit terminal event")
            final = group
    if not wiped and until_exit:
        require(boundary and boundary["event"] == "EXIT", "scene needs a natural exit")
        scene = None
    require(wiped or (not outer and not scene), "missing terminal edge")
    # A wipe cancels even a dispatch on the last simulation step.
    return None if wiped else final


def compile_events(traces, review="", expected=(), require_final=False):
    """Return canonical C rules and a report. A scan without reviews emits no rules."""
    labels = reviews(review)
    rules, observations, seen, first = {}, Counter(), set(), {}
    destinations = {}
    visits, finals, reviewed, completed, spellings = [], set(), set(), set(), {}
    for raw in traces:
        digest = hashlib.sha256(raw).hexdigest()
        require(digest not in seen, "duplicate trace")
        seen.add(digest)
        for index, visit in enumerate(parse_trace(raw), 1):
            events = []
            name = visit["level"]
            canonical = spellings.setdefault(name.lower(),name)
            wiped = (visit["boundary"] or {}).get("event") == "WIPE"
            for line, _, edge in visit["rows"]:
                edge = first.setdefault(edge_key(edge),(canonical,)+edge[1:])
                observations[edge] += 1
                tag = labels.pop((digest, line), None)
                if tag:
                    require(rules.setdefault(edge, tag) == tag, "edge has conflicting meanings")
                    events.append(tag)
                    if not wiped:
                        completed.add(edge)
                        if tag[0]=="SCENE_TO_EXIT":
                            boundary=visit["boundary"]
                            require(boundary and boundary["event"]=="EXIT","scene needs a natural exit")
                            target=boundary["target"].lower()
                            require(destinations.setdefault(edge,target)==target,
                                    "ambiguous cinematic destination")
            final = replay(events,wiped,visit["boundary"])
            if final:
                reviewed.add((canonical, final))
            if visit["boundary"] and final:
                require(not visit["credits"], "credits cannot verify a reviewed AI finale")
                require(visit["boundary"]["event"] == "FINALE" and
                        visit["boundary"]["group"] == final, "uncommitted finale")
                finals.add((canonical, final))
            visits.append(dict(sha256=digest, visit=index, level=name,
                                automatic=len(visit["automatic"]),entries=visit["entries"],retired=visit["retired"],
                                 removed=visit["removed"],controller_bits=visit["controller_bits"],
                                 guardian=visit["guardian"], temple=visit["temple"],
                               credits=visit["credits"], releases=visit["releases"], dialogue=visit["dialogue"],
                               edges=len(visit["rows"]), applied=len(visit["applied"]),
                               reviewed=len(events), events=dict(Counter(e for e, _ in events)),
                               final_group=final, boundary=visit["boundary"],
                               regroups=len(visit["placements"]),
                               incomplete_regroups=sum(a != m for _,a,m in visit["placements"])))
            if "temple_exit" in visit:
                visits[-1]["temple_exit"] = visit["temple_exit"]
            if "rodeo_exit" in visit:
                visits[-1]["rodeo_exit"] = visit["rodeo_exit"]
    require(visits, "no traces supplied")
    require(not labels, "annotation did not match a supplied native edge")
    require(completed == set(rules), "mapped edge only appears during a wiped visit")
    require(len(rules) <= 256, "native rule table limit exceeded")
    require(len(reviewed) <= 1, "conflicting finale groups or levels")
    require(not require_final or finals, "no verified finale")
    require(sum(v["reviewed"] for v in visits) == sum(observations[k] for k in rules),
            "review every occurrence of each mapped edge across all visits")
    expected = {spellings.get(level(s).lower(),s) for s in expected}
    recorded = {spellings[v["level"].lower()] for v in visits if v["edges"]}
    mapped = {k[0] for k in rules}
    report = dict(visits=visits, rules=len(rules), traced=sorted(recorded),
                  mapped=sorted(mapped), untraced=sorted(expected - recorded),
                  without_rules=sorted((expected | recorded) - mapped),
                  reviewed_finales=sorted(reviewed), verified_finales=sorted(finals))
    out = "".join(" ".join(map(str, k + rules[k])) +
                  (" "+destinations[k] if k in destinations else "") + "\n" for k in sorted(rules))
    return out, report


COLUMNS = ("sha256", "line", "visit", "frame", "level", "actor", "family", "model",
           "channel", "old", "new", "occurrences", "event", "group")


def worksheet(traces):
    """Keep each occurrence reviewable. Sort rare edges first in each visit."""
    rows, counts = [], Counter()
    for raw in traces:
        digest = hashlib.sha256(raw).hexdigest()
        for index, visit in enumerate(parse_trace(raw), 1):
            for line, frame, edge in visit["rows"]:
                counts[edge_key(edge)] += 1
                rows.append((digest, line, index, frame, edge))
    rows.sort(key=lambda r: (r[4][0], r[0], r[2], counts[edge_key(r[4])], r[3], r[1]))
    for digest, line, index, frame, edge in rows:
        yield tuple(map(str, (digest, line, index, frame) + edge + (counts[edge_key(edge)], "", "")))


def read_labels(traces, stream):
    catalog = {row[:2]: row[:-2] for row in worksheet(traces)}
    table = csv.reader(stream)
    require(tuple(next(table, [])) == COLUMNS, "unexpected worksheet header")
    approved = []
    for record in table:
        row = tuple(record)
        require(len(row) == len(COLUMNS) and catalog.pop(row[:2], None) == row[:-2],
                "edited, repeated or stale evidence in worksheet row %d" % table.line_num)
        if any(row[-2:]):
            require(row[-2] in EVENTS, "unknown event in row %d" % table.line_num)
            number(row[-1], 999999999, 1)
            approved.append(" ".join(row[:2] + row[-2:]))
    require(not catalog, "worksheet incomplete or captured evidence changed")
    return "\n".join(approved)


def check_applied(traces, rule_text, require_final=False):
    """Compare an independent native replay with exact compiled edges."""
    rules = {}
    destinations = {}
    for row in rule_text.splitlines():
        p = row.split()
        if not p or row.startswith("#"):
            continue
        require(len(p) in (9,10) and p[7] in EVENTS and
                (len(p)==10)==(p[7]=="SCENE_TO_EXIT"), "invalid compiled rule")
        edge = next(edges(("EDGE 1 " + " ".join(p[:7])).encode("ascii")))[1]
        require(edge_key(edge) not in rules, "duplicate compiled edge")
        rules[edge_key(edge)] = (p[7], number(p[8], 999999999, 1))
        if len(p)==10:
            destinations[edge_key(edge)] = level(p[9]).lower()
            require(destinations[edge_key(edge)] != p[0].lower(), "invalid scene destination")
    require(0 < len(rules) <= 256, "invalid native rule count")
    hits, finals, seen, boundaries = Counter(), set(), set(), Counter()
    canceled = 0
    for raw in traces:
        digest = hashlib.sha256(raw).digest()
        require(digest not in seen, "duplicate validation trace")
        seen.add(digest)
        for visit in parse_trace(raw):
            opened, tokens, events = {}, set(), []
            boundary = visit["boundary"]
            wiped = (boundary or {}).get("event") == "WIPE"
            regroups = Counter(frame for frame,alive,moved in visit["placements"] if alive and alive == moved)
            intro = []
            for line, frame, edge in visit["rows"]:
                edge = edge_key(edge)
                # The installed OLD_THX skip plan returns from I8. Require
                # the full controller path to the configured I2 handback.
                if edge[:5] in (("helic_30",30,16,20,0), ("learn_10",49,20,29,0),
                                ("rodeo_10",32,22,29,0)):
                    intro.append(edge[5:])
                    if intro[-4:] == [(1,6),(6,4),(4,8),(8,2)] and edge not in rules:
                        normal = edge[:5] + (4,2)
                        start = rules.get(edge[:5] + (1,6))
                        if start and start[0] == "SCENE" and rules.get(normal) == ("END_SCENE",start[1]):
                            edge = normal
                tag = rules.get(edge)
                applied = visit["applied"].get(line)
                if not tag and not applied:
                    continue
                require(applied and applied[:2] == tag,
                        "native rule missing or different at %s line %d" % (edge[0], line))
                event, group, token = applied
                if event in ("END_BOSS", "END_SCRIPT") and not wiped:
                    require(any((r["group"], r["token"]) == (group, token)
                                for r in visit["releases"]), "missing native encounter release")
                slot = "scene" if event in ("SCENE", "SCENE_TO_EXIT", "END_SCENE") else "outer"
                if event=="SCENE_TO_EXIT" and not wiped:
                    require(boundary and boundary["event"]=="EXIT" and
                            boundary["target"].lower()==destinations[edge], "unexpected scene exit")
                if event in ("BOSS", "SCRIPT", "SCENE", "SCENE_TO_EXIT", "GATHER"):
                    require(token not in tokens, "reused native event token")
                    tokens.add(token)
                    if event != "GATHER":
                        opened[slot] = token
                    elif not wiped:
                        require(regroups[frame] > 0, "regroup missing or incomplete")
                        regroups[frame] -= 1
                else:
                    require(opened.get(slot) == token, "native token changed during event")
                events.append(tag)
                if wiped:
                    canceled += 1
                else:
                    hits[edge] += 1
            final = replay(events,wiped,boundary)
            if boundary:
                boundaries[boundary["event"]] += 1
                # Credits provenance spans engine processes and is validated
                # by the supervisor. It cannot certify a reviewed AI finale.
                if not visit["credits"]:
                    require((final or 0) == boundary["group"], "native finale boundary mismatch")
            if final:
                require(boundary, "finale dispatched without native completion")
                require(not visit["credits"], "credits cannot verify a reviewed AI finale")
                finals.add((visit["level"].lower(), final))
    require(len(finals) <= 1, "conflicting native finales")
    require(not require_final or finals, "no applied finale")
    missing = [" ".join(map(str, k + rules[k])) for k in sorted(rules.keys() - hits.keys())]
    require(not missing, "rules never exercised: " + ", ".join(missing))
    return dict(applied=sum(hits.values()), canceled_by_wipe=canceled, exercised_rules=len(hits),
                applied_finales=sorted(finals), boundaries=dict(boundaries))


def read_traces(paths):
    result = []
    for path in paths:
        files = sorted(path.glob("*.trace")) if path.is_dir() else [path]
        require(files, "no .trace files in " + str(path))
        result.extend(p.read_bytes() for p in files)
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("traces", type=Path, nargs="+")
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--review", type=Path)
    mode.add_argument("--worksheet", type=Path)
    mode.add_argument("--labels", type=Path)
    mode.add_argument("--check-applied", type=Path)
    parser.add_argument("--rules", type=Path)
    parser.add_argument("--expect", action="append", default=[], metavar="LEVEL")
    parser.add_argument("--require-finale", action="store_true")
    args = parser.parse_args()
    try:
        traces = read_traces(args.traces)
        if args.check_applied:
            require(not args.rules and not args.expect, "use a separate scan for coverage")
            report = check_applied(traces, args.check_applied.read_text(encoding="ascii"),
                                   args.require_finale)
        else:
            labels = args.review.read_text(encoding="ascii") if args.review else ""
            if args.labels:
                with args.labels.open(encoding="utf-8-sig", newline="") as stream:
                    labels = read_labels(traces, stream)
            out, report = compile_events(traces, labels, args.expect, args.require_finale)
            if args.worksheet:
                require(not args.rules, "review the worksheet before compiling rules")
                with args.worksheet.open("x", encoding="ascii", newline="") as stream:
                    writer = csv.writer(stream)
                    writer.writerow(COLUMNS)
                    writer.writerows(worksheet(traces))
            if args.rules:
                require(out, "no reviewed native edges to write")
                with args.rules.open("x", encoding="ascii", newline="\n") as f:
                    f.write(out)
        print(json.dumps(report, indent=2, sort_keys=True))
    except (ValueError, OSError, csv.Error) as exc:
        parser.error(str(exc))


if __name__ == "__main__":
    main()
