"""Extend the Bast_22 route using P2's ordinary controls and peer positions.

The pilot only steers. A hit, ownership and the award require separate
checks against the host recording.
"""
import math

if __package__:
    from . import grapple_live as g
    from .projectile_heading import facing
else:
    import grapple_live as g
    from projectile_heading import facing


LIMIT=1750
APPROACH_LIMIT=2800
PANELS=(22,23,19)
SIGHT={19:(40,72),22:(108,135),23:(75,98)}


def barrel(fields):
    """Return one active fixed #21 with DETAILS, never the outlet or a pool slot."""
    if len(fields)<4 or fields[3]!="0" or int(fields[2])!=len(fields)-4:
        return None
    actors=[entry.split(",") for entry in fields[4:] if entry.startswith("21,")]
    if len(actors)==1:
        actor=actors[0]
        if (len(actor)==10 and actor[1:3]==["tonneau_boum","BNT_TonneauFuse"]
                and int(actor[3])&5==4):
            return actor
    return None


def p2_carry(fields):
    """Only a complete WORLD with active fixed barrel 21 tagged for P2."""
    actor=barrel(fields)
    return actor is not None and actor[9]=="32"


class PanelTracker:
    """Observe P2's complete WORLD records. Never infer a hit from absence."""
    def __init__(self):
        self.tick=None
        self.active=None
        self.samples={}

    def update(self,tick,fields):
        # P2 may be several frames ahead of the slowest socket. Pair the
        # barrel and panels to the actual position tick, not to that head.
        if len(self.samples)>=32:
            del self.samples[next(iter(self.samples))]
        self.samples[tick]=(None,None)
        self.tick,self.active=tick,None
        if len(fields)<4 or fields[3]!="0" or int(fields[2])!=len(fields)-4:
            return
        status={}
        for entry in fields[4:]:
            actor=entry.split(",")
            uid=int(actor[0])
            if uid not in PANELS:
                continue
            if (uid in status or len(actor)<9 or
                actor[1:3]!=["sparadrap_metal","STN_sparadrap_m"]):
                return
            flags=int(actor[3])
            if (flags&5)!=4 and (flags&7)!=3:
                return
            status[uid]=(flags&5)==4
        if len(status)==3:
            self.active=tuple(uid for uid in PANELS if status[uid])
            self.samples[tick]=(self.active,barrel(fields))

    def at(self,tick):
        return self.samples.get(tick,(None,None))

    def recent(self,tick):
        if self.tick is not None and 0<=tick-self.tick<=5:
            return self.active
        return None


class Steering:
    def __init__(self,phase,mask):
        self.phase=phase
        self.mask=mask
        self.since=None
        self.reason=None
        self.last_x=None

    def change(self,t,phase,mask):
        self.phase,self.mask,self.since=phase,mask,t
        return mask

    def stop(self,reason):
        self.reason=reason
        return 0

    def carry_lane(self,x,y):
        # 4 curved west in 85gh_pr1 but held 86 degrees (slightly east)
        # in rtiy1fm3. Correct persistent east drift with 6, not more 4.
        previous,self.last_x=self.last_x,x
        if self.mask==6:
            if x<=182.25:
                self.mask=4
        elif y>=-60 and x>=184.6 and (previous is None or x>=previous):
            self.mask=6
        elif x<180.25:
            self.mask=5
        elif x>183.45:
            self.mask=4
        return self.mask


