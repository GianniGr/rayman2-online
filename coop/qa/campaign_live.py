"""Hidden native map transfer, restart or direct --enemy, --boss, --guardian, --rhop and --switch-route probes.

Use --rhop --rhop-logs for per-guest camera.log and apply.log alongside
the host capture. Run qa/playtest_report.py on each guest-N directory.
"""
from pathlib import Path
import subprocess as sp
import os, sys, tempfile, json
from flag_sync import check_flags, check_pickup, check_pickup_cell
from enemy_sync import check_enemy_sync, require_water_enemies, check_target_log, require_boss, guardian_targets, guardian_rules
rhop_logs = "--rhop-logs" in sys.argv[1:]
if rhop_logs and ("--rhop" not in sys.argv[1:] or "--late-boss" in sys.argv[1:]):
    raise SystemExit("--rhop-logs requires --rhop")
if "--late-boss" in sys.argv[1:]:
    from late_boss import main
    raise SystemExit(main())
root = Path(__file__).resolve().parents[1]
os.chdir(root)
out = Path(tempfile.mkdtemp(prefix="oso-campaign-"))
evidence_root=root/"buildlogs"/"evidence"
evidence_root.mkdir(parents=True,exist_ok=True)
evidence=Path(tempfile.mkdtemp(prefix="campaign-",dir=evidence_root))
print("Evidence",evidence,flush=True)
print(out, flush=True)
save = out / "progress.json"
results = []
players = 4 if "--four" in sys.argv[1:] else 2
sample_taps = "--sample-taps" in sys.argv[1:]
require_taps = "--require-delivery" in sys.argv[1:]
if require_taps and not sample_taps:
    raise SystemExit("--require-delivery needs --sample-taps")
sample_controls = sample_taps or "--sample-controls" in sys.argv[1:]
samples = sample_controls or "--samples" in sys.argv[1:]
barrel_route = "--barrel" in sys.argv[1:]
switch_route = "--switch-route" in sys.argv[1:]
platform_route = "--platform" in sys.argv[1:]
enemy_route = "--enemy" in sys.argv[1:]
pickup_route = "--pickup" in sys.argv[1:]
rhop_route = "--rhop" in sys.argv[1:]
boss_route = "--boss" in sys.argv[1:] or "--guardian" in sys.argv[1:] or rhop_route
if sum(s in sys.argv[1:] for s in ("--boss","--enemy","--guardian","--rhop","--pickup","--platform","--barrel","--switch-route")) > 1:
    raise SystemExit("Select --boss, --guardian, --rhop, --enemy, --platform, --barrel, --pickup or --switch-route")
if switch_route and players!=2:
    raise SystemExit("--switch-route requires two players")
if barrel_route and players!=2:
    raise SystemExit("--barrel requires two players")
if pickup_route and players!=2:
    raise SystemExit("--pickup requires two players")
direct_route = barrel_route or switch_route or platform_route or boss_route or enemy_route or pickup_route
start_level = "Astro_00" if enemy_route else "Morb_00"
if pickup_route:
    start_level = "Water_10"
if boss_route or switch_route:
    start_level = "Helic_30" if "--guardian" in sys.argv[1:] else "Morb_20"
if barrel_route:
    start_level="Cask_30"
if platform_route:
    start_level = "Nave_15"
if rhop_route:
    start_level = "Rhop_10"
test_lock = "--test-lock" in sys.argv[1:]
if test_lock and start_level!="Helic_30":
    raise SystemExit("--test-lock requires --guardian")
seats = range(1, players + 1)
def jump_steps(index):
    # Leave room for both map launches on a loaded machine. Stagger the
    # taps per client and keep all 14 inside the second playable map.
    return range(1830+index,2240,31)

def loading_steps(index):
    # The forced transfer stalls on the last Morb tick. Prove these two
    # additional one-frame presses are captured but never sent or applied.
    return (1330+index,1361+index)

