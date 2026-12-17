"""Opt-in local guardian input journals. Neither replay nor analysis sends input."""
from collections import Counter
from bisect import bisect_right
from hashlib import sha256
import json


class SendJournal:
    """Keep the original INPUTX call and buffer only numeric metadata during play."""
    def __init__(self,clock=None):
        if clock is None:
            from net.server import audit_ns
            clock=audit_ns
        self.clock=clock
        self.rows=[]

    async def send(self,peer,mask,tick):
        # Both masks come from P2's last complete guardian snapshot. The
        # latest WORLD read on each individual connection may differ.
        source=peer.last.get(b"WORLD",0)
        seq=peer.seq+1
        drained=False
        start=self.clock()
        try:
            await peer.send_extended(mask)
            drained=True
        finally:
            finish=self.clock()
            status="DRAIN" if drained else "FAILED" if peer.seq==seq else "UNSENT"
            self.rows.append((start,finish,peer.slot,seq,mask,tick,source,status))

    def save(self,folder):
        with (folder/"send.input.log").open("w",encoding="ascii") as output:
            print("GUARDIAN",1,folder.name,"Helic_30","INPUTX",file=output)
            for record in self.rows:
                print("SEND",*record,file=output)


class AuditError(ValueError):
    """Only these explanatory strings may appear in diagnostic summaries."""


def _check(ok,reason):
    if not ok:
        raise AuditError(reason)


def _rows(path):
    with path.open(encoding="ascii") as stream:
        for line in stream:
            if line.strip():
                yield line.split()


def _identity(folder):
    worlds=list(folder.glob("*.world.log"))
    traces=sorted(folder.glob("*.trace"))
    _check(len(worlds)==1 and traces,"Missing first visit or host world")
    paths=[worlds[0],traces[0],folder/"peers.json"]
    paths.extend(folder/(name+".input.log") for name in ("send","relay","native"))
    hashes={}
    for path in paths:
        _check(path.is_file() and path.stat().st_size,"Missing "+path.name)
        digest=sha256()
        with path.open("rb") as stream:
            for block in iter(lambda:stream.read(262144),b""):
                digest.update(block)
        hashes[path.name]=digest.hexdigest()
    return dict(capture=folder.name,first_trace=traces[0].name,world=worlds[0].name,sha256=hashes)


def _commands(folder):
    sent={}
    rows=_rows(folder/"send.input.log")
    _check(next(rows,None)==["GUARDIAN","1",folder.name,"Helic_30","INPUTX"],
           "Wrong send capture or command protocol")
    for r in rows:
        _check(len(r)==9 and r[0]=="SEND","Malformed send journal")
        start,finish,seat,seq,mask,tick,observed=map(int,r[1:-1])
        _check(seat in (1,2) and seq>0 and (seat,seq) not in sent and 0<start<=finish
               and 0<=mask<=65535 and r[-1] in ("DRAIN","FAILED","UNSENT"),"Invalid send")
        sent[seat,seq]=dict(send_ns=start,finish_ns=finish,source_tick=tick,peer_tick=observed,
                            requested=mask,status=r[-1])
    received={}
    commits={}
    history={1:[],2:[]}
    for r in _rows(folder/"relay.input.log"):
        _check(len(r)==9 and r[0] in ("RECV","COMMIT"),"Malformed relay journal")
        ns,seat,owner,seq,mask,tick,generation=map(int,r[1:-1])
        _check(seat in (1,2),"Unexpected relay seat")
        key=seat,owner,seq
        if r[0]=="RECV":
            command=sent.get((seat,seq))
            _check(command and command["requested"]==mask and command["status"]!="UNSENT"
                   and command["send_ns"]<=ns and generation==0 and key not in received,
                   "Unmatched relay receipt")
            received[key]=dict(**command,received_ns=ns,relay_tick=tick,accepted=r[-1])
        else:
            commit=dict(commit_ns=ns,committed=mask,reason=r[-1],seq=seq,owner=owner)
            if seq:
                _check(key in received and key not in commits and received[key]["received_ns"]<=ns
                       and (r[-1]!="OK" or received[key]["requested"]==mask),
                       "Unmatched relay commit")
                commits[key]=commit
            history[seat].append((ns,commit))
    for seat in (1,2):
        _check(history[seat],"No commits for a seat")
        history[seat].sort(key=lambda item:item[0])
    return sent,received,commits,history