class Approach(Steering):
    """Follow the upper bridge, drop east of the lip and reach the first barrel."""
    def __init__(self,route):
        super().__init__("bridge",1)
        # Use FIRST_PANEL's short final pivot, settle and throw only after
        # reaching the launch platform. Carry distance varies with heading.
        tail=route[-4:-1]
        g.check([m for _,m,*_ in tail]==[4,0,32],"Missing first throw recipe")
        self.pivot_ticks,self.settle_ticks,self.throw_ticks=(n for n,*_ in tail)
        self.held=None
        self.hang_since=None

    def update(self,t,fields):
        # Peer.receive has validated the wire fields. Detail 32 is P2
        # carrying the fixed barrel, not proximity to generator 20.
        if self.phase not in ("pickup","carry","lineup","pivot","settle","throw"):
            return
        self.held=t if p2_carry(fields) else None

    def command(self,t,xyz):
        if self.reason:
            return 0
        x,y,z=xyz
        if not all(math.isfinite(v) for v in xyz) or z < -50:
            return self.stop("Invalid first approach or lost footing")
        if self.since is None:
            self.since=t
        age=t-self.since
        if age>450 and self.phase!="carry":
            return self.stop(f"First approach stalled at {self.phase}")
        if self.phase=="bridge":
            # The entrance script relocates P2 before the eastward run.
            if x>=146.35:
                return self.change(t,"bend",9)
            return 1
        if self.phase=="bend":
            # 85gh_pr1 turned at (153.32,-92.83). By (153.56,-93.17)
            # the same input in 7m0lyz4y took the east side of the ramp.
            if x>=153.1 or y<=-92.55:
                return self.change(t,"ramp",8)
            return 9
        if self.phase=="ramp":
            if y<-124 or age>275:
                return self.stop("Missed the upper ramp corner")
            if y<=-122.7 and abs(x-147.5)<.5 and -28.3<z<-27.5:
                return self.change(t,"corner",0)
            # Mask 8 normally curves west. If it stays due south, steer
            # southwest early enough to rejoin the path before the wall.
            if y<-100:
                center=147.5+.29*(y+122.8)
                # Narrow the tolerance over the last four units.
                width=max(.3,min(1.,.2*(y+123.5)))
                if x>center+width:
                    self.mask=10
                elif x<center-width:
                    self.mask=9
                elif abs(x-center)<.15:
                    self.mask=8
            return self.mask
        if self.phase=="corner":
            if age<110:
                return 0
            return self.change(t,"lip",5)
        if self.phase=="lip":
            # u3sliqkl was already falling at (158.908,-115.629,-28.606),
            # but a next-tick turn there caught the ledge. Wait for the
            # clearance seen before even the earliest successful 5 -> 4.
            if age>165 or x>161:
                return self.stop("Missed the descent lip")
            if x>=158.98 and y>=-115.60 and z<=-28.60:
                return self.change(t,"fall",4)
            return 5
        if self.phase=="detach":
            # 4ov8hmji dropped on east input, but holding it all the way
            # down overshot the tunnel. Return north as the drop develops.
            if age>24 or x>160 or abs(y+115.6)>1:
                return self.stop("Missed the ledge release")
            if z<=-30.4 or x>=159.1:
                return self.change(t,"drop",4)
            return 1
        if self.phase in ("fall","drop"):
            if age>120 or y>-109:
                return self.stop("Missed the lower tunnel landing")
            if -47.2<z<-46.8 and 157<x<161 and y>=-111.75:
                return self.change(t,"land",0)
            # Both hangs stayed fixed here through the 38-tick grab clip.
            # Try one release only, never on a brief airborne pause.
            if self.phase=="fall" and math.dist(xyz,(158.778,-115.58,-29.712))<.08:
                if self.hang_since is None:
                    self.hang_since=t
                elif t-self.hang_since>=40:
                    return self.change(t,"detach",1)
            else:
                self.hang_since=None
            return 4
        if z>-46.5:
            return self.stop("Left the lower level")
        if self.phase=="land":
            return 0 if age<25 else self.change(t,"tunnel",6)
        if self.phase=="tunnel":
            return 6 if y<-106.95 else self.change(t,"north",4)
        if self.phase=="north":
            return 4 if y<-96.45 else self.change(t,"east",1)
        if self.phase=="east":
            return 1 if x<181.55 else self.change(t,"generator",4)
        if self.phase=="generator":
            return 4 if y<-73.2 else self.change(t,"contact",5)
        if self.phase=="contact":
            # The first barrel rests south of the replacement pickup.
            if age>50 or y>-69:
                return self.stop("Missed the first barrel")
            # A head-on approach stops against the south face (y=-71.79).
            # Release the stick there to let the native take begin. The
            # pickup phase still requires a current P2 hold before moving.
            south = age >= 27 and abs(x-185.638) <= .25 and -71.85 <= y < -70.65
            if (y>=-70.65 or south) and math.hypot(x-185.638,y+70.295)<=1.65:
                return self.change(t,"pickup",0)
            return 5
        if self.phase=="pickup":
            if age<110:
                return 0
            self.change(t,"carry",4)
            age=0
        if self.held is None or abs(t-self.held)>5:
            return self.stop("Missing P2 carry of barrel 21")
        if self.phase=="carry":
            if not (177<x<187.5 and -72<y<-15) or age>1000:
                return self.stop("Missed the first carry lane")
            if y<-25:
                return self.carry_lane(x,y)
            # Reach the west side before the last northeast approach.
            # 85gh_pr1 started that turn at (179.54,-17.24).
            if y>=-17.4 and x<=180.2:
                return self.change(t,"lineup",5)
            limit=180.05+max(0.,-17.4-y)*.5
            if x>limit or (self.mask==6 and x>limit-.45):
                self.mask=6
            elif x<179.6 or (self.mask==5 and x<180.05):
                self.mask=5
            else:
                self.mask=4
            return self.mask
        if self.phase=="lineup":
            if x>=181.25 or y>=-14.15:
                return self.change(t,"pivot",4)
            return 5
        if self.phase=="pivot":
            if age<self.pivot_ticks:
                return 4
            return self.change(t,"settle",0)
        if self.phase=="throw":
            if age<self.throw_ticks:
                return 32
            self.phase="released"
            return self.stop("Completed the first throw input")
        if age<self.settle_ticks:
            return 0
        if not (180<x<183 and -16<y<-11):
            return self.stop("First throw out of range")
        return self.change(t,"throw",32)


