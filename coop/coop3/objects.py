"""Host-owned world objects, one instance per session and map revision."""
from copy import deepcopy


def _check(ok):
    if not ok:
        raise ValueError("invalid world object data")


def _int(n, low=1, high=2**63 - 1):
    return type(n) is int and low <= n <= high


def _xyz(p):
    _check(type(p) in (list, tuple) and len(p) == 3)
    _check(all(type(x) in (float, int) and -1e9 <= x <= 1e9 for x in p))
    return list(p)


def _roster(roster):
    _check(type(roster) is dict and len(roster) <= 4)
    _check(all(_int(s, 1, 4) and _int(g) for s, g in roster.items()))
    return {str(s): g for s, g in roster.items()}


def _bit(seat):
    return 1 << (seat - 1)


class Objects:
    """Map actor ID -> (spawn generation, kind, initial xyz, parameter).

    Parameter is hit points for breakables, cooldown ticks for hazards,
    zero otherwise. Replace the instance on a scope or manifest change.
    """

    def __init__(self, session, revision, actors):
        _check(_int(session) and _int(revision) and type(actors) is dict)
        self._scope = (session, revision)
        self._rules = {}
        self._platforms = set()
        rows = {}
        for aid, (spawn, kind, at, value) in actors.items():
            _check(_int(aid) and _int(spawn))
            _check(kind in ("platform", "prop", "npc", "breakable", "hazard"))
            _check(_int(value) if kind in ("breakable", "hazard")
                   else _int(value, 0, 0))
            key = str(aid)
            self._rules[key] = (spawn, kind, value, _xyz(at))
            row = rows[key] = dict(spawn=spawn, kind=kind, at=_xyz(at))
            if kind == "platform":
                self._platforms.add((aid, spawn))
                row["riders"] = 0
            elif kind in ("prop", "npc"):
                row["owner"] = 0
            elif kind == "breakable":
                row["hp"] = value
            else:
                row["last"] = [0] * 4
        self._state = dict(session=session, revision=revision, tick=0,
                           players={}, sequence={}, actors=rows)

    def _key(self, ref, kind):
        _check(type(ref) in (list, tuple) and len(ref) == 2)
        aid, spawn = ref
        _check(_int(aid) and _int(spawn))
        key = str(aid)
        _check(key in self._rules and self._rules[key][:2] == (spawn, kind))
        return key

    def step(self, tick, players, platforms, *, supports=None, loose=None,
             nearby=(), requests=(), impulses=None, damage=None, touches=(),
             enabled=15):
        """One host tick. All inputs except requests are trusted host samples.

        players maps each living active seat to (seat generation, grip xyz)
        before platform displacement. platforms maps every platform reference
        (actor ID, spawn generation) to its new position. supports maps each
        rider seat to its support before motion. loose gives resolved positions
        for unheld props. nearby and touches contain (seat, ref) pairs after
        movement. impulses maps seat to the host-computed throw velocity.
        damage maps breakable refs to confirmed damage this tick.

        Requests in host receipt order contain session, revision, authenticated
        seat, seat generation, sequence, verb, actor ID and spawn generation.
        Use an ordered stream per seat. enabled is the control mask.
        """
        old = self._state
        _check(_int(tick) and tick > old["tick"] and _int(enabled, 0, 15))
        _check(type(players) is dict and type(platforms) is dict)
        roster = _roster({s: pair[0] for s, pair in players.items()})
        grips = {s: _xyz(hand) for s, (_, hand) in players.items()}
        _check(set(platforms) == self._platforms)
        new = deepcopy(old)
        new.update(tick=tick, players=roster)
        same = {s for s in players if old["players"].get(str(s)) == roster[str(s)]}
        # Remember sequence numbers through death and spectator intervals.
        for seat, gen in roster.items():
            previous = new["sequence"].get(seat)
            if previous is None or previous[0] != gen:
                new["sequence"][seat] = [gen, 0]
        rows = new["actors"]
        result = dict(rides={}, throws=[], broken=[], hits=[], accepted=[])
        for row in rows.values():
            if "owner" in row and row["owner"] not in same:
                row["owner"] = 0
            if "last" in row:
                for s in range(1, 5):
                    if s not in same:
                        row["last"][s - 1] = 0

        for ref, pos in platforms.items():
            row = rows[self._key(ref, "platform")]
            row.update(at=_xyz(pos), riders=0)
        for s, ref in (supports or {}).items():
            _check(_int(s, 1, 4) and s in players)
            key = self._key(ref, "platform")
            row = rows[key]
            row["riders"] |= _bit(s)
            delta = [a - b for a, b in zip(row["at"], old["actors"][key]["at"])]
            result["rides"][s] = delta
            grips[s] = _xyz([a + b for a, b in zip(grips[s], delta)])
        for ref, pos in (loose or {}).items():
            key = self._key(ref, "prop")
            _check(not old["actors"][key]["owner"])
            rows[key]["at"] = _xyz(pos)

        reach = set()
        for s, ref in nearby:
            _check(_int(s, 1, 4) and s in players)
            _check(type(ref) in (tuple, list) and len(ref) == 2 and all(_int(i) for i in ref))
            key = str(ref[0])
            _check(key in rows and rows[key]["spawn"] == ref[1])
            reach.add((s, key))
        busy = set()
        for key, row in rows.items():
            s = row.get("owner", 0)
            if s and row["kind"] == "npc" and (s, key) not in reach:
                row["owner"] = 0
            elif s:
                busy.add((s, row["kind"]))
                if row["kind"] == "prop":
                    row["at"] = grips[s]

        launched = set()
        for cmd in requests:
            if type(cmd) not in (tuple, list) or len(cmd) != 8:
                continue
            session, revision, s, gen, seq, verb, aid, spawn = cmd
            if (not all(_int(n) for n in (session, revision, s, gen, seq, aid, spawn))
                    or (session, revision) != self._scope
                    or roster.get(str(s)) != gen or type(verb) is not str
                    or seq <= new["sequence"][str(s)][1]):
                continue
            new["sequence"][str(s)][1] = seq
            key = str(aid)
            row = rows.get(key)
            if not enabled & _bit(s) or not row or row["spawn"] != spawn:
                continue
            kind = row["kind"]
            if (kind, verb) in (("prop", "grab"), ("npc", "talk")):
                if (row["owner"] or (s, kind) in busy
                        or (s, key) not in reach or key in launched):
                    continue
                row["owner"] = s
                busy.add((s, kind))
                if kind == "prop":
                    row["at"] = grips[s]
            elif (kind, verb) in (("prop", "throw"), ("prop", "drop"), ("npc", "end")):
                if row["owner"] != s:
                    continue
                if verb == "throw":
                    if s not in (impulses or {}):
                        continue
                    launched.add(key)
                    velocity = _xyz(impulses[s])
                    result["throws"].append(((aid, spawn), s, row["at"][:], velocity))
                row["owner"] = 0
                busy.remove((s, kind))
            else:
                continue
            result["accepted"].append((s, seq))

        for ref, amount in (damage or {}).items():
            row = rows[self._key(ref, "breakable")]
            _check(_int(amount))
            if row["hp"]:
                row["hp"] = max(0, row["hp"] - amount)
                if not row["hp"]:
                    result["broken"].append(tuple(ref))
        for s, ref in touches:
            _check(_int(s, 1, 4) and s in players)
            key = self._key(ref, "hazard")
            last = rows[key]["last"]
            if not last[s - 1] or tick - last[s - 1] >= self._rules[key][2]:
                last[s - 1] = tick
                result["hits"].append((s, tuple(ref)))
        self._state = new
        return result

    def snapshot(self):
        """Full JSON-compatible state after a completed tick."""
        _check(self._state["tick"] > 0)
        return deepcopy(self._state)

    def restore(self, frame, expected_roster):
        """Install a newer full host snapshot without replaying transient events.

        expected_roster is the trusted seat -> generation map for this frame.
        Invalid or stale snapshots raise ValueError without changing live state.
        """
        old = self._state
        _check(type(frame) is dict and frame.keys() == old.keys())
        _check(all(_int(frame[k]) for k in ("session", "revision", "tick")))
        _check((frame["session"], frame["revision"]) == self._scope)
        _check(frame["tick"] > old["tick"])
        roster = _roster(expected_roster)
        _check(type(frame["players"]) is dict and frame["players"] == roster)
        _check(all(_int(g) for g in frame["players"].values()))
        seq = frame["sequence"]
        _check(type(seq) is dict and roster.keys() <= seq.keys() <= {"1", "2", "3", "4"})
        _check(old["sequence"].keys() <= seq.keys())
        for s, pair in seq.items():
            _check(type(pair) is list and len(pair) == 2)
            gen, n = pair
            _check(_int(gen) and _int(n, 0) and roster.get(s, gen) == gen)
            previous = old["sequence"].get(s)
            if previous and previous[0] == gen:
                _check(n >= previous[1])
        rows = frame["actors"]
        _check(type(rows) is dict and rows.keys() == self._rules.keys())
        active = sum(_bit(s) for s in expected_roster)
        riding = 0
        busy = set()
        for key, row in rows.items():
            prior = old["actors"][key]
            spawn, kind, value, origin = self._rules[key]
            _check(type(row) is dict and row.keys() == prior.keys())
            _check(_int(row["spawn"]) and (row["spawn"], row["kind"]) == (spawn, kind))
            _check(type(row["at"]) is list)
            pos = _xyz(row["at"])
            if kind not in ("platform", "prop"):
                _check(pos == origin)
            if kind == "platform":
                mask = row["riders"]
                _check(_int(mask, 0, 15) and not mask & (~active | riding))
                riding |= mask
            elif kind in ("prop", "npc"):
                s = row["owner"]
                _check(_int(s, 0, 4))
                if s:
                    _check(s in expected_roster and (s, kind) not in busy)
                    busy.add((s, kind))
            elif kind == "breakable":
                _check(_int(row["hp"], 0, prior["hp"]))
            else:
                last = row["last"]
                _check(type(last) is list and len(last) == 4)
                for s, t in enumerate(last, 1):
                    _check(_int(t, 0, frame["tick"]) and (not t or s in expected_roster))
        self._state = deepcopy(frame)
