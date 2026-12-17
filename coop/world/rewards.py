"""Host-only checkpoint ledger for persistent native pickup deactivations.

Consume complete records from the current host process's private OSO_PICKUP_LOG.
The installed names must come from the host's validated campaign map list.
No caller may supply a request from the network. A first deactivation is a
world-state change and cannot be used to infer yellow Lum totals.
"""
import json
import re


class Rewards:
    LIMIT = 16384
    _event = re.compile(
        r"TAKEN_OR_DEAD ([A-Za-z0-9_]{1,15}) ([0-9]{1,10}) "
        r"([0-9]{1,5}) (Lums|Cage) ([1-4]) ([0-9]{1,10}) 5"
    )

    def __init__(self, installed, capacity=2):
        if type(capacity) is not int or not 1 <= capacity <= 4:
            raise ValueError("Invalid host capacity")
        self.capacity = capacity
        self.maps = frozenset(installed)
        if any(type(name) is not str or not re.fullmatch(r"[A-Za-z0-9_]{1,15}", name)
               or name.casefold() == "menu" for name in self.maps):
            raise ValueError("Invalid map list")
        self.rows = {}

    def record(self, level, line):
        """Accept exactly one stable type-5 actor event after a MainActor read."""
        if type(line) is not str or len(line) > 128:
            return False
        m = self._event.fullmatch(line.rstrip("\r\n"))
        if not m or level not in self.maps or m[1] != level or int(m[5]) > self.capacity:
            return False
        # The wrapper reports the nearest living hero. Without even one
        # MainActor read there is no evidence this script consulted that target.
        if not (1 <= int(m[2]) <= 0xffffffff and 1 <= int(m[6]) <= 0xffffffff):
            return False
        key = level, int(m[3])
        if not 1 <= key[1] <= 65536 or key in self.rows or len(self.rows) >= self.LIMIT:
            return False
        self.rows[key] = m[4]
        return True

    def view(self, level):
        """Deterministic complete removal set for a single level."""
        return tuple(sorted((i, kind) for (name, i), kind in self.rows.items()
                            if name == level))

    def capture(self):
        rows = [[name, i, self.rows[name, i]] for name, i in sorted(self.rows)]
        return json.dumps([1, rows], separators=(",", ":")).encode("ascii")

    def restore(self, raw):
        """Replace only after every row and identity in the snapshot validates."""
        if type(raw) is not bytes or len(raw) > 1048576:
            raise ValueError("Bad reward state size")
        try:
            state = json.loads(raw.decode("ascii"))
        except (UnicodeDecodeError, RecursionError, json.JSONDecodeError) as err:
            raise ValueError("Unreadable reward state") from err
        if type(state) is not list or len(state) != 2:
            raise ValueError("Bad reward state header")
        version, rows = state
        if type(version) is not int or version != 1 or type(rows) is not list or len(rows) > self.LIMIT:
            raise ValueError("Bad reward state version or length")
        staged = {}
        for row in rows:
            if type(row) is not list or len(row) != 3:
                raise ValueError("Bad reward row")
            name, i, kind = row
            if (type(name) is not str or name not in self.maps or type(i) is not int or
                    not 1 <= i <= 65536 or kind not in ("Lums", "Cage") or (name, i) in staged):
                raise ValueError("Unknown or duplicate stable actor")
            staged[name, i] = kind
        self.rows = staged