class Pilot(Steering):
    """Keep the player between the edges of the lower walkway."""
    def __init__(self,target=22):
        super().__init__("return",8)
        g.check(target in PANELS,"Expected a machine panel")
        self.planned=target
        self.target=target
        self.pickup_point=(186.087,-63.474)
        self.remaining=None

    def follow(self,frame,tracker):
        """Drive only from paired P2 observations. A key edge is not a hit."""
        t,xyz=frame.tick,frame.xyz[1]
        active,actor=tracker.at(t)
        expected=2 if self.planned==22 else 1
        if self.phase=="return" and active is not None and len(active)==expected:
            # Report the actual remaining target even if pickup fails.
            self.target=self.planned if self.planned in active else active[0]
        if self.phase=="return" and xyz[1]<-50:
            if actor is None or actor[9]!="128":
                return self.stop("Missing free replacement barrel 21")
            point=tuple(map(float,actor[6:9]))
            if not (math.dist(point,(186.087,-63.474,-47.456))<1):
                return self.stop("Replacement barrel 21 outside pickup area")
            self.pickup_point=point[:2]
        if self.phase=="pickup" and t-self.since>=112:
            # By contact the previous throw's destruction animation is
            # over. Never substitute a planned target for a missing row.
            if active is None or len(active)!=expected:
                return self.stop("Missing expected panel retirement on P2's snapshot")
            self.remaining=active
        if self.remaining is not None:
            if actor is None or actor[9]!="32":
                return self.stop("Missing P2 carry of replacement barrel 21")
            if active!=self.remaining:
                return self.stop("Changed panel set during resupply")
        heading=facing(frame.yaw[1]) if frame.yaw[1] else None
        return self.command(t,xyz,active,heading)

    def command(self,t,xyz,active=None,heading=None):
        x,y,z=xyz
        if self.reason:
            return 0
        if self.since is None:
            self.since=t
            if not (177<x<187 and -18<y<-10):
                return self.stop("First approach out of range")
        if not all(math.isfinite(v) for v in xyz) or z < -50:
            return self.stop("Left the lower walkway")
        age=t-self.since
        if self.phase=="return":
            # The replacement barrel rolls west of generator 20. Approach
            # the observed rest point (186.09, -63.47) from the north.
            # The solid barrel can block further movement before y=-61.9.
            # Let go in contact range so standing AI can accept the pickup.
            bx,by=self.pickup_point
            dx,dy=bx-x,y-by
            if math.hypot(dx,dy)<=1.95:
                return self.change(t,"pickup",0)
            if dy<-.53:
                return self.stop("Passed the generator")
            # On the straight-heading branch 8 drifts west. In tmbp_uxi
            # the last return was already at x=177.51 by y=-56. Start 9
            # earlier for a wide intercept; hold it through turn inertia.
            lead=min(4.,max(0.,dx-7)*2.5)
            if dy<7.47+lead or self.mask==9:
                self.mask=9 if dx>(.75 if self.mask==9 else 1.84) else 8
                return self.mask
            # At the northern end 8 is southeast, 10 almost due south.
            # Leave room to complete each turn before hitting either edge.
            center=182.15+max(0.,-y-40)*.115
            if x>center+1:
                self.mask=10
            elif x<center-1:
                self.mask=8
            return self.mask
        if self.phase=="pickup":
            if age<112:
                return 0
            # A different first target can win the native sight test
            # (rescue-q84ck7r8). Wait until the dispenser to sample the
            # panels, after the last hit's delayed disappearance.
            if active is not None:
                if not active:
                    return self.stop("No active panel left on P2's snapshot")
                if self.target not in active:
                    self.target=active[0]
            return self.change(t,"carry",4)
        if self.phase=="carry":
            if not (177<x<187.5 and -66<y<-15) or age>1000:
                return self.stop("Missed the replacement carry lane")
            if y>=-41 and age<185:
                return self.stop("Unexpected running speed after pickup")
            if self.target in (19,23) and -22<=y<-17.5:
                # Straight 4 can stay east of the platform all the way.
                # Give the final approach room to turn northeast.
                if x>182.5 or (self.mask==6 and x>180.85):
                    self.mask=6
                    return 6
            if y>=-17.5:
                if self.target in (19,23):
                    return self.change(t,"west",6 if self.mask==6 else 4)
                return self.change(t,"align",5)
            return self.carry_lane(x,y)
        if self.phase=="west":
            # Start on the western half of the same platform. The final
            # northeast approach leaves panel 19 in the barrel's sight.
            if x<=180.85 or y>=-13.9:
                return self.change(t,"east",5)
            if age>=18 and heading is not None and heading<100:
                self.mask=6
            return self.mask
        if self.phase=="east":
            if self.target==23:
                if age>=14 and (x>=181.35 or y>=-14.15):
                    return self.change(t,"front",4)
                return 5
            if age>=14 and (x>=183.7 or y>=-12.5):
                return self.change(t,"settle",0)
            return 5
        if self.phase=="front":
            # Command duration can differ from accepted duration. Wait
            # for the observed turn toward #23 (81 degrees in 85gh_pr1).
            if (heading is not None and heading>=75) or age>=(7 if heading is None else 18):
                return self.change(t,"settle",0)
            return 4
        if self.phase=="align":
            if x>=182.75 or y>=-13.75:
                return self.change(t,"aim",4)
            return 5
        if self.phase=="aim":
            # With 4 the successful #22 throws curved to 123 degrees,
            # but tmbp_uxi held 85.7 and struck #23 instead. Keep that
            # shot if #23 is still live. Otherwise turn with 6 toward
            # the remaining #22 (observed 118.8 after six ticks).
            if y>=-12.65 and heading is not None and heading<SIGHT[22][0]:
                low,high=SIGHT[23]
                if not (self.remaining and 23 in self.remaining and low<=heading<=high):
                    return self.change(t,"northwest",6)
                if y>=-11.75:
                    self.target=23
            if y>=-11.75:
                return self.change(t,"settle",0)
            return 4
        if self.phase=="northwest":
            if (heading is not None and heading>=118) or age>=14 or y>=-11.4:
                return self.change(t,"settle",0)
            return 6
        if self.phase=="settle":
            if age<45:
                return 0
            if self.remaining is not None:
                low,high=SIGHT[self.target]
                if not (179<x<186 and -16<y<-9 and heading is not None and low<=heading<=high):
                    return self.stop(f"Out of position or facing for panel {self.target}")
            return self.change(t,"throw",32)
        if self.phase=="throw" and age>=8:
            self.phase="released"
            return self.stop("Completed the second throw input" if self.planned==22
                             else "Completed the third throw input")
        return self.mask


