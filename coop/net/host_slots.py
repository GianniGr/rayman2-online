"""Read-only Host Game selection. The host still locks and validates on launch."""
import os
from pathlib import Path
import stat

if __package__:
    from . import host
    from .campaign import _redirected
else:
    import host
    from campaign import _redirected


_FILES = ("story.json", "story2.json", "story3.json")


def slot_path(root, slot):
    """Keep the original campaign in the first of three fixed slots."""
    if type(slot) is not int or not 1 <= slot <= len(_FILES):
        raise ValueError("Choose co-op save 1, 2 or 3.")
    return Path(root) / _FILES[slot - 1]


def _inventory(path):
    # Check before resolving any links, including a junction above coop-saves.
    folder = path.parent.absolute()
    if ".." in folder.parts or str(folder).startswith(("\\\\", "//")):
        raise ValueError("Choose a local co-op save folder.")
    if os.name == "nt":
        from ctypes import windll
        if windll.kernel32.GetDriveTypeW(folder.anchor) == 4:
            raise ValueError("Choose a local co-op save folder.")
    for parent in reversed((folder, *folder.parents)):
        try:
            info = parent.lstat()
        except FileNotFoundError:
            return set()
        if not stat.S_ISDIR(info.st_mode) or _redirected(info):
            raise ValueError("The save folder contains a link or junction.")

    files = set()
    for child in folder.iterdir():
        name = child.name.casefold()
        if name == "coop-saves":
            raise ValueError("Nested co-op save folder.")
        if not name.startswith(path.name):
            continue
        info = child.lstat()
        if not stat.S_ISREG(info.st_mode) or _redirected(info) or info.st_nlink > 1:
            raise ValueError("Unsafe co-op save file.")
        # A normal empty lock survives a stopped host, even before first save.
        if name == path.name + ".host.lock" and not info.st_size:
            continue
        if name == path.name + ".recovery.pending" and info.st_size != 32:
            raise ValueError("Incomplete campaign recovery record.")
        files.add(name)
    return files


def _inspect(path):
    try:
        files = _inventory(path)
        if not files:
            return None
        # Even a single orphaned companion must not become a new game.
        # The host can inspect a verified mirror without restoring it here.
        campaign = host.Campaign(path, None, inspect=True)
        report = host.recovery_report(path, campaign)
        if "entry" not in report:
            # Legacy saves can have transfers without an entry checksum.
            # Do not silently drop an unreadable transfer on this visit.
            current = host.Progress._snapshot(path, campaign.revision, campaign.snapshot)
            if {current.entry.name, current.entry_reserve.name} & files:
                raise ValueError("Incomplete player entry.")
        return report, len(campaign.visited)
    except (OSError, ValueError, TypeError, KeyError, OverflowError, RecursionError) as exc:
        raise ValueError(f"Cannot safely open {path.name}. Check the co-op save folder.") from exc


def slot_rows(root):
    """Keep title and resume description tied to one read-only inspection."""
    rows = []
    for slot in range(1, len(_FILES) + 1):
        try:
            save = _inspect(slot_path(root, slot))
            if save is None:
                text, detail = "NEW GAME", "START A NEW CO-OP STORY"
            elif save[0]["completed"]:
                text, detail = "STORY COMPLETE", "CHOOSE ANOTHER SAVE"
            else:
                report, count = save
                text = "CONTINUE " + report["level"].upper().replace("_", " ")
                point = ("CHECKPOINT" if report["tick"] is not None else
                         "MAP ENTRY" if "entry" in report else "MAP START")
                maps = "MAP" if count == 1 else "MAPS"
                detail = f"{point} - {count} {maps} VISITED"
        except ValueError:
            text, detail = "CHECK SAVE", "CANNOT READ CO-OP SAVE"
        rows.append((f"{slot} {text}", detail))
    return rows


def slot_labels(root):
    return [title for title, _ in slot_rows(root)]


def select_slot(root, slot):
    """Recheck the chosen slot even when the menu previously showed it empty."""
    path = slot_path(root, slot)
    save = _inspect(path)
    if save and save[0]["completed"]:
        raise ValueError("Story complete. Choose another co-op save.")
    return path
