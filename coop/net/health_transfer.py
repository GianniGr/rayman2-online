"""OHP1: the fixed-size health block immediately before an OSP3 checksum."""
import struct
from typing import NamedTuple, Tuple


_HEADER = struct.Struct("<4sBBBBQ4B")
_ROW = struct.Struct("<I4B")
SIZE = _HEADER.size + 4 * _ROW.size + 4


class HealthBlock(NamedTuple):
    presence: int
    continuation: int
    epoch: int
    fixed: Tuple[int, int, int, int]  # live HP, cap, ceiling, restart HP
    rows: Tuple[Tuple[int, int, int, int, int], ...]  # owner then H,C,L,B, P1..P4


def _adult(hp, cap, ceiling, restart):
    if not (0 < hp <= cap <= ceiling == 110 and restart <= cap):
        raise ValueError("Invalid adult health")


def decode(raw):
    """Validate all fields. A cold read need not share the writer's epoch."""
    if len(raw) != SIZE:
        raise ValueError("Invalid OHP1 length")
    magic, presence, continuation, r0, r1, epoch, *values = _HEADER.unpack_from(raw)
    if magic != b"OHP1" or r0 or r1 or any(raw[-4:]):
        raise ValueError("Invalid OHP1 magic or reserved bytes")
    if not epoch or presence & ~0xf or continuation & ~presence:
        raise ValueError("Invalid OHP1 epoch or seat masks")
    fixed = tuple(values)
    _adult(*fixed)
    rows = tuple(_ROW.iter_unpack(raw[_HEADER.size:-4]))
    owners = set()
    for seat, row in enumerate(rows):
        if not presence & (1 << seat):
            if any(row):
                raise ValueError("Nonempty absent OHP1 seat")
            continue
        owner, health = row[0], row[1:]
        if not owner or owner in owners:
            raise ValueError("Missing or repeated OHP1 owner")
        owners.add(owner)
        _adult(*health)
        if seat == 0 and health != fixed:
            raise ValueError("OHP1 P1 differs from fixed adult")
    return HealthBlock(presence, continuation, epoch, fixed, rows)


def encode(block):
    """Produce canonical bytes using the same acceptance rules as the reader."""
    if len(block.rows) != 4:
        raise ValueError("Expected four OHP1 seat rows")
    try:
        header = _HEADER.pack(b"OHP1", block.presence, block.continuation, 0, 0,
                              block.epoch, *block.fixed)
        raw = header + b"".join(_ROW.pack(*row) for row in block.rows) + bytes(4)
    except (struct.error, TypeError) as exc:
        raise ValueError("Invalid OHP1 field width") from exc
    decode(raw)
    return raw
