"""Compare co-op builds and installed level data offline, before starting a game."""
import argparse
import hashlib
import json
from pathlib import Path, PureWindowsPath
import re
import stat
import sys

ROOT = Path(__file__).resolve().parents[1]
if str(ROOT) not in sys.path:
    sys.path.insert(0, str(ROOT))
from net.campaign import installed_levels


ROLES = {"host": "patched", "guest": "client"}
# Keep the offline check aligned with the relay shipped by qa/private_build.py.
PROTOCOL = ("__init__.py", "campaign.py", "checkpoints.py", "cinematics.py",
            "fixed_lums.py", "flow.py", "generated_lums.py", "health_transfer.py",
            "host.py", "host_slots.py", "menu_host.py", "menu_server.py", "party.py",
            "permanent_unlocks.py", "progress.py", "protocol.py", "reconnect.py",
            "server.py", "wipe.py")
# Check authored copies before role-specific patches. Renderer code and
# compiled executable hashes legitimately differ between the two roles.
COPIES = """oso_net.c oso_net.h net/oso_extra.h net/oso_level.h net/oso_motion.h
net/oso_retry.h net/oso_world_ref.h checkpoint_state/oso_flags.h checkpoint_state/oso_checkpoint_state.h checkpoint/oso_landing.h
checkpoint/oso_placement.h
world/oso_entities.h world/oso_teensie_animation.h world/oso_actor_pose.h world/oso_guide_display.h world/oso_actor_sites.h world/oso_platform.h world/oso_credit.h world/oso_pickups.h
world/oso_sector_set.h world/oso_sector_union.h world/oso_mushroom.h targeting/oso_water_school.h targeting/oso_eligible.h
world/oso_air.h
actors/oso_actor_io.h actors/oso_seats.h actors/oso_controls.h actors/oso_actors.h actors/oso_join_placement.h
actors/oso_cinematic_hold.h actors/oso_chair_arrival.h
actors/oso_shell_ride.h actors/oso_ski_ride.h actors/oso_vehicle_publish.h actors/oso_driver_pad.h actors/oso_driver_binding.h actors/oso_bonus_race.h
net/oso_vehicle.h campaign/oso_shell_exit.h campaign/oso_shell_interrupt.h campaign/oso_astro_board.h campaign/oso_astro_survivor.h campaign/oso_manual_board.h campaign/oso_manual_crash.h campaign/oso_guardian_fight.h campaign/oso_guardian_outro.h campaign/oso_hub_delegate.h view/oso_shell_proxy.h view/oso_bonus_view.h
abilities/oso_grapple_progress.h campaign/oso_razor_victory.h campaign/oso_razor_intermission.h
actors/oso_razor_driver.h campaign/oso_razor_party.h campaign/oso_razor_recovery.h
combat/oso_razor_charge.h view/oso_razor_view.h
view/oso_guide_display.inc view/oso_scene_receipt.h combat/oso_fire_host.h view/oso_fire_view.h view/oso_learn_children.h view/oso_scene_audio.h world/oso_megashoot.h
world/oso_rolling.h
world/oso_vent.h world/oso_plum_expiry.h world/oso_plum_steer.h
view/oso_scene.c view/oso_scene.h view/oso_view.h view/oso_remote.h campaign/oso_ai_watch.h
campaign/oso_campaign.h campaign/oso_director.h campaign/oso_shared_skip.h campaign/oso_ski_movie.h campaign/oso_morb_change.h campaign/oso_direct_teleport.h campaign/oso_temple_fight.h
campaign/oso_ski_dock.h
campaign/oso_movie_audience.h campaign/oso_ski_rescue.h campaign/oso_jail_movie.h campaign/oso_razor_movie.h
campaign/oso_temple_movie.h campaign/oso_razor_ending.h
campaign/oso_opening_prompts.h
campaign/oso_forest_direct.h campaign/oso_ball_exit.h campaign/oso_prelude.h
campaign/oso_mounted_finish.h campaign/finish_sites.inc campaign/oso_rodeo_movie.h
campaign/oso_staged_teleport.h campaign/oso_morb_fade.h campaign/oso_fade_recovery.h campaign/oso_colossus.h
campaign/oso_plum_relocation.h
view/oso_ski_view.h view/oso_mine_view.h
actors/oso_ski_loss.h
actors/oso_mine_ride.h actors/oso_mine_loss.h campaign/oso_mine_movie.h world/oso_plum_keys.h
world/oso_key_maps.h world/oso_cask.h
world/oso_earth.h world/oso_earth_sites.h world/oso_earth_animation.h
actors/oso_seat_departure.h campaign/oso_ly_rescue.h targeting/oso_jano_contact.h targeting/oso_foutch_contact.h campaign/oso_eco_exit.h
actors/oso_inert_helpers.h campaign/oso_poloc_dialogue.h
campaign/oso_teensie_escort.h campaign/oso_teensie_portal.h
world/oso_whale.h
world/oso_carmen.h
campaign/oso_clark_movie.h campaign/oso_jano_choice.h campaign/oso_jano_travel.h
campaign/oso_vulca_movie.h
campaign/oso_glob20_movie.h
campaign/oso_learn_movie.h
campaign/oso_glob_rescue.h campaign/oso_glob_sites.h campaign/oso_clark_switch.h
combat/oso_combat.h combat/combat_policy.h combat/oso_razor_rebound.h
menu/oso_destination.h menu/oso_menu.h menu/oso_text_input.h menu/oso_host_menu.h
view/oso_camera_follow.h view/oso_spectator.h combat/oso_combat_pool.h combat/oso_impact.h
world/oso_stage_totals.h world/oso_credit_ledger.h world/oso_interaction_policy.h world/oso_pickup_policy.h
world/oso_basic_lums.h world/oso_special_lum.h world/oso_fixed_alw.h world/oso_plum_mirror.h
world/oso_bast10.h
world/oso_island.h
world/oso_plum_recovery.h world/oso_cage_lums.h checkpoint_state/oso_generated_lums.h
actors/oso_plum_presence.h
world/oso_rescue_profiles.h checkpoint_state/oso_rescue_replay.h
world/oso_collapse.h
world/oso_chase.h
checkpoint_state/oso_health_transfer.h checkpoint_state/oso_health_actors.h checkpoint_state/oso_survivors.h
life/oso_death_health.h checkpoint_state/oso_wipe.h checkpoint_state/oso_wipe_source.h checkpoint_state/oso_wipe_runtime.h
checkpoint_state/oso_wipe_charge.h
campaign/oso_mine_docks.h targeting/oso_bast_barrel.h targeting/oso_bast_gunner.h view/oso_bast_playback.h campaign/oso_guide_watch.h
world/oso_pool_trace.h world/oso_respawn.h labels/oso_join_notice.h labels/oso_labels.h
scaling/oso_scale_policy.h scaling/oso_scale_types.h scaling/oso_scaling.h""".split()
# Compare installed versions across roles. The installers patch these files
# in place, including the checkpoint hooks in the copied life header.
HOOKS = ("include/GAM/GAM_advset.h", "oso.h", "oso_life.h", "AGO/AGO.c", "GAM/pc_winmain.c", "GAM/Engine.c", "GAM/GameEng.c", "GAM/Collisio.c", "GAM/ZdxStuff.c",
         "AI/Procedur.c", "AI/DsgMem.c", "AI/ActMain.c", "AI/Intell.c", "AI/Operator.c", "AI/Function.c", "AI/Functio1.c", "AI/FuncRay2.c", "AI/Cond.c",
         "oso_checkpoint.h", "oso_targeting.h", "GAM/Always.c", "AI/Keyword.c",
         "app/regress.c", "INO/INO.c", "GAM/Basic.c", "GAM/GamOpt.c", "GAM/GamSave.c", "GAM/GAM_advset.c",
         "GAM/Objinit.c", "GAM/Actions/SectInfo.c", "GAM/ia_dnm.c", "HIE/HieDraw.c",
         "MEC/MECBase.c", "MEC/MECBhv.c", "SCT/Sectdraw.c",
         "AI/CAM_Fnct.c",
         "AI/CAM_Proc.c", "AI/CAM_Base.c", "AI/CAM_Tool.c", "AI/oso_camera_channel.h",
         "GAM/PlayAnim/playevts.c", "SND/sndplay.c")
