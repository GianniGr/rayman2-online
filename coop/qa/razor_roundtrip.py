"""Strict native lifecycle for the victory reader. No award or pool synthesis."""
from collections import defaultdict

from campaign.compile_events import require
from qa.razor_intermission import (Edge, Frame, Loss, PROFILE, RETURN_SITE,
                                   arena_subget, body_check, event_check, groups, movie_cleanup,
                                   movie_token, movie_window)


def verify(visit, setup, report, world, scenes, living, calls, hits, returns, first, native, scales,
           *, contacts=None):
    """Return only the validated inactive range. All clocks except WORLD are local."""
    require(native is not None and scales is not None, "missing native C2 evidence")
    start, reset, last = setup["activation"], report["arena"], setup["paired"]
    death = (report.get("terminal") or {}).get("frame")
    window = movie_window(visit)
    require(reset and reset+1 <= last and len(returns) == 3 and not visit["applied"] and
            not visit["releases"] and not any(r["actor"] == 20 and r["frame"] <= reset+1
            for r in visit["removed"] + visit["retired"]), "missing earned arena")
    third = max(returns)
    life, cap = hits[min(returns)][:2]
    require(cap in (24, 36, 48, 60) and life > 0 and
            all(hits[t] == (life, cap-2*i, cap-2*i-2, 2, 0, returns[t].owner)
                for i, t in enumerate(sorted(returns))), "unverified return life")
    expected_scale = [f"SCALE Rhop_10 {t+1} 20 Rhop SUN_Rhop_MK1 {cap//12-1} 24 {hp} 24 {new} {cap} 0 0"
                      for t, hp, new in ((start, 24, cap), (reset, 18, 3*cap//4)) if cap != 24]
    actual_scale = []
    for row in scales:
        p = row.split()
        require(len(p) == 14 and p[:2] == ["SCALE", "Rhop_10"], "malformed scaling evidence")
        if int(p[3]) == 20:
            actual_scale.append(row)
    require(actual_scale == expected_scale, "unverified shell scaling")
    trace, watches = defaultdict(list), defaultdict(list)
    for _, t, (_, uid, fam, model, reflex, a, b) in visit["rows"]:
        if uid in PROFILE:
            p = PROFILE[uid]
            require((fam, model) == p[:2] and reflex in (0, 1) and a != b and
                    1 <= min(a, b) <= max(a, b) <= p[2+reflex], "wrong C2 cast or edge")
            trace[t].append(Edge(uid, reflex, a, b, p[2+reflex], 1))
    for line in calls:
        _, stamp, actor, rule, op, result = line.split()
        watches[int(stamp), int(actor)].append((int(rule), op, int(result)))
    phases, marks = {}, {}
    plan = page = advance = away = dialogue = 0
    expected_hp, maximum = 10, 0
    previous = None
    rule, cursor = RETURN_SITE[returns[third].phase]

    def mark(key, after=None):
        require(key not in marks and (not after or after in marks), f"misordered {key} at {t}")
        marks[key] = t

    def watched(actor, rule, op):
        require((rule, op, -1) in watches[t, actor], f"missing #{actor} {op} at {t}")

    for t, rows, frame, shell, speaker, movie, c in groups(native):
        token = movie_token(window, t)
        actor = 51 if token else 50 if t < start else 55
        require(t <= last and frame == Frame(first+t-1, scenes[t],
                actor if scenes[t] else 0, 0, 1), f"wrong OSRI1 pair at {t}")
        if window and t == window["play"]:
            require(movie.custom & (1 << 27), "unarmed #51 self bit")
        require([e for e in rows if isinstance(e, Edge)] == trace[t], f"edge mismatch at {t}")
        if start <= t <= (death or last):
            require(living[t] and scenes[t] == token and (not token or t not in hits) and
                    (t > reset+1 or world[t]["owners"] == world[start]["owners"]),
                    f"lost roster or unexpected scene at {t}")
        if t in (start+1, reset+1):
            expected_hp, maximum = (cap if t == start+1 else 3*cap//4), cap
        pending = observed = mailbox = False
        forced = {}
        sector = []
        for e in rows:
            if pending and t not in returns:
                require(isinstance(e, Loss), f"interrupted SUBGET at {t}")
            if isinstance(e, Loss):
                require(pending and not observed and e.same == 1 and hits.get(t) == e[:6] and
                        e.cause == (2 if e.owner else 0) and e.life == life, f"unmatched loss at {t}")
                pending, observed = False, True
                continue
            if isinstance(e, Edge):
                k = e.id, e.reflex
                require(phases.get(k, e.old) == e.old, f"broken native edge at {t}")
                phases[k] = e.new
                if e.id == 18:
                    require(t == 1 and e[1:4] == (1, 1, 2), "wrong gate")
                    mark("gate")
                if e.id == 51:
                    key = {(1, 6): "start", (6, 4): "play", (4, 2): "finish"}.get((e.old, e.new))
                    require(key and marks.get(key+"_call") == t, f"unexpected C2 route at {t}")
                    mark(key)
                if e.id == 49:
                    if (e.old, e.new) == (1, 2):
                        if "cleanup" in marks:
                            mark("settled", "cleanup")
                        else:
                            mark("dialogue", "off")
                    elif (e.old, e.new) == (2, 1):
                        mark("closing", "finish")
                    else:
                        require("dialogue" in marks and "finish" not in marks and
                                {e.old, e.new} == {2, 3}, "unexpected dialogue")
                        if e.new == 3:
                            require(mailbox, "unbound dialogue edge")
                            mailbox = False
                            dialogue += 1
                if e.id != 20:
                    continue
                if e.reflex:
                    if t == third:
                        require(observed and (e.old, e.new) == (2, 3), "missing third R3")
                        mark("R3")
                        watched(20, rule, "eProc_ChangeMyComportReflex")
                        watched(20, rule, "eMetaAction_ExecuteAction")
                    elif third < t <= reset+1:
                        if (e.old, e.new) == (3, 2):
                            mark("R2", "R3")
                        else:
                            require(t == reset+1 and (e.old, e.new) == (2, 1), "wrong C2 reflex")
                            mark("R1", "ready")
                elif e.new == 24:
                    require(e.old == returns[third].phase and marks.get("entry_call") == t, "wrong I24")
                    mark("entry", "R2")
                elif e.old == 24 or e.new == 6:
                    require((e.old, e.new) == (24, 6) and marks.get("handoff_call") == t and
                            0 <= reset-t <= 2, "wrong I24 exit")
                    mark("handoff", "killed")
                elif e.old == 6:
                    require(t == reset+1 and e.new == 8, "wrong I6 exit")
                    watched(20, 2, "eProc_ChangeMyComportAndMyReflex")
                    mark("ready", "reset_max")
                elif e.new == 12:
                    require(t == death and observed and not expected_hp and
                            e.old == (15 if hits[t][-1] else 9), "unearned terminal edge")
                    mark("terminal", "ready")
                elif third <= t <= reset+1:
                    raise ValueError(f"unexplained shell edge at {t}")
                continue

            event_check(t, e, phases)
            if t < start:
                require(e.target != 20 or e.op not in ("SUB", "SUBGET", "SET", "MAX"), "early mutation")
                continue
            op, caller, target = e.op, e.caller, e.target
            site = e.rule, e.cursor, e.arg
            if op == "WAIT" and target == 51:
                require(caller == 51 and e.intel == 2 and e.signal == 104 and
                        site in ((1, 46, 30), (1, 50, 10)), "wrong controller wait")
                watched(51, 1, "eMetaAction_FrozenWait")
                key, after = ("wait30", "settled") if e.arg == 30 else ("wait10", "wait30")
                require(marks.get(after, t) < t, "misordered controller wait")
                mark(key, after)
            if (op, caller, target) == ("MAX", 51, 49):
                require("dialogue" in marks and "finish" not in marks and
                        (e.intel, e.rule, e.cursor) == (4, 3, 396) and
                        e.maximum == e.signal == e.arg and e.arg in (120, 130), "wrong C2 mailbox")
                if e.arg == 120:
                    require(not mailbox and dialogue < 6 and plan == (1, 4, 7, 11, 18, 19)[dialogue],
                            "wrong dialogue plan")
                    mailbox = True
            if target == 20:
                if op in ("SET", "MAX"):
                    initial, ismax = t == start, op == "MAX"
                    prefix = "init" if initial else "reset"
                    value = 24 if initial or ismax else 18
                    require((initial or t == reset) and caller == 20 and e.intel == (20 if initial else 6)
                            and site == (1, (18 if initial else 36)+3*ismax, value), "wrong native setter")
                    mark(prefix+("_max" if ismax else "_set"), prefix+"_set" if ismax else
                         (None if initial else "handoff"))
                    if ismax:
                        maximum = value
                    else:
                        expected_hp = value
                elif op in ("SUB", "SUBGET"):
                    require(not pending and not observed and caller == 20 and t in hits and
                            hits[t][1] == expected_hp, "unmatched subtraction")
                    if t in returns:
                        require(op == "SUB" and e.intel == returns[t].phase and
                                site == (*RETURN_SITE[e.intel], 2), "wrong rebound site")
                    else:
                        require(t > reset+1 and contacts is not None, f"unbound arena loss at {t}")
                        arena_subget(t, hits[t], contacts.get(t, []), watches[t, 20],
                                     trace[t], living[t], e)
                    pending, expected_hp = True, hits[t][2]
                elif op == "CHANGE_CALL" and third <= t <= reset:
                    if e.intel == 24:
                        require(site == (1, 21, 69) and marks.get("on", t) < t, "early handoff")
                        mark("handoff_call", "killed")
                    else:
                        require(site == (rule, cursor+16, 69), "wrong third dispatch")
                        mark("entry_call", "R3")
                    watched(20, e.rule, "eProc_ChangeMyComport")
                elif op == "WAIT" and e.intel == 24:
                    require(caller == 20 and site == (1, 19, 100), "wrong gate wait")
                    watched(20, 1, "eMetaAction_FrozenWait")
                    mark("wait", "entry")
                elif op == "CLEAR" and "off" in marks and "on" not in marks:
                    require(e.before == e.after == previous.flags, "bad CLEAR")
                    mark("clear", "off")
                elif "off" in marks and "on" not in marks:
                    require(op in ("FORCED_ON", "ACTIVATE"), "unexpected inactive mutation")
                require((e.hp, e.maximum) == (expected_hp, maximum), f"wrong native pool at {t}")
            if target == 55 and op == "FORCED_ON" and death and t >= death:
                require(target not in forced, "duplicate ending force")
                forced[target] = e
            if target == 55 and op == "ACTIVATE":
                f = forced.pop(target, None)
                require(caller == 20 and (e.intel, e.reflex) == (12, 2) and site == (1, 21, 1)
                        and e.after & 7 == 6 and f and f[4:8] == e[4:8] and
                        "outro_off" not in marks, "wrong ending activation")
                watched(20, 1, "eProc_ActivateObject")
                if "outro" not in marks:
                    require(e.before & 7 == 0 and e.after == e.before | 6, "inactive ending expected")
                    mark("outro", "terminal")
                    outro_flags = e.after
                else:
                    step = t - marks["outro"]
                    require(step in (1, 2) and e.before == e.after == outro_flags and
                            phases.get((55, 0)) == (6 if step == 1 else 4), "wrong ending reassertion")
                    mark("repeat"+str(step), "outro" if step == 1 else "repeat1")
            if target not in (18, 20, 49, 51):
                continue
            if op in ("FORCED_ON", "FORCED_OFF"):
                require(target not in forced, "duplicate forced toggle")
                forced[target] = e
            if op in ("ACTIVATE", "DEACTIVATE"):
                on = op == "ACTIVATE"
                f = forced.pop(target, None)
                require(f and f.op == ("FORCED_ON" if on else "FORCED_OFF") and f[4:8] == e[4:8]
                        and e.before & 7 == (0 if on else 6) and e.after == e.before ^ 6
                        and e.arg == int(on), f"missing paired toggle at {t}")
                watched(caller, e.rule, "eProc_ActivateObject" if on else "eProc_DesactivateObject")
                if target == 20 and caller == 55:
                    require(death and t >= death and not on and scenes[t] and
                            (e.intel, e.rule, e.cursor, e.signal, e.hp) == (4, 3, 891, 1501, 0) and
                            phases.get((55, 0)) == 4 and report.get("flash") and t <= report["flash"],
                            "wrong THX_Fin shell shutdown")
                    mark("outro_off", "outro")
                elif target == 20:
                    require(caller == 51 and e.rule == 3 and e.before == previous.flags and
                            (e.intel, e.cursor, e.signal) == ((2, 6, 104) if on else (4, 891, 1501)),
                            "wrong shell dispatch")
                    if on:
                        require(marks.get("wait10", t) < t, "premature reactivation")
                    mark("on" if on else "off", "wait10" if on else "play")
                elif target == 51:
                    require(caller == 18 and e.reflex == 2 and site == (1, 5, 1) and "gate" in marks,
                            "wrong #18 activation")
                    mark("controller", "wait")
                elif target == 18:
                    require(caller == 18 and e.reflex == 2 and site == (1, 7, 0), "wrong gate shutdown")
                    mark("gate_off", "controller")
                elif on:
                    require(caller == 51 and e.intel == 6 and site == (1, 54, 1), "wrong speaker")
                    mark("speaker", "start")
                else:
                    require(caller == 49 and e.reflex == 1 and site == (1, 47, 0), "wrong cleanup")
                    mark("cleanup", "closing")
            if op == "CHANGE_CALL" and target == 51:
                key = {(1, 4, 25, 0): ("start_call", "gate_off"),
                       (6, 1, 159, 0): ("play_call", "speaker"),
                       (4, 3, 940, 104): ("finish_call", "dialogue")}.get(
                           (e.intel, e.rule, e.cursor, e.signal))
                require(key and caller == 51, "wrong controller dispatch")
                watched(51, e.rule, "eProc_ChangeMyComport")
                if key[0] == "finish_call":
                    require([(op, result) for q, op, result in watches[t, 51] if q == 3][-5:] == [
                        ("eKeyWord_Break", -1), ("eCond_Equal", 1), ("eProc_ChangeOneCustomBit", -1),
                        ("eProc_SetActionReturn", -1), ("eProc_ChangeMyComport", -1)],
                        "missing D110 finish test")
                mark(*key)
            if op in ("KILL_CALL", "KILLED", "INIT", "RETIRED"):
                require(target == 51 and op in ("KILL_CALL", "KILLED") and marks.get("on") == t,
                        "unexpected kill, init or retirement")
                if op == "KILL_CALL":
                    require(caller == 51 and e.intel == 2 and site == (6, 22, 139), "wrong kill site")
                    watched(51, 6, "eProc_KillPerso")
                    mark("kill_call", "on")
                else:
                    require(e.arg == 3 and e.after & 7 == 3, "wrong C2 death")
                    mark("killed", "kill_call")
            if target in (49, 51) and (op == "SECTOR_OFF" or away and op == "INSERT"):
                sector.append((target, op, e.before, e.after))
        require(not forced and not pending and not mailbox and observed == (t in hits),
                f"incomplete action at {t}")
        if death and t > death:
            require(not (shell.hp > 0 or world[t].get(20, (0, 0))[1]), "post-terminal revival")
            continue
        for b in (shell, speaker, movie):
            body_check(t, b, phases, world[t])
        if t >= start:
            require((shell.hp, shell.maximum) == (expected_hp, maximum), f"raw HP mismatch at {t}")
            if t > start:
                require((shell.life, shell.tracked) == (life, shell.hp), f"tracker mismatch at {t}")
            inactive = "off" in marks and "on" not in marks
            if t < reset:
                require(c.hits == sum(k <= t for k in returns), f"wrong D34 at {t}")
            require(shell.flags & 7 == (0 if inactive else 6) and
                    shell.root == (2 if inactive and "clear" in marks else 1) and
                    (20 in world[t]) == (shell.root == 1), f"wrong shell membership at {t}")
            if third <= t <= reset+1:
                require(c.shell == c.speaker == 1 and c.hits == (3 if t < reset else 0)
                        and c.gate == int("wait" not in marks), f"unbound C2 at {t}")
            if "start" in marks and "play" not in marks:
                require(movie.root == 1 and movie.flags & 7 == 6 and movie.intel == 6,
                        "wrong controller startup")
            if "speaker" in marks and "finish" not in marks:
                if sector or away:
                    move = ("INSERT", 42, 46) if away else ("SECTOR_OFF", 46, 42)
                    require(inactive and sorted(sector) == [(i, *move) for i in (49, 51)] and
                            speaker.flags == movie.flags == move[-1], "wrong sector move")
                    away = not away
                require(all(b.root == (2 if away else 1) and b.flags & 7 == (2 if away else 6)
                            for b in (speaker, movie)) and movie.intel == 4, "lost C2 cast")
            if inactive:
                require((shell.intel, shell.reflex) == (24, 2) and
                        shell.flags == (previous.flags & ~6) and (t == marks["off"] or not watches[t, 20]),
                        f"unstable off interval at {t}")
                if "finish" not in marks:
                    require(c.finish in (0, 2) and (c.signal == 110) == (c.finish == 2)
                            and c.signal >= 0 and c.signal != 104 and c.page in (page, page+1)
                            and c.page <= 11 and c.wait == 0, "wrong plan state")
                    page = c.page
                    if c.finish == 2:
                        if not advance:
                            require(plan < 22, "extra plan")
                            advance = 3 if plan == 19 else 2
                        advance -= 1
                        if not advance:
                            plan += 1
                    require(c.index == plan and (not advance or c.finish == 2), "wrong plan advance")
            if "finish" in marks and t <= reset+1:
                require((plan, advance, page, away, dialogue) == (22, 0, 11, 0, 6) and
                        (c.index, c.signal, c.finish, c.page) == (22, 104, 1, 0)
                        and "settled" in marks and not speaker.flags & 7 and movie.intel == 2 and
                        movie.flags & 7 == (3 if "killed" in marks else 6), "wrong C2 shutdown")
            if "on" in marks and t == marks["on"]:
                require("killed" in marks and (shell.intel, shell.reflex) == (24, 2)
                        and marks["finish"] < t and shell.flags == previous.flags | 6,
                        "missing paired restoration")
        previous = shell
    require(t == last and all(key in marks for key in ("init_max", "clear", "R1")) and
            marks["off"] < marks["clear"] < marks["finish"] < marks["on"] < marks["handoff"],
            "incomplete C2 lifecycle")
    require(not death or "outro_off" in marks, "missing native ending activation or shutdown")
    if death:
        dispatch = [t for t in range(death, last+1) for _, op, _ in watches.get((t, 20), ())
                    if op == "eProc_ActivateObject"]
        require(dispatch == [marks[k] for k in ("outro", "repeat1", "repeat2") if k in marks],
                "ending activation watch mismatch")
    if window:
        movie_cleanup(window, dict(marks, controller_on=marks["controller"], speaker_on=marks["speaker"],
                                   deactivate=marks["off"], end=marks["finish"], reactivate=marks["on"],
                                   controller_killed=marks["killed"]), calls, watches)
    return range(marks["off"], marks["on"])
