"""Run local co-op checks without starting a game. Optional verified source zip."""
import argparse
import ast
from pathlib import Path
import os
import shutil
import subprocess
import sys
import tempfile
import zipfile

ROOT = Path(__file__).resolve().parents[1]
MODULES = """net.test_net net.test_host net.test_campaign net.test_checkpoints net.test_host_slots
net.test_exit_awards net.test_lum_reserve net.test_charge_reserve net.test_ending_commit net.test_boss_commit net.test_credits_reader net.test_credits_drop net.test_wipe_rejoin net.test_progress net.test_permanent_unlocks net.test_generated_lums net.test_party net.test_cinematics net.test_flow net.test_reconnect net.test_menu_server
net.test_special_lum net.test_fixed_lums net.test_health_transfer net.test_osc8 net.test_wipe net.test_wipe_session net.test_transfer_reservations combat.test_special_lum_hooks
world.test_rewards world.test_interactions world.test_sparse_carry world.test_carmen abilities.test_grapple_party abilities.test_early_route
campaign.test_spectator_evidence campaign.test_guardian_progress targeting.test_guardian_route
coop3.test_combat coop3.test_objects coop3.test_story coop3.test_recovery
coop3.test_session net.test_capacity net.test_live_sessions net.test_skip_departures net.test_host_exit world.test_native_hooks
combat.test_kill_counter campaign.test_compile_events campaign.test_steering world.test_profiles
net.test_world_ring net.test_input_timeline net.test_vehicle net.test_movie net.test_cast net.test_pause_relay net.test_completion net.test_air_hud combat.test_hooks targeting.test_water_trial
campaign.test_guide world.test_switch_consumers targeting.test_whale_live targeting.test_jano_probe net.test_recovery
combat.test_facing combat.test_hit_sources combat.test_rhop_progress view.test_air_preview""".split()
# Only qa/test_*.py contains importable offline checks. The menu harness and
# live scripts elsewhere in the kit can launch processes when imported.
MODULES.extend("qa." + p.stem for p in sorted((ROOT / "qa").glob("test_*.py"))
               if p.is_file() and not p.is_symlink() and p.stem.isidentifier())
NATIVE = """actors/test_seats.c actors/test_cinematic_hold.c actors/test_chair_arrival.c abilities/test_abilities.c combat/test_combat.c
actors/test_driver_binding.c actors/test_shell_ride.c actors/test_ski_ride.c actors/test_bonus_race.c net/test_vehicle.c view/test_shell_proxy.c view/test_bonus_view.c
campaign/test_shell_exit.c campaign/test_hub_delegate.c campaign/test_guardian_fight.c campaign/test_razor_victory.c
campaign/test_razor_party.c campaign/test_razor_recovery.c actors/test_razor_driver.c
view/test_razor_view.c combat/test_razor_charge.c
campaign/test_ball_exit.c campaign/test_mounted_finish.c life/test_survivors.c
campaign/test_morb_change.c campaign/test_morb_fade.c campaign/test_direct_teleport.c campaign/test_forest_direct.c campaign/test_temple_fight.c campaign/test_staged_teleport.c
view/test_ski_view.c actors/test_ski_loss.c view/test_mine_view.c campaign/test_colossus.c
actors/test_mine_passenger.c campaign/test_mine_boarding.c
actors/test_mine_ride.c actors/test_mine_loss.c actors/test_mine_rail.c campaign/test_mine_movie.c world/test_plum_keys.c
actors/test_seat_departure.c campaign/test_ly_rescue.c targeting/test_jano_contact.c campaign/test_eco_exit.c
actors/test_inert_helpers.c campaign/test_poloc_dialogue.c
campaign/test_plum_relocation.c
campaign/test_razor_ending.c
campaign/test_clark_movie.c campaign/test_jano_choice.c
view/test_scene_receipt.c campaign/test_razor_intermission.c world/test_megashoot.c world/test_special_lum.c
life/test_encounters.c life/test_four.c life/test_death_health.c view/test_scene.c view/test_spectator.c
coop3/test_ui.c coop3/test_remote.c scaling/test_scaling.c labels/test_join_notice.c
net/test_extra.c net/test_motion.c net/test_retry.c net/test_world_ref.c actors/test_actor_io.c view/test_view.c view/test_remote.c
targeting/test_targeting.c targeting/test_targeting_four.c world/test_pickup_four.c view/test_camera_follow.c
combat/test_authority.c combat/test_grapple_interrupt.c combat/test_guardian_authority.c combat/test_clark_authority.c combat/test_axel_authority.c combat/test_razor_rebound.c world/test_interaction_policy.c campaign/test_director.c
combat/test_razor_counter.c
checkpoint_state/test_checkpoint_state.c checkpoint/test_landing.c life/test_midfight.c abilities/test_movement.c
checkpoint/test_placement.c
life/test_support.c campaign/test_runtime.c campaign/test_boundary.c net/test_level.c menu/test_destination.c world/test_sector_set.c
world/test_sector_union.c world/test_sector_controller.c world/test_mushroom.c targeting/test_water_trial.c
world/test_basic_lums.c world/test_fixed_alw.c world/test_plum_mirror.c
world/test_plum_recovery.c world/test_cage_lums.c checkpoint_state/test_generated_lums.c
world/test_rescue_profiles.c campaign/test_mine_docks.c targeting/test_bast_barrel.c world/test_earth.c
checkpoint_state/test_rescue_replay.c checkpoint_state/test_rescue_codec.c
checkpoint_state/test_health_transfer.c checkpoint_state/test_wipe_rejoin.c checkpoint_state/test_health_actors.c
world/test_credit.c world/test_platform.c world/test_pickups.c world/test_respawn.c""".split()
if os.name == "nt":
    NATIVE.append("net/test_movie_cast.c")
    NATIVE.append("net/test_air_hud.c")
    NATIVE.extend(("campaign/test_shared_skip.c", "campaign/test_shared_return.c"))


