"""Check selected, aligned samples from one cooperative campaign."""
import json
import math
import sys


def check(rows, route):
    if len(route) < 2 or "END" in route:
        raise ValueError("supply the expected map sequence, excluding END")
    run, tick, stage = None, -1, 0
    joined = recovered = paired = False
    saved = None
    deaths = 0

    for n, row in enumerate(rows, 1):
        def require(ok, message):
            if not ok:
                raise ValueError(f"row {n}: {message}")

        if run is None:
            run = row["run"]
        require(run and run == row["run"], "mixed or missing campaign ID")
        require(type(row["tick"]) is int and row["tick"] > tick, "tick order")
        tick = row["tick"]
        require(stage < len(route) and row["map"] == route[stage], "wrong map")
        if "join" in row:
            require(n > 1 and not joined and row["join"] == 2, "expected late P2")
            joined = True

        host, views = row["host"], row["views"]
        pose, hp, mask, credit = (host[k] for k in ("pose", "hp", "dead", "credit"))
        require(len(pose) == 6 and all(map(math.isfinite, pose)), "two XYZ poses")
        require(len(hp) == 2 and all(type(x) is int for x in hp)
                and hp[0] >= 0 and hp[1] >= (0 if joined else -1), "HP")
        require(type(mask) is int and mask == (hp[0] == 0) + 2 * (hp[1] == 0),
                "death mask")
        require(len(credit) == 3 and all(type(x) is int for x in credit)
                and min(credit[:2]) >= 0 and credit[2] >= -1, "CREDIT")
        require(set(views) == ({"1", "2"} if joined else {"1"}), "missing seat")
        require(all(v == host for v in views.values()), "client disagreement")
        paired |= joined

        if "capture" in row:
            require(joined and not deaths and mask == 0 and row["capture"] == tick,
                    "invalid checkpoint")
            items = sorted(row["items"])
            require(items and len(items) == len(set(items)) and credit[2] > 0
                    and credit[0] > 0,
                    "need a collected item and yellow credit")
            saved = tick, pose, credit, items
        if saved and mask in (1, 2):
            require(deaths in (0, mask), "survivor changed before wipe")
            deaths = mask
        elif saved and mask == 3:
            require(deaths, "missing first death")
            deaths = 3
        elif deaths and not mask and "restore" not in row:
            if deaths == 3:
                raise ValueError(f"row {n}: revival without restore")
            deaths = 0

        if "restore" in row:
            require(saved and deaths == 3 and not mask, "expected revival after wipe")
            key, old_pose, old_credit, old_items = saved
            require(row["restore"] == key, "wrong checkpoint key")
            require(max(abs(x-y) for x, y in zip(pose, old_pose)) <= 0.001, "pose")
            require(credit == old_credit and sorted(row["items"]) == old_items,
                    "pickup ledger changed")
            saved, deaths, recovered = None, 0, True
        if "exit" in row:
            destination = route[stage+1] if stage+1 < len(route) else "END"
            require(paired and not mask and not deaths, "incomplete co-op stage")
            require(row["exit"] == ["native", destination], "forced or wrong exit")
            saved, paired = None, False
            stage += 1

    if stage != len(route) or not recovered:
        raise ValueError("missing route completion or checkpoint recovery")
    return {"run": run, "maps": stage, "last_tick": tick}


if __name__ == "__main__":
    with open(sys.argv[1], encoding="utf-8") as trace:
        print(json.dumps(check(map(json.loads, trace), sys.argv[2:])))