class Resupply(g.Grapple):
    targets=(22,)
    final_rest=150

    async def play(self,address,report):
        route=report.get("route")
        # Let Ability join and check the four sockets during the forced
        # entrance. Start steering before control opens around tick 207.
        setup=dict(report,route=[(1,0,0,0)],trials=[]) if route else report
        await super().play(address,setup)
        report["extra_route"]=[]
        if route:
            # Ability joins with legacy WORLD rows. Opt P2 into the carrier
            # field before steering, including on Ly's recording client.
            writer=self.peers[1].client.writer
            writer.write(b"DETAILS\n")
            await writer.drain()
            approach=Approach(route)
            self.peers[1].on_world=approach.update
            finished=await self._drive(report,approach,APPROACH_LIMIT)
            self.peers[1].on_world=None
            report["route"]=[(n,m,0,0) for n,m in report["extra_route"]]
            report["extra_route"]=[]
            if not finished:
                return
        self.tracker=PanelTracker()
        self.peers[1].on_world=self.tracker.update
        for target in self.targets:
            if not await self.leg(report,target):
                break

    async def leg(self,report,target):
        return await self._drive(report,Pilot(target),LIMIT,target)

    async def _drive(self,report,pilot,limit,target=None):
        start=cursor=min(self.ticks())
        begin=cursor+1
        previous=0

        def segment(end):
            if end>=begin:
                report["extra_route"].append((end-begin+1,previous))
                report["trials"].append(dict(start=begin,end=end,masks=[previous,0,0]))

        while cursor-start<limit:
            await self.wait(lambda: min(self.ticks())>cursor,"Resupply stalled",5)
            cursor=min(self.ticks())
            sample=self.peers[1].frames.get(cursor)
            g.check(sample is not None,f"Missing P2 position at {cursor}")
            xyz=sample.xyz[1]
            if target is None:
                mask=pilot.command(cursor,xyz)
            else:
                phase=pilot.phase
                mask=pilot.follow(sample,self.tracker)
                if phase=="pickup" and pilot.phase=="carry":
                    print("Resupply",cursor,"active panels",pilot.remaining,"aiming at",pilot.target,flush=True)
            if mask!=previous:
                segment(cursor)
                previous,begin=mask,cursor+1
                self.inputs=(0,mask,0,0)
                # The inherited heartbeat keeps the key held between
                # changes. Send each edge immediately to limit overshoot.
                await self.peers[1].client.send_extended(mask)
                print("Resupply",cursor,pilot.phase,mask,tuple(round(x,2) for x in xyz),flush=True)
            if pilot.reason:
                break
        segment(cursor)
        report["resupply"]=pilot.reason or "Reached the resupply time limit"
        print("Resupply",report["resupply"],flush=True)
        if target is None:
            report["approach"]=dict(start=start,end=cursor,phase=pilot.phase,reason=report["resupply"])
        else:
            report.setdefault("returns",[]).append(dict(target=pilot.target,planned=target,start=start,end=cursor,
                                                         reason=report["resupply"]))
        finished=pilot.phase=="released"
        count=self.final_rest if finished and target==self.targets[-1] else 150
        rest=await self.hold((0,0,0,0),count,10+count/30)
        for t in range(start,rest[-1].tick+1):
            frames=[p.frames.get(t) for p in self.peers]
            g.check(None not in frames and len(set(frames))==1,f"Peer mismatch at {t}")
        if finished and target!=self.targets[-1]:
            begin,previous=cursor+1,0
            segment(rest[-1].tick)
        return finished


class AllPanels(Resupply):
    targets=(22,19)
    final_rest=1200

    def __init__(self,host,peers,*,rest=None):
        super().__init__(host,peers)
        if rest is not None:
            self.final_rest=rest