HOOKS += ('GAM/PlayAnim/PlayAnim.c', 'MEC/MECCol.c', 'GAM/Actions/Dynam.c', 'MEC/MECTools.c', 'MMG/SNA_reloc.c', 'GAM/ZeMem.c')


SHARED = ("Fix.sna", "Fix.gpt", "Fix.ptx", "Fix.rtb", "Fix.rtp", "Fix.rts", "Fix.rtt", "LEVELS0.DAT")
MAP_TYPES = (".sna", ".gpt", ".ptx", ".dsb")
GROUPS = ("installed level data", "relay protocol", "native co-op code")
CODE = re.compile(r"oso1(?:-[0-9a-f]{24}){3}")


class CheckError(Exception):
    """Only these fixed messages may be printed. Never emit a local path."""


def plain_file_info(path, *, directory=False):
    info = path.lstat()
    valid = stat.S_ISDIR(info.st_mode) if directory else stat.S_ISREG(info.st_mode) and info.st_size
    if not valid or getattr(info, "st_file_attributes", 0) & stat.FILE_ATTRIBUTE_REPARSE_POINT:
        raise CheckError("Expected ordinary local game files without redirection.")
    return info


def digest(path, *, source=False):
    plain_file_info(path)
    if source:
        return hashlib.sha256(path.read_bytes().replace(b"\r\n", b"\n")).digest()
    result = hashlib.sha256()
    with path.open("rb") as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b""):
            result.update(chunk)
    return result.digest()


