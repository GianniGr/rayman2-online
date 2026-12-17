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

# Group submaps for the player-facing title while retaining the exact map ID.
_TITLES = {name.lower(): title for maps, title in (
    ("Jail_10", "Prologue: Stormy Seas"), ("Jail_20", "Prologue: The Jail"),
    ("Learn_10", "The Woods of Light"), ("Mapmonde", "The Hall of Doors"),
    ("Learn_30 Learn_31 Bast_20 Bast_22 Learn_60", "The Fairy Glade"),
    ("Raycap", "Level recap"), ("Bonux", "Bonus level"),
    ("Ski_10 Ski_60", "The Marshes of Awakening"), ("Batam_10 Batam_20", "The Pirate Prison Ship"),
    ("Chase_10 Chase_22", "The Bayou"), ("Ly_10", "The Walk of Life"),
    ("Nego_10", "Council Chamber of the Teensies"), ("Water_10 Water_20", "The Sanctuary of Water and Ice"),
    ("Poloc_10", "The First Mask"), ("Poloc_20", "The Second Mask"),
    ("Poloc_30", "The Third Mask"), ("Poloc_40", "The Fourth Mask"),
    ("Rodeo_10 Rodeo_40 Rodeo_60", "The Menhir Hills"), ("Vulca_10 Vulca_20", "The Cave of Bad Dreams"),
    ("GLob_30 GLob_10 GLob_20", "The Canopy"), ("Whale_00 Whale_05 Whale_10", "Whale Bay"),
    ("Plum_00 Plum_20 Plum_10", "The Sanctuary of Stone and Fire"),
    ("Bast_09 Bast_10 Cask_10 Cask_30", "The Echoing Caves"), ("Nave_10 Nave_15 Nave_20", "The Precipice"),
    ("Seat_10 Seat_11", "The Top of the World"), ("Earth_10 Earth_20 Earth_30", "The Sanctuary of Rock and Lava"),
    ("Ly_20", "The Walk of Power"), ("Helic_10 Helic_20 Helic_30", "Beneath the Sanctuary of Rock and Lava"),
    ("Morb_00 Morb_10 Morb_20", "Tomb of the Ancients"), ("Learn_40 Ball Ile_10 Mine_10", "The Iron Mountains"),
    ("Boat01 Boat02 Astro_00 Astro_10", "The Prison Ship"), ("Rhop_10", "The Crow’s Nest"),
    ("End_10", "Ending"), ("Staff_10", "Credits"),
) for name in maps.split()}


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


def _inspect(path, *, include_campaign=False):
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
        return report, campaign if include_campaign else len(campaign.visited)
    except (OSError, ValueError, TypeError, KeyError, OverflowError, RecursionError) as exc:
        raise ValueError(f"Cannot safely open {path.name}. Check the co-op save folder.") from exc


def describe(path, *, _menu=False):
    """Launcher v1: inspect the same recovery candidate the host would load."""
    import json
    from . import checkpoints, generated_lums
    try:
        state = _inspect(path, include_campaign=True)
        if state is None:
            return {"State": "new"}
        report, campaign = state
        current = host.Progress._snapshot(path, campaign.revision, campaign.snapshot)
        source = path if campaign.source == "campaign" else Path(str(path) + ".recovery")
        snapshot = current.entry_data(campaign.level)
        if report["tick"] is not None:
            selected, record = current.choice(campaign.level, 0xffffffff)
            if selected != report["selected"] or not record or record[0] != report["tick"]:
                raise ValueError("Checkpoint changed")
            snapshot = record[2]
            source = {"primary": current.path, "backup": current.backup, "earned": current.earned}[selected]
        elif report["completed"]:
            source = Path(str(path) + ".complete.json")
        # The hub counts 999 ordinary yellow Lums and one secret Lum.
        owned = checkpoints.registered_awards(snapshot, (generated_lums.GATE_KEYS - {1395}) | {1014})
        lums = len(owned) if owned is not None else None
        if snapshot is None and campaign.revision == 1 and campaign.level.lower() == "jail_10":
            lums = 0
        result = {"State": "complete" if report["completed"] else "continue",
                "Identity": json.loads(campaign.snapshot).get("campaign_id", "legacy"),
                "Level": _TITLES.get(campaign.level.lower(), campaign.level.replace("_", " ")),
                "Map": campaign.level, "Lums": lums, "Saved": int(source.stat().st_mtime)}
        if _menu:
            result["Resume"] = ("CHECKPOINT" if report["tick"] is not None else
                                "MAP ENTRY" if "entry" in report else "MAP START")
        return result
    except (OSError, ValueError, KeyError, TypeError, RecursionError, OverflowError):
        return {"State": "unreadable"}


# Short names fit the original 4:3 menu. Keep the launcher titles intact.
_SHORT = {
    "Prologue: Stormy Seas": "Stormy Seas", "Prologue: The Jail": "The Jail",
    "The Pirate Prison Ship": "Prison Ship", "The Marshes of Awakening": "Awakening Marshes",
    "Council Chamber of the Teensies": "Teensie Council",
    "The Sanctuary of Water and Ice": "Water and Ice",
    "The Sanctuary of Stone and Fire": "Stone and Fire",
    "The Sanctuary of Rock and Lava": "Rock and Lava",
    "Beneath the Sanctuary of Rock and Lava": "Beneath the Lava",
    "The Cave of Bad Dreams": "Bad Dreams", "Tomb of the Ancients": "Ancients Tomb",
    "The Top of the World": "Top of the World", "The Crow’s Nest": "Crows Nest",
}


def menu_row(slot, save):
    state = save["State"]
    if state == "new":
        return f"{slot} NEW GAME", "START A NEW CO-OP STORY"
    if state == "complete":
        return f"{slot} STORY COMPLETE", "CHOOSE ANOTHER SAVE"
    if state != "continue":
        return f"{slot} CHECK SAVE", "CANNOT READ CO-OP SAVE"
    title = _SHORT.get(save["Level"], save["Level"])
    if len(title) > 17 and title.startswith("The "):
        title = title[4:]
    lums = save["Lums"]
    detail = save["Resume"]
    if lums is not None:
        detail += f" - {lums / 10:g}% LUMS"
    return f"{slot} {title.upper()}", detail


def slot_rows(root):
    """Keep title and resume description tied to one read-only inspection."""
    return [menu_row(slot, describe(slot_path(root, slot), _menu=True))
            for slot in range(1, len(_FILES) + 1)]


def slot_labels(root):
    return [title for title, _ in slot_rows(root)]


def select_slot(root, slot):
    """Recheck the chosen slot even when the menu previously showed it empty."""
    path = slot_path(root, slot)
    save = _inspect(path)
    if save and save[0]["completed"]:
        raise ValueError("Story complete. Choose another co-op save.")
    return path