def run(number, target):
    folder=out/str(number)
    folder.mkdir()
    logs=evidence/str(number)
    logs.mkdir()
    env={k:v for k,v in os.environ.items() if not k.startswith(("OSO_", "R2_REGRESS_"))}
    if target: env["OSO_TEST_LEVEL_NEXT"]=target
    env["OSO_IMPACT_LOG"]=str(logs/"impact.log")
    env["OSO_TARGET_LOG"]=str(logs/"target.log")
    if sample_taps:
        # Preserve timed RECV, COMMIT and native samples even on a failed
        # delivery assertion. Journals contain no player names or secrets.
        env["OSO_INPUT_AUDIT"]=str(logs)
    if switch_route:
        env["OSO_SHOT_LOG"]=str(logs/"shot.log")
        # A timed attack can miss when camera headings diverge. Retain the
        # native switch decision so the observer can distinguish an owned hit.
        env["OSO_AI_WATCH"]="28"
    options = ["--rules",str(guardian_rules(root,folder))] if test_lock else []
    command = [sys.executable,"-B","net/host.py","--campaign",str(save),"--frames","6300" if rhop_route else "1350","--port","0",
                     "--level",start_level,*options,
                     "--trace-dir",str(logs),"--record-world",
                     "--players",str(players),"--capacity",str(players),"--stop-file",str(folder/"stop")]
    if pickup_route or barrel_route:
        command = [sys.executable,"-B","qa/flag_pickup.py",str(logs),str(folder/"stop"),str(save),start_level]
    host = sp.Popen(command,env=env,stdout=sp.PIPE,stderr=sp.STDOUT,text=True)
    for line in host.stdout:
        print(line.strip(),flush=True)
        if line.startswith("READY "):
            port=int(line.split()[1])
            break
    else: raise RuntimeError("Host failed")
    script=(root/"menu/join.txt").read_text().split("# Type")[0]+"680 685 DOWN\n"
    for i,c in enumerate(str(port)):
        t=720+i*10
        script+=f"{t} {t+2} 0x{'1234567890'.index(c)+2:02x}\n"
    keys=folder/"keys.txt"
    script+="800 805 DOWN\n850 855 ENTER\n"
    # Rhop's idle movie ends near frame 5000. Do not send skip inputs
    # or simulate a lock. Require real post-movie movement and host HP.
    if (boss_route or switch_route) and not test_lock and not rhop_route:
        script+="1140 1750 UP\n" if switch_route else "1140 2180 UP\n"
        script+=("1210 1215 A\n1290 1296 A\n1370 1380 A\n1470 1500 A\n"
                 "1530 1540 SPACE\n1590 1600 A\n1660 1670 A\n")
        if switch_route:
            # On the last approach jump actor 28 was 40 degrees clockwise
            # from our heading. Angle diagonally and fire before the next ledge.
            script+="1670 1720 RIGHT\n1680 1690 SPACE\n"
        else:
            script+="1760 1770 A\n1880 1890 A\n1960 1970 A\n2070 2090 A\n2110 2120 A\n"
    keys.write_text(script)
    guest_frames = "7250" if rhop_route else "2430" if sample_taps else "2300" if target or direct_route else "1650"
    guest_timeout = 210 if rhop_route else 75
    jobs=[]
    try:
        for i in seats:
            prefix=folder/str(i)
            prefix.mkdir()
            if sample_controls:
                keys=prefix/"controls.txt"
                direction=("UP","DOWN","LEFT","RIGHT")[i-1]
                steering=(f"1820 1843 {direction}\n1950 1973 {direction}\n" if sample_taps
                          else f"1600 1623 {direction}\n1740 1763 {direction}\n")
                frozen=loading_steps(i) if target else ()
                taps="".join(f"{t} {t} A\n" for t in (*frozen,*jump_steps(i))) if sample_taps else ""
                keys.write_text(script+steering+taps)
            enemy_log=logs/("client-%d.enemy.log" % i)
            enemy_log.touch()
            env={k:v for k,v in os.environ.items() if not k.startswith(("OSO_", "R2_REGRESS_"))}
            if barrel_route:
                env["OSO_CARRY_LOG"]=str(logs/("client-%d.carry.log" % i))
            if platform_route:
                env["OSO_PLATFORM_LOG"]=str(logs/("client-%d.platform.log" % i))
            if sample_taps:
                env["OSO_EDGE_LOG"]=str(logs/("client-%d.edges.log" % i))
            if samples:
                env.update(OSO_INPUT_SAMPLES="1",OSO_SAMPLE_LOG=str(logs/("client-%d.sample.log" % i)),
                           OSO_HISTORY_LOG=str(logs/("client-%d.history.log" % i)),
                           OSO_CORRECTION_LOG=str(logs/("client-%d.correction.log" % i)),
                           OSO_PREDICTION_LOG=str(logs/("client-%d.prediction.log" % i)))
            env["OSO_ENEMY_LOG"]=str(enemy_log)
            if boss_route:
                env["OSO_BOSS_APPLY_LOG"]=str(logs/("client-%d.boss.log" % i))
            if pickup_route:
                env["OSO_PICKUP_APPLY_LOG"]=str(logs/("client-%d.retired.log" % i))
                env["OSO_CLIENT_CREDIT_LOG"]=str(logs/("client-%d.counts.log" % i))
            if rhop_logs:
                # Launch order only. CAMERA and APPLY record the assigned seat.
                guest=logs/f"guest-{i}"
                guest.mkdir()
                env["OSO_CAMERA_LOG"]=str(guest/"camera.log")
                env["OSO_APPLY_LOG"]=str(guest/"apply.log")
            env["OSO_CLIENT_FLAGS_LOG"]=str(logs/("client-%d.flags.log" % i))
            env["OSO_CLIENT_CELLS_LOG"]=str(logs/("client-%d.cells.log" % i))
            env.update(R2_REGRESS_ADVSET="1",OSO_PACE="1",OSO_PROFILE=str(prefix/"profile"),OSO_MENU_TRACE=str(prefix/"menu"),OSO_NET_LOG=str(prefix/"net"),OSO_VIEW_LOG=str(prefix/"view"))
            jobs.append(sp.Popen([sys.executable,"-B","runtime.py","patched","patched/build/Release/Rayman2.exe",str(prefix/"frames"),"--dx6","--level","-","--input",str(keys),"--frames", guest_frames,"--timeout",str(guest_timeout),"--ini","LanguageChosen=0"],env=env))
        codes=[job.wait(timeout=guest_timeout+10) for job in jobs]
    finally:
        (folder/"stop").touch()
        try:
            log=host.communicate(timeout=28)[0]
        except sp.TimeoutExpired:
            host.terminate()
            log=host.communicate(timeout=5)[0]
        for job in jobs:
            if job.poll() is None:
                job.terminate()
                job.wait(timeout=5)
        print(log,flush=True)
    progress=json.loads(save.read_text())
    print(progress,flush=True)
    result=dict(run=number,host=host.returncode,clients=codes,progress=progress,levels=[])
    seen=set()
    for i in seats:
        prefix=folder/str(i)
        trace=(prefix/"menu").read_text()
        print(trace[-340:],flush=True)
        if players==4:
            rows=[row.split() for row in (prefix/"view").read_text().splitlines()]
            mine={int(row[2]) for row in rows if row[0]=="VIEW" and row[4:6]==["1","1"]}
            assert len(mine)==1, ("missing or changed local seat",i,mine)
            seen.update(mine)
            extra={n:{row[1] for row in rows if row[0]=="VIEW_EXTRA" and row[2]==str(n)} for n in (3,4)}
            common=extra[3] & extra[4]
            print("client",i,"seat",sorted(mine),"frames with seats 3 and 4",len(common),flush=True)
            assert len(common)>20
        frames=(prefix/"frames").read_text()
        counts={m:frames.count(" mode=9 lvl="+m+" ") for m in [start_level,"Water_10"]}
        result["levels"].append(counts)
        print(counts,flush=True)
        if pickup_route:
            assert counts["Water_10"]>20
        elif direct_route:
            assert counts[start_level]>20 and not counts["Water_10"]
        else:
            assert counts["Water_10"]>20 and (counts["Morb_00"]>20 if target else counts["Morb_00"]==0)
        assert trace.count(" campaign-level ") == int(bool(target))
    if players==4: assert seen==set(seats), ("missing seats",seen)
    expected=(1,start_level) if direct_route else (2,"Water_10")
    assert (progress["revision"],progress["level"])==expected and not any(codes) and host.returncode==0
    worlds=list(logs.glob("*.world.log"))
    assert len(worlds)==1, ("missing session world",worlds)
    if samples:
        from input_samples import check_samples, check_timing, check_history, check_correction
        result["samples"]=check_samples(worlds[0],logs,players)
        print("Host input readbacks",result["samples"],flush=True)
        result["timing"]=check_timing(worlds[0],logs,players,require_controls=sample_controls)
        print("Input timing",result["timing"],flush=True)
        result["history"]=check_history(worlds[0],logs,players,require_controls=sample_controls)
        print("Input history",result["history"],flush=True)
        result["corrections"]=check_correction(worlds[0],logs,players,require_controls=sample_controls)
        print("Native local corrections",result["corrections"],flush=True)
        if sample_taps:
            from input_edges import check_edges, transfer_boundary
            boundary=transfer_boundary(logs,target) if target else None
            result["edges"]=check_edges(worlds[0],logs,players,require_delivery=require_taps,
                                        transfer_tick=boundary)
            print("Tap delivery",result["edges"],flush=True)
            # A missing capture is invisible to the network verifier. Match
            # counts against the scheduled inputs even if seat order changes.
            if require_taps and sorted(v["captured"] for v in result["edges"].values()) != sorted(
                    len(jump_steps(i)) for i in seats):
                raise RuntimeError("The clients did not capture every scheduled jump")
            if target and any(v["blocked_loading"]!=len(loading_steps(1)) for v in result["edges"].values()):
                raise RuntimeError("The clients did not capture both forced loading presses")
    if switch_route:
        from switch_live import observe
        result["switch"]=observe(logs,worlds[0])
        print("Morb_20 switch route",json.dumps(result["switch"]),flush=True)
        results.append(result)
        return
    if barrel_route:
        from platform_sync import check_barrel
        result["barrel"]=check_barrel(worlds[0],[logs/("client-%d.carry.log" % i) for i in seats])
        print("Barrel readback",result["barrel"],flush=True)
        results.append(result)
        return
    if platform_route:
        from platform_sync import check_platforms
        result["platforms"]=check_platforms(worlds[0],[logs/("client-%d.platform.log" % i) for i in seats])
        print("Moving platform readback",result["platforms"],flush=True)
        results.append(result)
        return
    audit=check_enemy_sync(worlds[0],[logs/("client-%d.enemy.log" % i) for i in seats])
    print("Enemy readback",json.dumps(audit,sort_keys=True),flush=True)
    result["enemy_readback"]=audit
    clients=[logs/("client-%d.flags.log" % i) for i in seats]
    result["flags"]=check_flags(worlds[0],clients)
    print("Registered player fields",result["flags"],flush=True)
    cell_clients=[logs/("client-%d.cells.log" % i) for i in seats]
    result["cells"]=check_flags(worlds[0],cell_clients,channel=b"CELLS")
    print("Registered World array",result["cells"],flush=True)
    if pickup_route:
        credit, = logs.glob("*.credit.log")
        result["pickup"]=check_pickup(worlds[0],clients,credit)
        result["pickup"]["world_42"]=check_pickup_cell(worlds[0], result["pickup"]["tick"], cell_clients)
        result["pickup"]["evidence"]="Host and two native guest readbacks of FLAGS and CELLS"
        print("Water_10 pickup on both native guests",result["pickup"],flush=True)
    if rhop_route and not (logs/"target.log").exists():
        # This map can contain only the native scripted boss. No lock is
        # inferred from HP, and a missing target trace is never aggro proof.
        result["targeting"]={"status":"no scoped targets observed"}
    else:
        result["targeting"]=check_target_log(logs/"target.log",players)
    print("Target selection",result["targeting"],flush=True)
    if audit["status"]!="matched":
        print("INCONCLUSIVE enemy visibility on this route. No shared position proof.",flush=True)
    if boss_route:
        result["boss"]=require_boss(audit,players,start_level)
        if start_level=="Helic_30":
            result["guardian_targeting"]=guardian_targets(logs/"target.log",test_lock)
            print("Guardian targeting",result["guardian_targeting"],flush=True)
        print(start_level,"boss position and HP",result["boss"],flush=True)
    elif enemy_route:
        # A collection of single sightings of unrelated IDs cannot prove sustained sync.
        tracked=[a for a in audit["common_actors"] if a["common_ticks"]>=20 and
                 (a["family"],a["model"])==("pirate_sbire","MIC_SbireNinja")]
        if not tracked:
            raise RuntimeError("Need 20 common ticks for one ninja on "+start_level)
        if not any(a["max_distance"]>.01 for a in tracked):
            print("Stationary position match only. Enemy motion remains unverified.",flush=True)
        if not any(a.get("health_tiers",{}).get("8/8" if players==4 else "5/5",0)>=20 for a in tracked):
            raise RuntimeError("Need 20 common ticks at full party HP for one ninja on "+start_level)
    elif not pickup_route:
        require_water_enemies(audit,players)
    report=sp.run([sys.executable,"-B","campaign/compile_events.py",str(logs),
                   "--worksheet",str(logs/"review.csv")],stdout=sp.PIPE,check=True)
    (logs/"visits.json").write_bytes(report.stdout)
    if rhop_logs:
        for i in seats:
            for name in ("camera.log","apply.log"):
                path=logs/f"guest-{i}"/name
                if not path.is_file() or not path.stat().st_size:
                    raise RuntimeError(f"Missing or empty Rhop guest trace: {path}")
    print("Wrote campaign observations to",logs,flush=True)
    results.append(result)
run(1,None if direct_route else "Water_10")
if players==2 and not direct_route: run(2,None)
(out/"results.json").write_text(json.dumps(results,indent=2))
(evidence/"results.json").write_text(json.dumps(results,indent=2))
print("OBSERVATION ONLY" if switch_route else "PASS",flush=True)