def group(entries):
    result = hashlib.sha256()
    for name, value in sorted(entries):
        result.update(name.casefold().encode("ascii") + b"\0" + value)
    return result.hexdigest()[:24]


def level_files(tree):
    # Read only the installation location from the build configuration.
    config = tree / "local.json"
    if plain_file_info(config).st_size > 16384:
        raise CheckError("Unexpected build configuration.")
    game = json.loads(config.read_text(encoding="utf-8-sig"))["gog"]
    if not Path(game).is_absolute() or PureWindowsPath(game).drive.startswith("\\\\"):
        raise CheckError("A local game installation is required.")
    if sys.platform == "win32":
        from ctypes import windll
        if windll.kernel32.GetDriveTypeW(Path(game).anchor) == 4:  # DRIVE_REMOTE
            raise CheckError("A local game installation is required.")
    levels = Path(game).parent
    for folder in ("Data", "World", "Levels"):
        levels = levels / folder
        plain_file_info(levels, directory=True)
    maps = installed_levels(levels)
    if not maps:
        raise CheckError("Missing game levels.")
    for name in SHARED:
        yield name, digest(levels / name)
    for name in maps:
        folder = levels / name
        for ext in MAP_TYPES + (".pgb",):
            path = folder / (name + ext)
            if ext == ".pgb" and not path.exists():
                continue
            yield name.casefold() + ext, digest(path)


def native_files(root, tree):
    import campaign_patch

    role = {"patched": "host", "client": "windows"}[tree.name]
    engine = tree / "Rayman2.exe"
    release = tree / "build/Release"
    for folder in (tree, engine, tree / "build", release):
        plain_file_info(folder, directory=True)
    built = plain_file_info(release / "Rayman2.exe").st_mtime_ns
    campaign_patch.verify(engine, role)
    edits = campaign_patch.before_after(role)
    installed = {}
    for folder in ("include", "src"):
        for path in source_files(engine / folder):
            installed[path.relative_to(engine).as_posix()] = checked_source(path, built)
    if role == "windows":
        gl = tree / "GliGL3vf.dll"
        for folder in (gl, gl / "src", release / "DLL"):
            plain_file_info(folder, directory=True)
        linked = plain_file_info(release / "DLL/GliGL3vf.dll").st_mtime_ns
        key = "GliGL3vf.dll/src/oso_wgl.c"
        installed[key] = checked_source(tree / key, linked)
        if installed[key] != digest(root / "wgl/oso_wgl.c").hex():
            raise CheckError("Wrong renderer source. Refresh and rebuild.")

    if source_index(installed) != FINAL[role]:
        raise CheckError("Unexpected native source inventory. Refresh and rebuild.")
    original = installed.copy()
    copies = {("src/GAM/" if name.startswith("menu/") else "src/") + Path(name).name: name
              for name in COPIES}
    paths = set(copies).union(EXTRA)
    paths.update(name if name.startswith("include/") else "src/" + name for name in HOOKS)
    for key, (before, after) in edits.items():
        if key not in paths or installed.get(key) != after:
            raise CheckError("Unexpected native patch. Refresh and rebuild.")
        original[key] = before
    if source_index(original) != BASELINE[role]:
        raise CheckError("Unexpected native patch inputs. Refresh and rebuild.")
    for key, name in copies.items():
        # The host installer specializes chase; the authored file is the viewer copy.
        expected = CHASE if name == "world/oso_chase.h" else original[key]
        if digest(root / name).hex() != expected:
            raise CheckError("Native sources changed. Refresh and rebuild.")

    # Each machine checks its own column of the ordered host/viewer table.
    # Only after verification may it report the common identity of both builds.
    if len(paths) != 234 or source_index({key: installed[key] for key in paths}) != COLUMN[role]:
        raise CheckError("Wrong native sources for this role. Refresh and rebuild.")
    yield "ordered sources", bytes.fromhex(PAIR)
    for side in ("host", "windows"):
        yield side, bytes.fromhex(FINAL[side])