def _polls(folder,limit):
    pending={}
    retried_in_frame=Counter()
    frames={}
    retried=Counter()
    for r in _rows(folder/"native.input.log"):
        if r[0]=="POLL":
            _check(len(r)==9,"Malformed native poll")
            ns,seat,seq,generation,mask,age=map(int,r[1:7])
            if seat in (1,2):
                pending[seat]=dict(poll_ns=ns,seq=seq,generation=generation,raw=mask,age=age,
                                   poll=r[7],error=int(r[8]))
                if r[8]=="13" and r[7] in ("OK","EXPIRED","RELEASE"):
                    retried_in_frame[str(seat)]+=1
        elif r[0]=="FRAME" and len(r)==3:
            ns,tick=map(int,r[1:])
            if tick>limit:
                break
            _check(tick not in frames and all(p["poll_ns"]<=ns for p in pending.values()),
                   "Ambiguous native frame")
            frames[tick]=pending
            retried.update(retried_in_frame)
            retried_in_frame.clear()
            pending={}
        else:
            raise AuditError("Malformed native frame")
    return frames,dict(retried)


def _eligible(folder,world,limit):
    peers=json.loads((folder/"peers.json").read_text())
    _check(len(peers)==2,"Missing peers")
    data={}
    for r in _rows(folder/world):
        if r[0] not in ("KEYS","OWNERS","LIFE","SCENE","WORLD"):
            continue
        t=int(r[1])
        if t<=limit:
            frame=data.setdefault(t,{})
            _check(r[0] not in frame,"Duplicate host input row")
            frame[r[0]]=r[2:6]
    for t,frame in sorted(data.items()):
        if (frame.get("SCENE")!=["0"] or frame.get("LIFE",[])[:1]!=["0"]
                or frame.get("OWNERS")!=["1","2","0","0"]
                or len(frame.get("WORLD",[]))!=4 or min(map(int,frame["WORLD"][:2]))<=0):
            continue
        sample=peers[0].get(str(t))
        if not sample or sample!=peers[1].get(str(t)):
            continue
        _check(sample[:2]==list(map(int,frame.get("KEYS",[])[:2])),"Peer controls disagree with host")
        yield t,sample[:2],list(map(int,frame["OWNERS"][:2]))


def _classify(seat,owner,held,poll,received,commits,history):
    result=dict(seat=seat,held=held)
    if poll is None:
        return "missing_poll",result
    result.update(poll)
    # A failed open or parse has no observed sequence. The last committed
    # command is useful context only, never evidence of a successful read.
    i=bisect_right(history[seat],(poll["poll_ns"]+1,))-1
    if i>=0:
        latest=history[seat][i][1]
        result["latest_commit"]=latest
    else:
        latest=None
    reason=poll["poll"]
    if poll["generation"] not in (0,owner):
        return "wrong_owner",result
    if reason in ("OPEN","IO","INVALID"):
        if latest and latest["owner"]==owner and latest["seq"]:
            result["last_published_command"]=received[seat,owner,latest["seq"]]
        return ("mailbox_"+reason.lower() if held==0 else "poll_mismatch"),result
    if reason=="RELEASE" and not held and latest and latest["seq"]==0 and latest["owner"]==owner:
        return "relay_"+latest["reason"].lower(),result
    key=seat,owner,poll["seq"]
    if key not in commits or commits[key]["committed"]!=poll["raw"]:
        return "unmatched_poll",result
    result.update(received[key])
    result["commit"]=commits[key]
    if poll["poll_ns"]<result["received_ns"]:
        return "clock_mismatch",result
    if reason=="EXPIRED" and not held and poll["age"]>=15:
        return "native_expired",result
    if reason!="OK" or held!=poll["raw"]:
        return "poll_mismatch",result
    if commits[key]["reason"]!="OK":
        return "relay_"+commits[key]["reason"].lower(),result
    return ("sender_zero" if held==0 else "matched"),result