def sources():
    files = set("""build.ps1 setup.ps1 install.py refresh.py campaign_patch.py walking_install.py oso_camera_channel.h metrics.py null_driver.py null_driver.h
oso.h oso_net.h oso_net.c runtime.py play.py demo.py capture.py README.md Controllers.cmd
work/integrate.py work/oso.h""".split())
    for name in """actors labels life menu net qa view world wgl campaign targeting
checkpoint checkpoint_state scaling abilities combat coop3 private_kit""".split():
        for path in (ROOT / name).iterdir():
            if path.is_file() and (path.suffix in {".py", ".h", ".c", ".inc", ".js", ".md", ".rules", ".labels"}
                                   or path.name in ("join.txt","START-HERE.txt")):
                files.add(path.relative_to(ROOT).as_posix())
    files.add("campaign_patch/manifest.json")
    for path in (ROOT / "campaign_patch").rglob("*"):
        if path.is_file():
            files.add(path.relative_to(ROOT).as_posix())
    for name in sorted(files):
        path = ROOT / name
        if not path.is_file() or path.is_symlink() or ROOT not in path.resolve().parents:
            raise ValueError(name)
        if path.suffix == ".py":
            ast.parse(path.read_bytes(), filename=name)
        yield path


def native_checks(tmp):
    cc = next((shutil.which(x) for x in ("cl", "clang", "gcc", "cc") if shutil.which(x)), None)
    if not cc:
        print("SKIP C tests. Use a Visual Studio developer shell or a C99 compiler.")
        return False
    failed = []
    for name in NATIVE:
        paths = [str(ROOT / name)]
        if name == "campaign/test_shared_return.c":
            shutil.copyfile(ROOT / "campaign/reviewed.rules", tmp / "reviewed.rules")
        if name == "coop3/test_ui.c":
            paths.append(str(ROOT / "coop3/oso_ui.c"))
        exe = tmp / (Path(name).stem + (".exe" if os.name == "nt" else ""))
        if Path(cc).stem.lower() == "cl":
            cmd = [cc, "/nologo", "/TC", "/std:c11", "/W3", "/I" + str(ROOT / "scaling"),
                   "/Fe" + str(exe), *paths]
        else:
            cmd = [cc, "-std=c99", "-Wall", "-I", str(ROOT / "scaling"), "-o", str(exe), *paths, "-lm"]
        if name in ("actors/test_ski_loss.c", "actors/test_mine_loss.c", "actors/test_mine_rail.c"):
            include = str(ROOT / "patched/Rayman2.exe/include")
            cmd[1:1] = ["/I"+include] if Path(cc).stem.lower()=="cl" else ["-isystem", include]
        if name == "campaign/test_shared_skip.c":
            subprocess.run([sys.executable, "-B", "-m", "campaign.shared_skip_fixture", str(tmp.resolve())],
                           cwd=ROOT, check=True)
            cmd[1:1] = [("/I" if Path(cc).stem.lower()=="cl" else "-I") + str(tmp.resolve())]
        if name in ("net/test_air_hud.c", "net/test_movie_cast.c"):
            cmd[1:1] = ["/I"+str(ROOT/n) for n in (".","net","view","world","labels","checkpoint_state","actors")]
        if name in ("campaign/test_morb_fade.c", "campaign/test_eco_exit.c", "campaign/test_jano_choice.c",
                    "campaign/test_plum_relocation.c"):
            include = str(ROOT / "actors")
            cmd[1:1] = ["/I"+include] if Path(cc).stem.lower()=="cl" else ["-I", include]
        try:
            subprocess.run(cmd, check=True, cwd=tmp, timeout=60)
            subprocess.run([str(exe)], check=True, cwd=tmp, timeout=30)
        except (subprocess.CalledProcessError, subprocess.TimeoutExpired) as exc:
            failed.append(name)
            print("FAILED", name, exc, flush=True)
    if failed:
        raise RuntimeError("Failed native fixtures: " + ", ".join(failed))
    print(len(NATIVE), "native fixtures passed", flush=True)
    return True


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--archive", type=Path, help="Create a new source-only archive after all checks")
    args = parser.parse_args()
    files = list(sources())
    print(len(files), "source files checked", flush=True)
    subprocess.run([sys.executable, "-B", "-m", "unittest", *MODULES], cwd=ROOT, check=True)
    node = shutil.which("node")
    if node:
        subprocess.run([node, "qa/test_presentation.js"], cwd=ROOT, check=True, timeout=30)
    else:
        print("SKIP presentation checks, node was not found")
    with tempfile.TemporaryDirectory(prefix="oso-verify-") as tmp:
        compiled = native_checks(Path(tmp))
    if not compiled or not node:
        return 2
    if args.archive:
        with zipfile.ZipFile(args.archive, "x", zipfile.ZIP_DEFLATED) as z:
            for path in files:
                z.write(path, path.relative_to(ROOT).as_posix())
        with zipfile.ZipFile(args.archive) as z:
            bad = z.testzip()
            if bad:
                raise RuntimeError("Archive verification failed at " + bad)
        print("Source archive", args.archive.resolve())
    print("Module checks passed. Native game build and multiplayer runs are separate.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