def source_files(folder):
    plain_file_info(folder, directory=True)
    for path in folder.iterdir():
        if stat.S_ISDIR(path.lstat().st_mode):
            yield from source_files(path)
        else:
            yield path


def checked_source(path, built):
    info = plain_file_info(path)
    if info.st_nlink != 1 or info.st_mtime_ns > built:
        raise CheckError("Native build is stale or linked. Refresh and rebuild this target.")
    return digest(path).hex()


def source_index(values):
    return hashlib.sha256(json.dumps(values, sort_keys=True).encode()).hexdigest()


BASELINE = {
    "host": "7a0eb06ade6bf245919be7a84ec791780f5ea012ac6104dee57023ee86d36c2b",
    "windows": "ac1d1fb10ba4a67084c54c361e9a1336cf8ecc016119a47c3375755f84a6329a",
}
CHASE = "323becf5af48b152b1fa98fb048e5d55a3ae3d099b2c5f41feb20e03dfc9c6d1"
EXTRA = ('src/AI/AI_Proto.c', 'src/AI/Fields.c', 'src/GAM/Actions/CollSet.c', 'src/GLI/Object.c', 'src/MEC/DNMCame.c')
FINAL = {'host': '39acbf1f46abdab7de2913643d14345bae010a3b4bd10bb028878bb4f273f0ac', 'windows': '225d7e98dbd9f8a7afec7889bdf1bae1c2554df5947473602bd6d47b7c6150cf'}
COLUMN = {'host': '4038d1d8d33eb410cbf19f19277d22a1449f257e44b45b8e2f160fca16f5e2b8', 'windows': '564831166ca97647c57609d19ce1d77eb57ae3c1ff4f6668775c6f061f46283d'}
PAIR = '13e5e2544d9fe2228fa8797c1563c3667888b60c488f8191d3d106cc0ac31846'


def fingerprint(role, root=ROOT):
    tree = root / ROLES[role]
    native = group(native_files(root, tree))
    protocol = group((name, digest(root / "net" / name, source=True)) for name in PROTOCOL)
    return "oso1-" + "-".join((group(level_files(tree)), protocol, native))


def differences(local, remote):
    if not CODE.fullmatch(remote):
        raise CheckError("Expected the complete oso1 code from the other PC.")
    return [label for label, a, b in zip(GROUPS, local.split("-")[1:], remote.split("-")[1:]) if a != b]


def main(argv=None, *, root=ROOT):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("role", choices=(*ROLES, "local"),
                        help="Use local to compare both builds in this kit")
    parser.add_argument("--compare", metavar="CODE", help="Compare against the other PC's printed code")
    args = parser.parse_args(argv)
    try:
        if args.role == "local":
            if args.compare is not None:
                parser.error("Use host or guest with --compare")
            local = fingerprint("host", root)
            remote = fingerprint("guest", root)
        else:
            local = fingerprint(args.role, root)
            remote = args.compare
        print(local)
        if remote is not None:
            changed = differences(local, remote)
            if changed:
                print("Different " + ", ".join(changed))
                return 1
            print("Checked files match. Network connectivity and gameplay remain untested.")
        return 0
    except CheckError as error:
        print(error, file=sys.stderr)
    except (OSError, ValueError, TypeError, KeyError, RecursionError):
        print("Check the local build, installation path and required game data.", file=sys.stderr)
    return 2


if __name__ == "__main__":
    sys.exit(main())
