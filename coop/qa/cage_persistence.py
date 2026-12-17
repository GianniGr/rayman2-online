"""Read-only evidence check for native Learn_10 rescues and their saves.

Run python -B -m qa.cage_persistence DIRECTORY on a standalone Learn_10 visit
or an abilities.early_route recording using --entry-from. Add --entry-from SOURCE
here to check byte identity with the original three-map campaign as well.
Use --actor 64 to select the second cage. A shared recording checks both
grants and the reserve after the final grant, regardless of award order.
Keep campaign.json and its companion files alongside the interaction, impact,
life and full world logs plus frames.jsonl. No game is launched. The final
check stages a copy of the exact rescue reserve in otherwise empty scratch.
Native restore and successful map traversal require their own live evidence.
"""
import argparse
import json
from pathlib import Path
import tempfile

from net.campaign import Campaign
from net.checkpoints import registered_awards, valid_entry
from net.progress import Progress
from qa.checkpoint_live import lines, require, world_fields
from qa.first_cage import verify_capture
from qa.flag_sync import samples
from qa.progress_events import FLAGS, WORDS, only

LEVEL = "Learn_10"
ROUTE = ("Jail_10","Jail_20",LEVEL)


def visit(folder, original=None):
    """Validate the retained campaign and original native arrival, read-only."""
    profile = folder/"campaign.json"
    raw = profile.read_bytes()
    meta = json.loads(raw)
    require(meta.get("campaign_id"), "Campaign lacks a durable identity")
    game = Campaign(profile,ROUTE,LEVEL)
    require(game.level==LEVEL and game.campaign_id==meta["campaign_id"],
            "Unexpected campaign identity or level")
    slot = Progress.for_campaign(profile,game.revision)
    if game.revision==1:
        require(game.visited==(LEVEL,) and game.previous is None and original is None,
                "Invalid standalone tutorial")
        return game.revision,slot,None
    require(game.revision==3 and game.visited==ROUTE and game.previous=="Jail_20",
            "Expected the original Jail_10 to Jail_20 to Learn_10 route")
    transfer = slot.entry.read_bytes()
    require(valid_entry(transfer,LEVEL) and registered_awards(transfer) is not None
            and not ({840,841} & registered_awards(transfer)) and slot.entry_data(LEVEL)==transfer,
            "Missing, inconsistent or previously owned tutorial transfer")
    if original is not None:
        source = original/"campaign.json"
        require(source.read_bytes()==raw and
                Progress.for_campaign(source,3).entry.read_bytes()==transfer,
                "Recording does not match the source visit")
    return game.revision,slot,transfer


def grant_save(folder,actor,grants,life):
    proof = verify_capture(folder,actor=actor)
    native, = [int(row[2]) for row in grants if row[3]==str(actor)]
    label = {78:"CAGE_SAVE ",64:"CAGE2_SAVE "}[actor]
    saves = [row.split() for row in life if row.startswith(label)]
    require(len(saves)==1 and len(saves[0])==4, "Expected one completed cage save")
    _, tick, source, grant = saves[0]
    require(source in {"CAGE","SAI","PLACEMENT","OVERLAP"} and int(grant)==native and
            tick.isascii() and tick.isdecimal() and proof["grant"]<=int(tick)<=0xffffffff,
            "Unrelated or forced checkpoint")
    return dict(proof,checkpoint=int(tick),source=source)


def verify(folder, original=None, *, actor=78):
    interaction = only(folder,"*.interaction.log")
    grants = [r.split() for r in lines(interaction) if r.startswith("CAGE_GRANT ")]
    life = lines(interaction.with_name(interaction.name[:-len(".interaction.log")]+".life.log"))
    require(grants and all(len(r)==9 and r[3] in ("78","64") for r in grants),
            "Missing or unexpected native grant")
    actors = {int(row[3]) for row in grants}
    require(actor in actors, "Missing requested cage grant")
    proofs = {who:grant_save(folder,who,grants,life) for who in actors}
    tick = max(proof["checkpoint"] for proof in proofs.values())
    keys = {proof["key"] for proof in proofs.values()}
    profile = folder/"campaign.json"
    revision,slot,transfer = visit(folder,original)
    world = only(folder,"*.world.log")
    cells = samples(world, host=True, channel=b"CELLS")
    flags = samples(world, host=True, channel=b"FLAGS")
    if transfer:
        incoming = world_fields(transfer)
        require(1 in cells and 1 in flags and
                cells[1][26]==int.from_bytes(incoming["42[26]"][-1],"little") and
                flags[1][3]==int.from_bytes(incoming[46][-1],"little"),
                "Opening differs from incoming cage state")
    primary = slot.candidate(LEVEL,max(cells))
    require(primary and primary[0]>=tick and primary[3]==slot.path.read_bytes() and
            keys <= (registered_awards(primary[2]) or set()), "Missing complete rescue checkpoint")
    # Two distinct interactions may occur in one native frame. The wire
    # publishes the resulting byte once, after the last increment.
    counts = {}
    for row in grants:
        proof = proofs[int(row[3])]
        ready = proof["grant"]
        mask = 1 << ((proof["key"]-1)%32)
        require(ready>1 and ready-1 in cells and not cells[ready-1][26]&mask and
                ready-1 in flags and int(row[7])==counts.get(ready,flags[ready-1][3]),
                "Missing native grant boundary")
        counts[ready] = proof["count"]
        require(all(t in cells and cells[t][26]&mask for t in range(ready,primary[0]+1)),
                "Missing or lost ownership after the rescue")
    require(all(t in flags and flags[t][3]==count for t,count in counts.items()),
            "Missing grant increment")
    with tempfile.TemporaryDirectory() as work:
        isolated = Path(work)/profile.name
        isolated.write_bytes(profile.read_bytes())
        replay = Progress.for_campaign(isolated,revision)
        if transfer:
            replay.entry.write_bytes(transfer)
        replay.earned.write_bytes(slot.earned.read_bytes())
        scratch = Path(work)/"private"
        require(replay.resume(scratch,LEVEL)==tick, "No exact reserve for this rescue")
        if transfer:
            require((scratch/"checkpoint-state.entry").read_bytes()==transfer,
                    "Lost original tutorial transfer during recovery")
        state = (scratch/"checkpoint-state.bin").read_bytes()
        fields = world_fields(state)
        require(tick in cells and tick in flags and
                tuple(int.from_bytes(fields[k][-1],"little") for k in FLAGS+WORDS)
                == flags[tick]+cells[tick], "Rescue reserve differs from the host World tuple")
    return dict(proofs[actor], reserve=tick, keys=sorted(keys), latest=primary[0], reserve_fields=52,
                revision=revision, source_matched=original is not None)


if __name__=="__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("folder",type=Path)
    cli.add_argument("--entry-from",type=Path)
    cli.add_argument("--actor",type=int,choices=(78,64),default=78)
    args = cli.parse_args()
    print(json.dumps(verify(args.folder,args.entry_from,actor=args.actor),sort_keys=True))