def _analyse(folder,identity,limit):
    sent,received,commits,history=_commands(folder)
    polls,retried=_polls(folder,limit)
    eligible={t:(keys,owners) for t,keys,owners in _eligible(folder,identity["world"],limit)}
    _check(eligible and polls,"No eligible frames or native polls")
    counts=Counter()
    differences=Counter()
    events=[]
    observations=[]
    unequal=0
    sampled=set()
    for t,(keys,owners) in eligible.items():
        reasons=[]
        seats=[]
        for seat in (1,2):
            reason,detail=_classify(seat,owners[seat-1],keys[seat-1],
                                    polls.get(t,{}).get(seat),received,commits,history)
            reasons.append(reason)
            seats.append(dict(detail,classification=reason))
            if reason in ("matched","sender_zero"):
                sampled.add((seat,owners[seat-1],detail["seq"]))
            # A recovered sharing conflict or missing poll can occur even
            # when the final masks are identical, as at ticks 848 and 631.
            if detail.get("error")==13 or reason=="missing_poll":
                observations.append(dict(tick=t,**seats[-1]))
            counts[reason]+=1
        if keys[0]==keys[1]:
            continue
        unequal+=1
        before=eligible.get(t-1,(None,))[0]
        after=eligible.get(t+1,(None,))[0]
        isolated=bool(before and before==after and before[0]==before[1])
        issues=[reason for reason in reasons if reason not in ("matched","sender_zero")]
        if issues:
            category="+".join(issues)
        elif seats[0]["seq"]!=seats[1]["seq"]:
            # Each send pair receives the same sequence on fresh clients.
            # Distinct successful reads can straddle publication of a pair.
            category="different_sequences"
        else:
            category="different_requests"
        differences[category]+=1
        if isolated or issues:
            events.append(dict(tick=t,keys=keys,before=before,after=after,
                               isolated=isolated,category=category,seats=seats))
    # The controller can attempt one final pair after the host closes.
    # Count delivery to the local writer separately from relay receipt.
    statuses=Counter(r["status"] for r in sent.values())
    confirmed={key for key,record in sent.items() if record["status"]=="DRAIN"}
    confirmed.update((seat,seq) for seat,owner,seq in received)
    return dict(attempts=len(sent),sends=len(confirmed),drained=statuses["DRAIN"],
                unsent=statuses["UNSENT"],failed=statuses["FAILED"],
                accepted=len(received),committed=len(commits),sampled_sequences=len(sampled),
                eligible_frames=len(eligible),
                recovered_open_by_seat=retried,poll_observations=observations,
                asymmetric_frames=unequal,asymmetry=dict(differences),
                isolated_frames=sum(e["isolated"] for e in events),
                classifications=dict(counts),events=events)


def audit_report(folder,boundary,record=False):
    """Keep the original encounter verdict independent of input diagnostics."""
    manifest=folder/"input-audit.json"
    try:
        identity=_identity(folder)
        if not record:
            _check(manifest.is_file(),"No recorded audit identity")
            _check(json.loads(manifest.read_text())["identity"]==identity,"Capture identity mismatch")
        limit=(boundary or {}).get("tick",0xffffffff)
        report=_analyse(folder,identity,limit)
        if record:
            manifest.write_text(json.dumps(dict(identity=identity,**report),indent=2))
        events=report.pop("events")
        report["poll_observations"]=report["poll_observations"][:5]
        return dict(report,capture=folder.name,available=True,event_count=len(events),events=events[:5])
    except (OSError,ValueError,KeyError,IndexError,TypeError) as error:
        return dict(capture=folder.name,available=False,
                    reason=str(error) if isinstance(error,AuditError) else "Incomplete input audit")
