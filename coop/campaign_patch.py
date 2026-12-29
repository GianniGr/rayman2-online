"""Apply and verify role-specific unified diffs in a private source directory."""

from hashlib import sha256
import json
from pathlib import Path
import re
import stat


_ROLES = ("host", "windows")
_HUNK = re.compile(rb"@@ -([1-9]\d*)(?:,([1-9]\d*))? \+([1-9]\d*)(?:,([1-9]\d*))? @@")
_NAME = re.compile(r"(src|include)/(?:[A-Za-z0-9_-]+/)*[A-Za-z0-9_-]+\.(c|h|inc)")
_DEVICE = re.compile(r"con|prn|aux|nul|com\d|lpt\d", re.I)


def _sha(data):
    return sha256(data).hexdigest()


def _require(condition, message):
    if not condition:
        raise ValueError(message)


def _unique(items):
    result = {}
    seen = set()
    for key, value in items:
        _require(key.lower() not in seen, "Duplicate manifest key: " + key)
        seen.add(key.lower())
        result[key] = value
    return result


def _name(key):
    _require(isinstance(key, str) and _NAME.fullmatch(key) and
             not any(_DEVICE.fullmatch(p.split(".")[0]) for p in key.split("/")),
             "Invalid source path: " + repr(key))


def _check(path, directory):
    info = path.lstat()
    valid = stat.S_ISDIR(info.st_mode) if directory else (
        stat.S_ISREG(info.st_mode) and info.st_nlink == 1)
    _require(valid and not getattr(info, "st_file_attributes", 0) & stat.FILE_ATTRIBUTE_REPARSE_POINT,
             "Unsafe path: " + str(path))


def _root(path):
    path = Path(path)
    _require(".." not in path.parts and not path.drive.startswith("\\\\"),
             "Expected a local directory without parent traversal")
    path = path.absolute()
    for parent in reversed(path.parents):
        _check(parent, True)
    _check(path, True)
    return path


def _file(root, name):
    path = root
    for part in name.split("/")[:-1]:
        path /= part
        _check(path, True)
    path /= name.split("/")[-1]
    _check(path, False)
    return path


def _bundle(role, patch_dir):
    _require(role in _ROLES, "Expected host or windows")
    root = _root(Path(__file__).with_name("campaign_patch") if patch_dir is None else patch_dir)
    manifest = json.loads(_file(root, "manifest.json").read_bytes().decode("utf-8"),
                          object_pairs_hook=_unique)
    _require(isinstance(manifest, dict) and set(manifest) == set(_ROLES), "Invalid roles")
    names = {}
    for records in manifest.values():
        _require(isinstance(records, dict) and records, "Missing role records")
        for key, entry in records.items():
            _name(key)
            _require(names.setdefault(key.lower(), key) == key, "Inconsistent path: " + key)
            _require(isinstance(entry, dict) and set(entry) == {"before", "after", "patch"}
                     and all(isinstance(h, str) and re.fullmatch("[0-9a-f]{64}", h)
                             for h in entry.values()) and entry["before"] != entry["after"],
                     "Invalid hashes: " + key)

    expected = {"manifest.json"}
    selected = {}
    for side, records in manifest.items():
        for key, entry in records.items():
            shared = all(group.get(key) == entry for group in manifest.values())
            name = ("common" if shared else side) + "/" + key + ".diff"
            expected.add(name)
            raw = _file(root, name).read_bytes()
            _require(_sha(raw) == entry["patch"], "Patch checksum mismatch: " + name)
            if side == role:
                selected[key] = entry["before"], entry["after"], raw
    directories = {str(p.as_posix()) for name in expected for p in Path(name).parents}
    for folder in directories:
        for item in (root / folder).iterdir():
            relative = item.relative_to(root).as_posix()
            _require(relative in directories or relative in expected, "Unexpected patch entry: " + relative)
    return selected


def _apply(key, source, raw):
    error = "Invalid unified diff: " + key
    rows = raw.split(b"\n")
    path = key.encode("ascii")
    _require(rows[:2] == [b"--- a/" + path, b"+++ b/" + path] and
             rows[-1] == b"" and len(rows) >= 5, error)
    lines = source.splitlines(True)
    result = []
    pos = 0
    i = 2
    while i < len(rows) - 1:
        header = _HUNK.fullmatch(rows[i])
        _require(header, error)
        x, n, y, m = map(int, header.groups(b"1"))
        start = x - 1
        _require(pos <= start and start + n <= len(lines)
                 and y - 1 == len(result) + start - pos, error)
        result.extend(lines[pos:start])
        i += 1
        old, new = [], []
        while i < len(rows) - 1 and not rows[i].startswith(b"@@"):
            marker, line = rows[i][:1], rows[i][1:] + b"\n"
            _require(marker in (b" ", b"-", b"+"), error)
            if marker != b"+":
                old.append(line)
            if marker != b"-":
                new.append(line)
            i += 1
        _require(len(old) == n and len(new) == m and old != new and
                 lines[start:start+n] == old, error)
        result.extend(new)
        pos = start + n
    return b"".join(result + lines[pos:])


def before_after(role, patch_dir=None):
    """Return source paths mapped to their expected SHA-256 pairs."""
    return {k: (a, b) for k, (a, b, _) in _bundle(role, patch_dir).items()}


def verify(root, role, patch_dir=None):
    """Raise on any missing or mismatched patched source. Never write files."""
    root = _root(root)
    for key, (_, after) in before_after(role, patch_dir).items():
        _require(_sha(_file(root, key).read_bytes()) == after, "Postimage mismatch: " + key)


def install(root, role, patch_dir=None):
    """Validate all edits before writing. Use an exclusively owned staging tree."""
    root = _root(root)
    pending = {}
    for key, (before, after, raw) in _bundle(role, patch_dir).items():
        source = _file(root, key).read_bytes()
        _require(_sha(source) == before, "Preimage mismatch: " + key)
        updated = _apply(key, source, raw)
        _require(_sha(updated) == after, "Postimage mismatch: " + key)
        pending[key] = updated
    for key, data in pending.items():
        _file(root, key).write_bytes(data)
    verify(root, role, patch_dir)
