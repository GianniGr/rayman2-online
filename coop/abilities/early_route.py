"""Four-peer opening traversal probe. Run from the kit root.

python -B -m abilities.early_route --review buildlogs/evidence/story-xo3gm29t
python -B -m abilities.early_route --record
python -B -m abilities.early_route --record --entry-from buildlogs/evidence/traversal-NEW --p2-rescue
python -B -m abilities.early_route --record --resume-from buildlogs/evidence/five-lum-l00j6zx2 --five-lums
python -B -m abilities.early_route --verify buildlogs/evidence/traversal-NEW

Only --record starts a private native story host. The route is an input
experiment. An approach, an opened grille and a saved exit are distinct.
"""
import argparse
import asyncio
from contextlib import nullcontext
import json
import math
from pathlib import Path
import shutil
import struct
import tempfile
from unittest.mock import patch

from abilities.jail_route import observe
from net import host
from net.progress import Progress, valid_entry
from qa.controls_live import Client, ROOT, check
from qa.grapple_script import read_level
from qa.story_live import Party, StoryPeer

UP, DOWN, LEFT, RIGHT, JUMP, FIRE = 1, 2, 4, 8, 16, 32
COMPASS = (UP, UP|LEFT, LEFT, DOWN|LEFT, DOWN, DOWN|RIGHT, RIGHT, UP|RIGHT)
GRILLE = (710.86, 139.61, 456.99)
PIPE_END = (393.22, 321.30, 275.93)
FIRST_CAGE = (-22.28, 291.48, -5.57)
CAGE_LUM = (-22.40, 291.52, -6.74)
CAGE_GRILLE = (-23.50, 291.35, -10.82)
SECOND_CAGE = (32.60, 106.09, 33.87)
CHECKPOINT = (21.39, 146.53, 22.00)
LUM_BIT = 1 << ((1399-1)%32)
GATE_BIT = 1 << ((1174-1)%32)
LEARN_LUM_KEYS = {22:1397,23:1396,24:1398,47:1400,81:1399}
FIVE_LUM_REVISION = 23
# The fourth basic Lum (22) lies directly on the existing shaft climb.
# Other detours stop only on a shared ownership receipt or a bounded retry.
LUM_DETOURS = {
    "bridge_turn": (23,1396,(-104.64,281.33,-12.83),360),
    "upstream": (24,1398,(-110.06,254.67,-7.37),340),
    "south_shelf": (47,1400,(-47.44,211.84,-4.38),480),
}


def around_camera(pos, target, pivot):
    """Diagnostic for builds deriving remote forward from P1's camera.

    Walk around the camera's XY projection instead of aiming DOWN at it.
    No camera or character state is changed. Normal P2 trials never use it.
    """
    x,y=pos[0]-pivot[0],pos[1]-pivot[1]
    if x>=0 and math.hypot(x,y)<8:
        # Enter the north side of the bank with a little clearance. The
        # tangent alone can take us around a nearby camera without spinning.
        return DOWN|LEFT if x>4 and y<1.5 else LEFT
    tx,ty=target[0]-pos[0],target[1]-pos[1]
    angle=math.atan2(x*ty-y*tx,x*tx+y*ty)
    return COMPASS[round(angle/(math.pi/4))%8]


def landmarks():
    """Validate the local Learn_10 layout without writing any level data."""
    from qa.first_cage import cage_readers
    from qa.grapple_script import matches
    location=json.loads((ROOT/"patched/local.json").read_text(encoding="utf-8-sig"))
    key="Learn_10/Learn_10.sna"
    data=read_level(Path(location["gog"]).parent/"Data/World/Levels",key,
                    {key:"be385731b944918920719a1cf2df43db1e62904419e321408cedd057a7ea6b16"})
    # StandardGame personal identity and initial matrix position.
    points={}
    for actor,standard,matrix,name in (
            (49,0x8aa9,0xb2214,"SUN_THX_Intro_Learn10"),
            (79,0x12c51,0xc7168,"JCP_SDZ_MurfyAOJ_I1"),
            (78,0x129f1,0xc70c0,"JCP_ARG_CageLums_I2"),
            (77,0x12039,0xc7018,"JCP_SUN_Grille_Cage_I1"),
            (81,0x13061,0xc72e0,"JCP_Alw_Lums_Model_I1"),
            (59,0xf0d9,0xc232c,"JCP_SDZ_SteleAOJ_I1"),
            (60,0xf37d,0xc23e8,"JCP_SDZ_SteleAOJ_I2"),
            (62,0xf74d,0xc2560,"JCP_SDZ_SteleAOJ_I5"),
            (63,0xf935,0xc261c,"DS1_SDZ_MurfyAOJ_I1"),
            (84,0x14389,0xc8ccc,"JCP_STN_kipik_I4"),
            (61,0xf565,0xc24a4,"JCP_SDZ_SteleAOJ_I4"),
            (65,0x1068d,0xc4eec,"JCP_CHR_CheckP_I1"),
            (64,0xfb1d,0xc4d80,"JCP_ARG_CageLums_I1"),
            (83,0x13d25,0xc7834,"DS1_PastilleVersLaMapMonde")):
        check(struct.unpack_from("<I",data,standard+8)[0]==actor-1 and
              data.startswith(name.encode("ascii")+b"\0",standard+80),"Unexpected Learn_10 actor")
        points[actor]=tuple(round(v,2) for v in struct.unpack_from("<fff",data,matrix))
        print("Learn_10",actor,name,points[actor])
    check(points[78]==FIRST_CAGE and points[81]==CAGE_LUM,"First cage target changed")
    check(points[77]==CAGE_GRILLE and points[65]==CHECKPOINT and points[64]==SECOND_CAGE,
          "Unexpected downstream landmarks")
    word,pointer=cage_readers(data)
    for actor,standard,key,radius in (
            (22,0x4605,1397,4.),(23,0x4829,1396,2.),(24,0x4a21,1398,2.),(47,0x8605,1400,4.)):
        check(struct.unpack_from("<3I",data,standard)==(9,19,actor-1) and
              word(standard+20)==3 and word(standard+36)&0x1000,"Unexpected fixed Lum")
        so=pointer(standard+12)
        pos=tuple(round(q,2) for q in struct.unpack_from("<fff",data,pointer(so+36)+4))
        mind=pointer(pointer(pointer(so+4)+12))
        mem=pointer(pointer(mind+12)+4)
        subtype,reach,_,identifier=struct.unpack_from("<IfII",data,mem)
        check((subtype,reach,identifier)==(1,radius,key),"Unexpected yellow Lum data")
        table=pointer(pointer(pointer(mind)))
        init,contact=pointer(pointer(table)),pointer(pointer(table+12))
        matches(data,init,(4,174),(12,13),(12,1))
        matches(data,init+29*8,(3,248),(2,12),(23,0x1b5ad8),(11,42),(11,3))
        matches(data,contact,(0,0),(1,6),(2,24),(0,12),(3,10),(0,11),(11,1))
        matches(data,contact+59*8,(4,351),(2,12),(23,0x1b5ad8),(11,42),(11,3),(12,1))
        fields=pointer(pointer(pointer(pointer(mind+12)))+4)
        check(struct.unpack_from("<4I",data,fields+6*16)==(16,5,0,4),"Changed idle timer type")
        matches(data,contact+232*8,(0,0),(1,48),(11,6),(12,7000))
        matches(data,contact+239*8,(2,11),(11,6),(2,0),(3,60),(3,20),(12,3000),(12,5000))
        if actor!=22:
            check(any(row[:3]==(actor,key,pos) for row in LUM_DETOURS.values()),
                  "Fixed Lum route has drifted")
        print("Learn_10",actor,"yellow Lum",pos,"key",key,"radius",reach)


def review(folder):
    """Measure the observed heading before choosing a first shot window."""
    data = json.loads((folder/"opening.json").read_text())
    move, = (m for m in data["moves"] if m["seat"] == 1 and m["mask"] == UP)
    a,b = move["start"],move["end"]
    dx,dy = b[0]-a[0],b[1]-a[1]
    distance = math.hypot(dx,dy)
    check(distance > .05 and dy > 0, "No measured forward approach")
    miss = abs((GRILLE[0]-a[0])*dy-(GRILLE[1]-a[1])*dx)/distance
    observe(folder)
    return dict(observed_xy=round(distance,3), straight_line_miss_xy=round(miss,3),
                last_tick=data["shared_ticks"], saved=data["saved_level"])


class SecondRoute:
    """Experimental input exploration after the verified first Lum.

    The stele, checkpoint and guide coordinates are navigation references.
    Passing a waypoint is never taken as evidence of its script running.
    """
    path=(
        ("grille",CAGE_GRILLE,2.4),
        ("lower_stele",(-58.15,292.06,-26.51),8),
        ("river_bend",(-105.02,280.51,-15.05),12),
        ("river_end",(-88.76,216.07,-7.25),12),
        ("far_bank",(-47.40,211.80,-4.40),12),
        ("last_guide",(27.17,190.54,-8.69),9),
        ("checkpoint",CHECKPOINT,8),
        ("second_cage",SECOND_CAGE,10.5))

    # The direct line between steles runs underneath a bridge and into a
    # waterfall. Approach the low bank first, jump onto the bridge, then
    # follow the upper path. Coordinates come from the PC terrain faces.
    ledges=path[:2]+(
        ("river_landing",(-89.5,284.3,-24.14),1.6),
        ("low_bank",(-89.3,278.7,-20.47),1.6),
        ("bridge",(-96.9,283.9,-16.39),1.7),
        ("bridge_turn",(-101.5,277.0,-16.3),2.7),
        ("upper_bank",(-107.5,268.5,-12.43),2.1),
        ("waterfall",(-110.2,259.4,-8.75),2.1),
        ("upstream",(-107.4,247.0,-8.7),3.7)
    )+path[3:]

    # The east end of the water channel is a blind wall. The tunnel
    # starts on the south side, across from the high north shelf.
    tunnel=ledges[:10]+(
        ("north_shelf",(-90.5,222.8,-1.0),2.6),
        ("north_rim",(-77.5,220.8,-.7),1.5),
        ("takeoff",(-70.6,221.9,-.85),1.15),
        ("south_shelf",(-66.2,205.6,-.15),2.5),
        ("tunnel",(-65.3,198,-.15),1.9),
        ("south_turn",(-65,181,0),2.3),
        ("east_turn",(-48,179.6,0),2.4),
        ("exit_turn",(-36.4,184,0),2.4),
        ("slope",(-35,195,-2.8),2.7),
        ("slope_exit",(-19,197,-3),2.5),
    )+path[5:]
    runup=tunnel[:12]+(
        ("takeoff",(-70.4,225.4,-.9),1.1),
    )+tunnel[13:]
    shaft=runup[:-3]+(
        ("last_guide",(27.17,190.54,-8.69),2.3),
        ("shaft_mouth",(21.45,156.5,-8.1),1.3),
        ("wall_jump",(21.45,152,-8.1),1.1),
    )+path[-2:]
    hover_press,hover_release=37,155

    def __init__(self,climb=False):
        if climb:
            self.path=self.ledges
        self.climb=climb
        self.heading=None
        self.progress=None
        self.settled=self.climb_age=0
        self.arrived=False
        self.index=self.age=self.still=self.air=self.after=0
        self.gate=self.crossed=False
        self.last=self.sample=self.attack=None
        self.course=UP
        self.glide_start=None
        self.shelf_axis=self.shelf_retry=False
        self.lip_sample=None
        self.lip_age=self.marker_rest=0
        self.marker_return=False
        self.entry_heading=self.entry_key=self.entry_pos=None
        self.entry_streak=0
        self.detoured=set()

    def return_to_shelf(self):
        self.index=next(i for i,row in enumerate(self.path) if row[0]=="north_shelf")
        self.age=self.air=self.settled=0
        self.progress=None

    def cage_alignment(self,pos):
        # Both the restored and continuous pilots can stop at X=30.5.
        # Only the first airborne shot connects there. Use the fixed P2
        # axis between attempts to step across, then face the cage again.
        if self.attack is not None and pos[2]<26:
            elapsed=self.age-self.attack
            if 288<=elapsed<298 and pos[0]<30.98:
                return LEFT
            if 298<=elapsed<303 and pos[1]>109:
                return UP
        return 0

    def steer_lip(self,pos,target):
        # Keep the direction that worked at the mouth, then learn the new
        # camera basis from short, separate stretches of actual travel.
        self.lip_age+=1
        if self.lip_age%10==5:
            self.lip_sample=pos
        if self.lip_age%10==0 and self.lip_sample is not None:
            dx,dy=pos[0]-self.lip_sample[0],pos[1]-self.lip_sample[1]
            tx,ty=target[0]-pos[0],target[1]-pos[1]
            if math.hypot(dx,dy)>.22:
                delta=math.atan2(dx*ty-dy*tx,dx*tx+dy*ty)
                self.course=COMPASS[(COMPASS.index(self.course)+round(delta/(math.pi/4)))%8]
        return self.course

    def tunnel_step(self,pos,target,planar,distance,name):
        if name=="south_shelf":
            # Tap jump, release it and press again near the apex to hover.
            angle=math.atan2(target[1]-pos[1],target[0]-pos[0])
            self.course=COMPASS[round((angle-self.heading)/(math.pi/4))%8]
            if self.path is self.runup or self.path is self.shaft:
                # Turn on the shelf first. Save the hover press until the
                # jump has gained its full height and forward travel.
                if self.glide_start is None:
                    if pos[1]>222 and self.age<45:
                        return self.course
                    self.glide_start=self.age
                age=self.age-self.glide_start
                if age>=self.hover_release:
                    return self.climb_step(pos,target,planar,distance)
                return (self.course if planar>.65 else 0)|(JUMP if age<30 or age>=self.hover_press else 0)
            if self.age==1 or (self.age>110 and self.age%90==1):
                self.glide_start=self.age
            age=self.age-self.glide_start
            return (self.course if planar>.65 else 0)|(JUMP if age<17 or 24<=age<108 else 0)
        return self.climb_step(pos,target,planar,distance)

    def climb_step(self,pos,target,planar,distance):
        # Measure the camera-relative basis on unobstructed runs. Ignore
        # sliding along walls, which reverses the steering error at the lip.
        if self.progress is None or distance<self.progress[0]-.35:
            self.progress=distance,self.age
        stalled=self.age-self.progress[1]>=32
        if self.heading is not None and planar>.1:
            angle=math.atan2(target[1]-pos[1],target[0]-pos[0])
            self.course=COMPASS[round((angle-self.heading)/(math.pi/4))%8]
        if not self.air and (stalled or (planar<7.7 and target[2]-pos[2]>2.5)):
            self.air=70
            self.progress=distance,self.age
        jump=JUMP if self.air>53 else 0
        self.air=max(0,self.air-1)
        return (self.course if planar>.8 else 0)|jump

    def step(self,pilot,pos,reward,lum):
        name=self.path[self.index][0]
        if pilot.revision>=19 and name in LUM_DETOURS and reward[1]&128 and lum[1]&LUM_BIT:
            actor,key,target,limit=LUM_DETOURS[name]
            if actor not in self.detoured and not lum[1] & (1<<((key-1)%32)):
                self.age+=1
                self.last=pos
                distance=math.dist(pos,target)
                label=f"lum{actor}"
                pilot.best[label]=min(distance,pilot.best.get(label,math.inf))
                if self.age<limit:
                    return self.climb_step(pos,target,math.dist(pos[:2],target[:2]),distance)
            if actor not in self.detoured:
                # The waterfall pool below the south shelf cannot be climbed
                # directly. Return to the high bank and make the usual jump.
                if actor==47 and "lum47" in pilot.best:
                    self.index-=2
                self.detoured.add(actor)
                self.age=self.air=0
                self.progress=None
        self.age+=1
        if not (reward[1]&128 and lum[1]&LUM_BIT):
            pilot.stop="lost previous rescue ownership"
            return 0
        if reward[1]&256:
            self.after+=1
            if self.after>=220:
                pilot.stop="second cage observation complete"
            return 0
        self.gate=self.gate or bool(lum[2]&GATE_BIT)
        name,target,radius=self.path[self.index]
        # The guide can fly all the way from the host camera to the guest.
        limit=3600 if pilot.revision>=11 and name=="last_guide" else 1500
        if self.age>limit:
            pilot.stop="approach limit at "+name
            return 0
        distance=math.dist(pos,target)
        pilot.best[name]=min(distance,pilot.best.get(name,math.inf))
        tx,ty=target[0]-pos[0],target[1]-pos[1]
        planar=math.hypot(tx,ty)
        if not self.index:
            # The opening animation may move the player below the platform
            # before the grille writes its completion bit.
            self.crossed=self.crossed or (planar<radius and pos[2]<target[2]-2)
            reached=self.gate and self.crossed
        else:
            reached=distance<radius
        # A native ledge grab can end on the narrow near shelf instead
        # of the central channel. Jump from there only after the mantle
        # has settled, otherwise the next press is consumed mid-climb.
        shelf=(self.climb and pilot.revision>=5 and self.index==2 and
               -86.5<pos[0]<-85.1 and 279<pos[1]<283 and -23.7<pos[2]<-23.1)
        if self.climb and self.index==2 and (pos[0]<-87.5 or shelf):
            self.arrived=True
        climbing=self.climb and self.arrived and 2<=self.index<=8
        if self.climb and self.index==2 and not self.arrived:
            # Preserve the measured approach and double takeoff at the
            # first step out of the lower channel.
            target=SecondRoute.path[2][1]
            tx,ty=target[0]-pos[0],target[1]-pos[1]
            planar=math.hypot(tx,ty)
            reached=False
            # At the lower wall currents can keep moving the hero sideways
            # without a single still frame. Retry from a measured heading.
            if pilot.revision>=10 and self.heading is not None and pos[0]<-83.5:
                lip=(-90.,282.,-24.1)
                self.last=pos
                return self.climb_step(pos,lip,math.dist(pos[:2],lip[:2]),math.dist(pos,lip))
        if climbing:
            self.climb_age+=1
            if self.climb_age>2200:
                pilot.stop="river climb observation limit"
                return 0
            # A jump apex above the ledge is not a landing. Wait for
            # stable feet before committing to the next takeoff.
            level=self.last and abs(pos[2]-self.last[2])<.04
            landed=shelf or (reached and abs(pos[2]-target[2])<.65)
            self.settled=self.settled+1 if level and landed else 0
            reached=self.settled>=(8 if shelf else 3)
            if shelf and not reached:
                self.last=pos
                return 0
            if self.index>=3 and pos[2]<-22 and self.age>100 and not self.air:
                self.index=2
                self.age=0
                self.progress=None
                self.settled=0
                return 0
        tunnel=pilot.revision>=7 and self.climb and self.index>=10
        if (pilot.revision>=21 and pilot.p2_rescue and not pilot.camera_bypass and
                name=="south_shelf" and self.glide_start is not None and
                self.age-self.glide_start>=self.hover_press and pos[1]<=214.5):
            # The host camera can rotate during the hover. Use P2's timed
            # south axis before the grab and keep that basis through the tunnel.
            self.shelf_axis=True
            self.heading=-math.pi/2
            if abs(tx)<3 and abs(pos[1]-208.75)<.2 and -2.1<pos[2]<-.9:
                # Both captures hung at this lip. Press into the wall, not
                # sideways toward the waypoint or Fire on a stationary hang.
                self.course=UP
                return UP|(JUMP if self.age-self.glide_start<self.hover_release else 0)
            if pos[2]<-4 and not self.shelf_retry:
                # A missed mantle drops into the same pool as the Lum 47
                # detour. Make one more run-up instead of jumping at the wall.
                self.shelf_retry=True
                self.return_to_shelf()
                self.glide_start=self.last=self.sample=None
                self.still=0
                return 0
        if tunnel and name in ("north_shelf","takeoff","south_shelf"):
            level=self.last and abs(pos[2]-self.last[2])<.045
            self.settled=self.settled+1 if reached and level and abs(pos[2]-target[2])<.65 else 0
            reached=self.settled>=3
        if pilot.revision>=17 and name in ("shaft_mouth","wall_jump","checkpoint","second_cage"):
            # The diagnostic guest supplies its own fixed camera axis after
            # the guide releases. UP points south, RIGHT points west.
            if name=="checkpoint":
                if pos[2]<21.4:
                    self.marker_rest=0
                    period=(21,27,16,34,40)[min(4,(self.age-1)//300)]
                    return JUMP if (self.age-1)%period<6 else 0
                if pilot.restored and not self.marker_return:
                    # The shaft jump can land inside the marker. After CP2
                    # restore it needs a traversed support *outside* its
                    # radius. Walk out on the upper path, then back on foot.
                    if pos[1]>CHECKPOINT[1]-2.4:
                        return UP
                    self.marker_return=True
                reached=distance<1.3
                self.marker_rest=self.marker_rest+1 if reached else 0
                if 0<self.marker_rest<=24:
                    return 0
            if not reached:
                self.heading=-math.pi/2
                self.course=COMPASS[round((math.atan2(ty,tx)-self.heading)/(math.pi/4))%8]
                if name=="second_cage":
                    return self.climb_step(pos,target,planar,distance)
                return self.course
        if pilot.revision==16 and name=="shaft_mouth":
            # Estimate forward on the open floor. Movement against the
            # entrance wall is projected sideways and gives a false angle.
            self.entry_streak=self.entry_streak+1 if self.course==self.entry_key else 0
            if self.entry_streak>=14 and pos[1]>157.5 and self.entry_pos:
                dx,dy=pos[0]-self.entry_pos[0],pos[1]-self.entry_pos[1]
                if .14<math.hypot(dx,dy)<.18:
                    self.entry_heading=math.atan2(dy,dx)-COMPASS.index(self.course)*math.pi/4
            self.entry_key,self.entry_pos=self.course,pos
        if pilot.revision>=16 and name=="wall_jump" and not reached and self.entry_heading is not None:
            angle=math.atan2(ty,tx)
            self.course=COMPASS[round((angle-self.entry_heading)/(math.pi/4))%8]
            return self.course
        if pilot.revision>=15 and name=="wall_jump" and not reached:
            # The trigger extends in front of the walls. Stay grounded
            # and walk deeper before pressing jump, even on a side entry.
            if self.heading is not None and self.age==1:
                self.course=COMPASS[round((-math.pi/2-self.heading)/(math.pi/4))%8]
            if self.progress is None or distance<self.progress[0]-.2:
                self.progress=distance,self.age
            elif self.age-self.progress[1]>=13:
                self.course=COMPASS[(COMPASS.index(self.course)-1)%8]
                self.progress=distance,self.age
            return self.course
        if pilot.revision>=14 and name=="checkpoint" and pos[2]>=21.4:
            if distance>1.3:
                self.marker_rest=0
                return self.steer_lip(pos,target)
            self.marker_rest+=1
            if self.marker_rest<=24:
                return 0
            reached=True
            self.heading=None
        elif pilot.revision>=13 and name=="checkpoint" and pos[2]>=21.4:
            # The old eight-unit sphere includes the shaft itself. Walk
            # toward the marker before handing off to the next waypoint.
            reached=distance<1.6
            if not reached:
                self.course=DOWN|(RIGHT if pos[0]<21.6 else 0)
                return self.course
            self.course=DOWN|RIGHT
        if pilot.revision>=9 and name=="checkpoint" and pos[2]<21.4:
            # The narrow shaft has vertical walls. Keep lateral movement
            # neutral while tapping jump. Only depart for the upper lip
            # once the recorded position is high enough to clear it.
            period=(21,27,16,34,40)[min(4,(self.age-1)//300)]
            return JUMP if (self.age-1)%period<6 else 0
        if self.index==len(self.path)-1:
            if reached and self.attack is None:
                self.attack=self.age
                # At x=30.05 the final auto-steering sector flips to UP
                # while the jump is still rising. That lands west of the
                # observed double-hit lane. Carry the diagonal into the jump.
                if pilot.revision>=23 and pilot.p2_rescue and not pilot.camera_bypass and pos[0]<30.20:
                    self.course=UP|LEFT
            if self.attack is not None:
                t=self.age-self.attack
                if pilot.revision>=18 and t>=70:
                    # The elevated cage needs more than one airborne hit.
                    # Let each jump finish before producing a fresh edge.
                    if t>=580:
                        pilot.stop="second cage attack unconfirmed"
                        return 0
                    if pilot.revision>=23 and pilot.p2_rescue and not pilot.camera_bypass:
                        # The third jump was still descending through t=302
                        # in new-game-5wlkl1zp. Allow a grounded adjustment
                        # and settle before creating the next jump edge.
                        if 304<=t<340:
                            if t<316 and pos[2]<25.6 and pos[0]<30.92:
                                return LEFT
                            if 316<=t<322 and pos[2]<25.6 and pos[1]>109:
                                return UP
                            return 0
                        if t>=340:
                            t-=24
                    elif pilot.revision>=22 and pilot.p2_rescue and not pilot.camera_bypass:
                        correction=self.cage_alignment(pos)
                        if correction:
                            return correction
                    phase=(t-70)%82
                    return JUMP if phase<15 else FIRE if phase<24 else 0
                if t>=280:
                    pilot.stop="second cage attack unconfirmed"
                if t<15:
                    return self.course|FIRE
                return FIRE if 42<=t<50 or 85<=t<94 else JUMP if 70<=t<85 else 0
        elif reached:
            self.index+=1
            self.age=self.still=self.air=0
            self.last=self.sample=None
            self.progress=None
            self.settled=0
            return 0
        self.still=self.still+1 if self.last and math.dist(self.last,pos)<.02 else 0
        self.last=pos
        if self.still>=45 and (self.still-45)%40<5:
            return FIRE
        if pilot.camera_bypass:
            self.course=around_camera(pos,target,pilot.pivot)
        elif tunnel and self.heading is not None:
            return self.tunnel_step(pos,target,planar,distance,name)
        # The far wall lets the character slide sideways indefinitely.
        # Keep the last clear heading and measure progress toward the
        # guide, so lateral drift still triggers a fresh jump attempt.
        elif self.heading is not None and (climbing or
                (pilot.revision>=6 and name=="last_guide")):
            return self.climb_step(pos,target,planar,distance)
        elif self.age%24==8:
            self.sample=pos
        elif self.age%24==0 and self.sample is not None:
            dx,dy=pos[0]-self.sample[0],pos[1]-self.sample[1]
            if self.climb and math.hypot(dx,dy)>2.45:
                self.heading=math.atan2(dy,dx)-COMPASS.index(self.course)*math.pi/4
            angle=math.atan2(dx*ty-dy*tx,dx*tx+dy*ty)
            turns=round(angle/(math.pi/4)) if math.hypot(dx,dy)>.25 else 1
            self.course=COMPASS[(COMPASS.index(self.course)+turns)%8]
        if not self.index and planar<.9:
            return 0
        if self.index and not self.air and (self.still>=28 or (planar<7 and target[2]>pos[2]+3)):
            self.air=65
        jump=JUMP if self.air>48 else 0
        self.air=max(0,self.air-1)
        return self.course|jump


class LumRoute:
    """Continue through the second guide only after an observed cage grant."""
    def __init__(self,second=False,climb=False):
        self.downstream=SecondRoute(climb) if second else None
        self.third_page=0
        self.blocked=0
        self.started=False
        self.elapsed=self.still=self.air=self.after=0
        self.course=UP
        self.last=self.sample=self.grant=None

    def step(self, pilot, pos, scene, reward, lum):
        path=self.downstream
        if path and pilot.revision>=12 and path.path[path.index][0]=="last_guide":
            # The guest triggered the guide at the edge of its radius. After
            # all three pages, the new camera invalidates the old heading.
            if scene and scene & 0xe0000000==0xe0000000:
                page=(scene>>24)&31
                check(1<=page<=3 and page in (self.third_page,self.third_page+1),
                      "Skipped final guide page")
                self.third_page=page
            elif not scene and self.third_page:
                check(self.third_page==3,"Early final guide release")
                path.index+=1
                path.age=path.still=path.air=0
                path.heading=path.progress=path.last=path.sample=None
                path.course=UP
                self.blocked=0
                return 0
        if scene:
            self.blocked+=1
            if self.blocked>3000:
                pilot.stop="unreleased post-rescue scene"
            self.last=self.sample=None
            self.still=0
            if self.downstream:
                self.downstream.last=self.downstream.sample=None
            return 0
        self.blocked=0
        self.elapsed+=1
        if self.grant is None and self.elapsed>2000:
            pilot.stop="cage Lum exploration limit"
            return 0
        if not reward or not reward[1]&128 or not lum:
            pilot.stop="missing shared first cage ownership"
            return 0
        if not self.started:
            self.started=True
            self.course=pilot.course if pilot.p2_active else UP
        if lum[1]&LUM_BIT and self.grant is None:
            self.grant=self.elapsed
        if self.grant is not None:
            self.after+=1
            if path:
                if self.after==1:
                    path.course=self.course
                returning=pilot.revision>=20 and 47 not in path.detoured
                command=path.step(pilot,pos,reward,lum)
                if returning and 47 in path.detoured:
                    # Keep this frame's original steering. The pool below
                    # Lum 47 needs the high shelf before the rim run-up.
                    path.return_to_shelf()
                return command
            if self.after>=350:
                pilot.stop="post-Lum observation complete"
            return 0
        distance=math.dist(pos,CAGE_LUM)
        pilot.best["cage_lum"]=min(distance,pilot.best.get("cage_lum",math.inf))
        self.still=self.still+1 if self.last and math.dist(pos,self.last)<.015 else 0
        self.last=pos
        # Actor 79 is a local native prompt. Use fresh Space edges when the
        # character remains blocked. Never set a page or a game-state bit.
        if self.still>=45 and (self.still-45)%40<5:
            return FIRE
        tx,ty=CAGE_LUM[0]-pos[0],CAGE_LUM[1]-pos[1]
        horizontal=math.hypot(tx,ty)
        if pilot.camera_bypass:
            self.course=around_camera(pos,CAGE_LUM,pilot.pivot)
        elif self.elapsed%16==6:
            self.sample=pos
        if not pilot.camera_bypass and self.elapsed%16==0 and self.sample is not None:
            dx,dy=pos[0]-self.sample[0],pos[1]-self.sample[1]
            if math.hypot(dx,dy)>.25:
                turns=round(math.atan2(dx*ty-dy*tx,dx*tx+dy*ty)/(math.pi/4))
                self.course=COMPASS[(COMPASS.index(self.course)+turns)%8]
            elif self.still>100 and horizontal>2:
                self.course=COMPASS[(COMPASS.index(self.course)+1)%8]
        if not self.air and (horizontal<4.2 or self.still>=120):
            self.air=65
        jump=JUMP if self.air>49 else 0
        self.air=max(0,self.air-1)
        return (self.course if horizontal>.8 else 0)|jump


class Pilot:
    """Advance only on shared player frames. Never use a scene timer as proof."""
    def __init__(self, learn_entry=False, dialogue=False, revision=3, p2_rescue=False,
                 cage_lum=False, camera_bypass=False, second_cage=False, restored=False):
        check(revision in range(1,FIVE_LUM_REVISION+1),"Unknown input recording version")
        check(not p2_rescue or revision>=3,"P2 rescue requires the adaptive route")
        check(not restored or (learn_entry and p2_rescue and second_cage and
                               revision>=20 and not camera_bypass),"Invalid restored pilot")
        self.restored=restored
        self.p2_rescue=p2_rescue
        check(not camera_bypass or p2_rescue,"Camera bypass requires a P2 rescue")
        self.camera_bypass=camera_bypass
        self.pivot=None
        self.lum=LumRoute(second_cage,revision>=4) if cage_lum or second_cage else None
        if second_cage and revision>=7:
            self.lum.downstream.path={7:SecondRoute.tunnel,8:SecondRoute.runup}.get(
                revision,SecondRoute.shaft)
        self.page=0
        self.p2_active=restored
        self.bank_progress=None
        self.bank_jump=-100
        self.revision=revision
        self.level = None
        self.learn_entry = learn_entry
        self.dialogue = dialogue
        self.scene_seen = False
        self.free = self.elapsed = 0
        self.stop = None
        self.best = {}
        self.entered = None
        self.attack = None
        self.still = 0
        self.last = None
        self.guide = False
        self.course = UP|LEFT
        self.sample = None

    def controls(self, level, scene, xyz, follow=False, reward=None, lum=None):
        """P1 earns the opening. Only a complete native page sequence hands off."""
        check(not (self.p2_rescue and follow),"P2 rescue requires independent controls")
        if self.revision>=20 and self.lum and self.lum.downstream and reward and reward[1]&256:
            # Observation is timed by the recorder, including scene frames.
            return (0,)*4
        if self.p2_rescue and level=="learn_10" and not self.p2_active:
            if scene and scene & 0xe0000000 == 0xa0000000:
                page=(scene >> 24) & 31
                check(1<=page<=9 and page in (self.page,self.page+1),"Skipped guide page")
                self.page=page
            elif not scene and self.page:
                check(self.page==9,"Early guide release")
                self.p2_active=True
                if self.camera_bypass:
                    # In the two measured V15 guide releases, held DOWN
                    # converged here even when P2 jumped over the bank.
                    self.pivot=(xyz[0][0]-3.75,xyz[0][1]+2.5)
                self.course=UP|LEFT
                self.sample=self.last=self.attack=None
                self.best.pop("first_cage",None)
        pos=xyz[int(self.p2_active)]
        if self.restored or (self.lum and self.attack is not None and self.elapsed+1-self.attack>=275):
            check(level=="learn_10" and not follow,"Unexpected post-cage transition")
            key=self.lum.step(self,pos,scene,reward,lum)
            if self.restored and not scene and self.lum.grant is not None and (
                    1<=self.lum.after<=7 or 43<=self.lum.after<=49):
                # Retry the native cage while still over the grille. Its
                # ownership bit was restored, but the actor can still react.
                key|=FIRE
        else:
            key=self.command(level,scene,pos)
        if follow:
            return (key,)*4
        return (0,key,0,0) if self.p2_active else (key,0,0,0)

    def steer_guest(self, pos, age):
        if self.camera_bypass and pos[0]<23:
            self.course=around_camera(pos,FIRST_CAGE,self.pivot)
            return self.course
        # A stationary P1 can leave the host camera pointing in any direction.
        # Measure P2 after each turn has settled before choosing the next input.
        traveled=self.course
        if age%32==12:
            self.sample=pos
        elif age%32==0 and self.sample is not None:
            dx,dy=pos[0]-self.sample[0],pos[1]-self.sample[1]
            # Follow the same bank as the observed downhill traversal. An
            # early turn toward the cage steers back into the water here.
            target=(2.0,303.0) if pos[0]>4.0 else FIRST_CAGE
            tx,ty=target[0]-pos[0],target[1]-pos[1]
            if math.hypot(dx,dy)>.25:
                angle=math.atan2(dx*ty-dy*tx,dx*tx+dy*ty)
                turns=round(angle/(math.pi/4))
                self.course=COMPASS[(COMPASS.index(self.course)+turns)%8]
            else:
                self.course=COMPASS[(COMPASS.index(self.course)+1)%8]
        if 12<pos[0]<20 and 299<pos[1]<306:
            if self.bank_progress is None or pos[0]<self.bank_progress[0]-.6:
                self.bank_progress=pos[0],age,traveled
            elif age-self.bank_progress[1]>=22 and age-self.bank_jump>=75:
                # Retry the last productive heading over the lip before
                # choosing a new direction from a collision deflection.
                self.course=self.bank_progress[2]
                self.bank_jump=age
            if age-self.bank_progress[1]<45:
                self.course=self.bank_progress[2]
        else:
            self.bank_progress=None
        return self.course | (JUMP if 0<=age-self.bank_jump<16 else 0)

    def steer(self, pos, age):
        # A long guide conversation can leave the camera facing uphill.
        # Measure actual travel in the horizontal plane. Use the signed
        # angle to the target, independent of the current camera heading.
        if self.sample is None:
            self.sample=pos
        if age and age%16==0:
            dx,dy=pos[0]-self.sample[0],pos[1]-self.sample[1]
            self.sample=pos
            tx,ty=FIRST_CAGE[0]-pos[0],FIRST_CAGE[1]-pos[1]
            if math.hypot(dx,dy)>.25:
                delta=math.degrees(math.atan2(dx*ty-dy*tx,dx*tx+dy*ty))
                self.course=UP if abs(delta)<17 else UP|(LEFT if delta>0 else RIGHT)
        return self.course

    def command(self, level, scene, pos):
        if self.stop:
            return 0
        if level != self.level:
            expected = {None:"jail_10","jail_10":"jail_20","jail_20":"learn_10"}
            if self.learn_entry:
                expected[None]="learn_10"
            check(level == expected.get(self.level),f"Unexpected visit {level}")
            self.level = level
            self.scene_seen = False
            self.free = self.elapsed = 0
        self.elapsed += 1
        if self.elapsed > 11000:
            self.stop = "visit time limit"
            return 0
        if scene:
            self.bank_progress=None
            self.bank_jump=-100
            if level=="learn_10" and self.free:
                self.guide=True
                self.sample=None
            self.scene_seen = True
            self.free = 0
            self.still = 0
            self.last = None
            return 0
        if level == "jail_10" or not self.scene_seen:
            return 0
        self.free += 1
        if self.free <= 35:
            return 0
        age = self.free-36
        x,y,z = pos
        if level == "jail_20":
            for name,point in (("grille",GRILLE),("pipe_end",PIPE_END)):
                self.best[name] = min(self.best.get(name,math.inf),math.dist(pos,point))
            if self.entered is None:
                # The first shot opens the grille. Straight forward reaches
                # the left post before the hero can turn, so start turning
                # during the approach and stay grounded through the opening.
                if y >= 145 or z < 452:
                    self.entered = self.elapsed
                elif age < 10:
                    return UP
                elif age < 26:
                    return UP|FIRE
                elif age >= 230:
                    self.stop = "still at the grille"
                    return 0
                elif y < 141:
                    return UP|RIGHT if x < GRILLE[0]+.14 else UP
            if self.entered is not None and self.elapsed-self.entered > 3000:
                self.stop = "pipe traversal time limit"
                return 0
            # The slide bends twice. Keep camera-relative forward input
            # until within the controller's six-unit waypoint radius.
            return 0 if math.dist(pos,PIPE_END) < 6 else UP
        # Learn_10 starts facing northwest after its native opening. Follow
        # the initial downhill line and adjust toward the cage's Y coordinate.
        self.best["first_cage"] = min(self.best.get("first_cage",math.inf),math.dist(pos,FIRST_CAGE))
        if self.dialogue and not self.p2_active:
            self.still = self.still+1 if self.last and math.dist(pos,self.last)<.015 else 0
            self.last = pos
            # Wait for the pause in the tutorial approach. Each dialogue
            # page requires a fresh press followed by a full release.
            if 17<x<22 and 297<y<303 and self.still>=45 and age<1250:
                return FIRE if self.still%40<5 else 0
        if self.attack is None and math.dist(pos,FIRST_CAGE) < 11 and (
                not self.p2_rescue or self.p2_active):
            self.attack = self.elapsed
        if self.attack is not None:
            dt = self.elapsed-self.attack
            if self.revision==1:
                if dt>=110:
                    self.stop="first cage attempt complete"
                return UP|FIRE if dt<16 else 0
            if dt >= 275:
                self.stop = "first cage attempt complete"
            if dt < 16:
                return (self.course if self.p2_active else UP)|FIRE
            if 42<=dt<49 or 84<=dt<92:
                return FIRE
            return JUMP if 72<=dt<84 else 0
        if age >= (1450 if self.p2_active else 1350 if self.dialogue else 540 if self.revision==1 else 1000):
            self.stop = "first cage approach time limit"
            return 0
        if self.p2_active:
            return self.steer_guest(pos,age)
        if self.guide and self.revision>=3:
            return self.steer(pos,age)
        return UP|LEFT if y > FIRST_CAGE[1]+6 else UP


class CompassGuest(Client):
    """Use the same timed camera protocol as a graphical guest."""
    fixed=False
    timed_ack=False
    heading_ack=False

    async def _line(self):
        while True:
            row=await super()._line()
            if self.fixed and row==b"TIMED 1\n" and not self.timed_ack:
                self.timed_ack=True
            elif self.timed_ack and row==b"HEADING 1\n" and not self.heading_ack:
                self.heading_ack=True
            else:
                return row

    def fix_axis(self):
        if not self.fixed:
            self.writer.write(b"TIMED\nHEADING\n")
            self.fixed=True

    async def send_extended(self,mask):
        if not self.fixed:
            return await super().send_extended(mask)
        tick=self.last[b"WORLD"]
        self.seq+=1
        self.writer.write(f"INPUTT {self.seq} {mask} {tick} 16385\n".encode("ascii"))
        await self.writer.drain()


class Traversal(Party):
    async def drive(self, args, folder, follow, learn_entry=False, dialogue=False, p2_rescue=False,
                    cage_lum=False, camera_bypass=False, second_cage=False, five_lums=False,
                    resume=0, long_run=False, party_slide=False):
        check(not party_slide or (not learn_entry and not resume and not follow and p2_rescue),
              "Party slide requires a fresh independent rescue route")
        cage_lum=cage_lum or second_cage
        await self.wait(lambda:args.port,"No listener",20)
        for slot in range(1,5):
            kind=CompassGuest if slot==2 and second_cage and p2_rescue else Client
            client=await kind.connect("127.0.0.1:"+str(args.port),claim=True)
            peer=StoryPeer(client,None)
            peer.rewards={}
            if cage_lum:
                peer.lum_receipts={}
            self.peers.append(peer)
            check(client.slot==slot,"Changed seat")
            client.writer.write(b"ACTIVE\nSCENES\nEXTRA\nKEYS\nFLAGS\nCELLS\n")
            await client.writer.drain()
            self.tasks.append(asyncio.create_task(peer.receive()))
        self.tasks.append(asyncio.create_task(self.send()))
        pilot=Pilot(learn_entry,dialogue,revision=FIVE_LUM_REVISION if five_lums else
                    18 if second_cage and p2_rescue else 3,
                    p2_rescue=p2_rescue,cage_lum=cage_lum,
                    camera_bypass=camera_bypass,second_cage=second_cage,restored=bool(resume))
        tick=resume
        rescue=arrival=None
        lum_file=(folder/"lum.jsonl").open("x",encoding="ascii") if cage_lum else nullcontext()
        with lum_file as lum_out, (folder/"frames.jsonl").open("x",encoding="ascii") as out, \
                (folder/"rewards.jsonl").open("x",encoding="ascii") as rewards:
            while not pilot.stop:
                await self.wait(lambda:min(self.ticks())>tick,"Missing common frame",40)
                end=min(self.ticks())
                for current in range(tick+1,end+1):
                    rows=[p.samples.get(current) for p in self.peers]
                    check(rows[0] and rows.count(rows[0])==4,f"Party disagreement at {current}")
                    level,scene,frame=rows[0]
                    reward=lum=None
                    if level=="learn_10":
                        values=[p.rewards.pop(current,None) for p in self.peers]
                        check(values.count(values[0])==4,f"Party reward disagreement at {current}")
                        reward=values[0]
                        if values[0] is not None:
                            rewards.write(json.dumps([current,values])+"\n")
                        if cage_lum:
                            receipt=[p.lum_receipts.pop(current,None) for p in self.peers]
                            check(receipt.count(receipt[0])==4,f"Party Lum disagreement at {current}")
                            lum=receipt[0]
                            if lum is not None:
                                lum_out.write(json.dumps([current,receipt])+"\n")
                    if five_lums and reward and reward[1]&256 and rescue is None:
                        rescue=current
                    if rescue:
                        controls=(0,)*4
                        if level=="mapmonde":
                            arrival=arrival or current
                            if current-arrival>=32:
                                pilot.stop="transfer"
                        else:
                            check(level=="learn_10" and not arrival,"Unexpected post-rescue map")
                            # The uninterrupted first visit can play more
                            # dialogue than a checkpoint re-entry. Keep the
                            # bounded window open through the real EXIT.
                            if current-rescue+1>=(12000 if long_run else 220):
                                pilot.stop="second cage observation complete"
                    else:
                        controls=pilot.controls(level,scene,frame.xyz,follow,reward,lum)
                        if party_slide and level=="jail_20":
                            controls=(controls[0],)*4
                    out.write(json.dumps([current,level,scene,frame.xyz,frame.held,controls],
                                         allow_nan=False,separators=(",",":"))+"\n")
                tick=end
                # Send the first timed input even when the mask is unchanged.
                bind_shelf=(five_lums and pilot.lum.downstream.shelf_axis and
                            not self.peers[1].client.fixed)
                if bind_shelf or (pilot.revision>=17 and pilot.lum.third_page==3 and not scene):
                    self.peers[1].client.fix_axis()
                if bind_shelf or controls != self.inputs:
                    self.inputs=controls
                    await asyncio.gather(*(p.client.send_extended(mask)
                                           for p,mask in zip(self.peers,controls)))
        summary=dict(stop=pilot.stop,closest=pilot.best,shared_ticks=tick,
                    votes=[p.votes for p in self.peers],follow=follow,
                    learn_entry=learn_entry,dialogue=dialogue,revision=pilot.revision,
                    p2_rescue=p2_rescue,cage_lum=cage_lum,camera_bypass=camera_bypass,
                    second_cage=second_cage)
        if resume:
            summary["resume"]=resume
        if party_slide:
            summary["party_slide"]=True
        if five_lums:
            summary.update(rescue=rescue,arrival=arrival,long_run=long_run)
        return summary


def copy_entry(source, save):
    # Resume only a verified natural mission transition. Leave the source
    # campaign and all its checkpoint generations untouched.
    verify(source)
    original=source/"campaign.json"
    entry=Progress.for_campaign(original,3).entry.read_bytes()
    check(valid_entry(entry,"Learn_10"),"Invalid destination entry")
    with save.open("xb") as target:
        target.write(original.read_bytes())
    with Progress.for_campaign(save,3).entry.open("xb") as target:
        target.write(entry)


async def capture_host(args, folder):
    """Keep the native save for this visit before its private box goes away."""
    original=host.session
    async def session(box, options, closed):
        try:
            return await original(box,options,closed)
        finally:
            if options is args and options.record_world:
                for name in ("checkpoint.txt","checkpoint-state.bin","checkpoint.log","checkpoint-state.log"):
                    if not (box/name).is_file():
                        continue
                    with (box/name).open("rb") as src,(folder/name).open("xb") as dst:
                        shutil.copyfileobj(src,dst)
    with patch.object(host,"session",session):
        await host.run(args)


async def record(folder, follow, source=None, dialogue=False, p2_rescue=False, cage_lum=False,
                 camera_bypass=False, second_cage=False, five_lums=False, resume_from=None, long_run=False):
    check(not (follow and p2_rescue),"P2 rescue requires independent controls")
    save=folder/"campaign.json"
    resume=0
    if resume_from:
        from abilities.early_route_resume import first_cage
        from qa.cage_restart import stage
        check(five_lums and not source and p2_rescue and second_cage and not camera_bypass,
              "Expected an independent five-Lum restart")
        initial,manifest=first_cage(resume_from)
        stage(resume_from,folder,4,False)
        check(json.loads((folder/"cage-start.json").read_bytes())==manifest,"Source changed during staging")
        resume=initial[0]
    elif five_lums:
        from qa.cage_persistence import visit
        # Reuse only the untouched, validated revision-three transfer.
        # Leave all subsequent checkpoints and the original files alone.
        revision,_,entry=visit(source)
        check(revision==3 and entry is not None,"Expected the earned Learn_10 transfer")
        with save.open("xb") as out:
            out.write((source/"campaign.json").read_bytes())
        with Progress.for_campaign(save,revision).entry.open("xb") as out:
            out.write(entry)
    elif source:
        copy_entry(source,save)
    stop=folder/"stop"
    args=host.parse_args(["--story","--players","4","--port","0","--campaign",str(save),
                          *(["--record-world"] if source or resume else []),
                          "--trace-dir",str(folder),"--stop-file",str(stop)])
    engine=asyncio.create_task(capture_host(args,folder))
    party=Traversal(engine,[])
    try:
        summary=await party.drive(args,folder,follow,bool(source or resume),dialogue,p2_rescue,
                                  cage_lum,camera_bypass,second_cage,five_lums,resume,long_run)
    finally:
        stop.touch()
        for task in party.tasks:
            task.cancel()
        await asyncio.gather(*party.tasks,return_exceptions=True)
        await asyncio.gather(*(p.client.close() for p in party.peers),return_exceptions=True)
        await engine
    (folder/"traversal.json").write_text(json.dumps(summary,indent=2))
    print("Recorded traversal",summary)


def verify(folder):
    """Require the native events, observed controls and durable campaign visit."""
    summary=json.loads((folder/"traversal.json").read_text())
    frames=[json.loads(line) for line in (folder/"frames.jsonl").read_text().splitlines()]
    check(len(frames)==summary["shared_ticks"] and len(summary["votes"])==4,
          "Incomplete party recording")
    visits=[]
    check(not summary.get("learn_entry"),"Entry-only run cannot prove a full traversal")
    pilot=Pilot(dialogue=summary.get("dialogue",False),revision=summary.get("revision",1),
                p2_rescue=summary.get("p2_rescue",False),camera_bypass=summary.get("camera_bypass",False))
    shots=[]
    at_pipe=[]
    moved=[]
    for i,(t,level,scene,xyz,held,sent) in enumerate(frames,1):
        check(t==i and len(xyz)==len(held)==len(sent)==4,"Incomplete four-player timeline")
        check(sent==list(pilot.controls(level,scene,xyz,summary["follow"])),"Changed route")
        if not visits or visits[-1][1]!=level:
            visits.append((t,level))
        if not scene and level=="jail_20":
            if held[0]&FIRE:
                shots.append(t)
            if math.dist(xyz[0],PIPE_END)<6:
                at_pipe.append(t)
        if not scene and level=="learn_10" and held[0]&UP:
            moved.append(xyz[0])
    check([v for _,v in visits]==["jail_10","jail_20","learn_10"],"Missing Learn_10")
    traces=sorted(folder.glob("*.trace"))
    check(len(traces)==3,"Unexpected native restart")
    first,jail,learn=([line.lower().split() for line in trace.read_text().splitlines()]
                      for trace in traces)
    for rows,(_,level) in zip((first,jail,learn),visits):
        check([r for r in rows if r[:1]==["visit"]]==[["visit","1",level]],"Wrong native visit")
    for rows,(start,level) in zip((first,jail),visits[1:]):
        check([r[:4] for r in rows if r[:1]==["boundary"]]==
              [["boundary",str(start-1),"exit",level]],"Missing natural exit")
    observe(folder,require_exit=True)
    offset=visits[1][0]-1
    gate,=(int(r[1])+offset for r in jail if r[:1]==["edge"] and
           r[2:]==["jail_20","28","17","21","0","2","3"])
    release,=(int(r[1])+offset for r in jail if r[:1]==["auto"] and r[2:4]==["end_scene","15"])
    trigger=[int(r[1])+offset for r in jail if r[:1]==["edge"] and
             r[2:8]==["jail_20","18","13","14","0","3"] and r[8] in ("4","5")]
    check(shots and at_pipe and release<shots[0]<=gate<at_pipe[0] and
          any(at_pipe[0]-1<=t<visits[2][0] for t in trigger),"Missing fire or pipe entry")
    # Learn_10 has a reviewed scene rule. The game records the actor edge
    # and applied decision, rather than an automatic scene inference.
    start=visits[2][0]
    token=str(start)
    ends=[r for r in learn if r[:1]==["applied"] and r[2:3]==["end_scene"] and r[4:]==[token]]
    check(len(ends)==1 and ends[0][3]=="3","Missing destination scene release")
    local=ends[0][1]
    check(["edge",local,"learn_10","49","20","29","0","4","2"] in learn and
          ["applied","1","scene","3",token] in learn,"Missing destination intro")
    learn_release=start+int(local)-1
    check(start<learn_release<len(frames) and frames[learn_release-2][2]==start and
          frames[learn_release-1][2]==0,"Destination release and party clock disagree")
    check(len(moved)>=12 and math.dist(moved[0],moved[-1])>.5 and
          all(t>learn_release for t,level,scene,_,held,_ in frames
              if level=="learn_10" and not scene and held[0]&UP),"Missing destination control")
    save=folder/"campaign.json"
    check(save.is_file(),"No campaign")
    game=host.Campaign(save,["Jail_10","Jail_20","Learn_10"],host.STORY_OPENING)
    check((game.previous,game.level,game.revision)==("Jail_20","Learn_10",3),"Wrong saved visit")
    return dict(visits=visits,grille=gate,pipe=at_pipe[0],shared_ticks=len(frames),saved=game.level)


def tutorial(frames, events, votes, p2_rescue=False, *, players=4):
    """Verify one party's arrival and page handoffs on the same host clock."""
    check(frames and players in (2,3,4) and len(votes)==players,"Incomplete tutorial")
    base=frames[0][0]
    for t,(tick,level,scene,xyz,held,sent) in enumerate(frames,base):
        check(tick==t and level=="learn_10" and len(xyz)==len(held)==len(sent)==players,
              "Missing Learn_10 party frame")
    starts=[r for r in events if r[:1]==["APPLIED"] and r[2:]==["END_SCENE","3",str(base)]]
    check(len(starts)==1,"Missing intro release")
    release=int(starts[0][1])-1
    check(0<release<len(frames) and frames[release-1][2]==base and not frames[release][2],
          "Unpaired opening scene")
    origin=frames[release][3]
    check(all(math.dist(origin[0],p)>10 for p in origin[1:]),"No split before regroup")
    dialogues=[r for r in events if r[:1]==["DIALOGUE"]]
    pages=dialogues[:10]
    check([r[2] for r in pages]==["BEGIN"]+["NEXT"]*8+["END"] and
          all(len(r)==5 and r[3]=="54" for r in pages),"Missing guide page or release")
    indices=[int(r[1])-1 for r in pages]
    check(indices==sorted(set(indices)) and release<indices[0] and indices[-1]<len(frames),
          "Invalid page order")
    together=next((i for i in range(release,indices[0]) if
                   all(math.dist(frames[i][3][0],p)<.01 for p in frames[i][3][1:])),None)
    check(together is not None and all(math.dist(p,q)>10 for p,q in
          zip(origin[1:],frames[together][3][1:])),"A guest remained at spawn")
    tokens=[int(r[4]) for r in pages[:-1]]
    later=dialogues[10:]
    check(all(len(r)==5 and r[3] in ("79","63") and int(r[1])>int(pages[-1][1]) for r in later),
          "Unexpected overlapping guide")
    # A later guide can have its own votes. Match the first guide's exact
    # contiguous sequence without treating later pages as part of it.
    def voted(peer):
        if not later:
            return peer[-len(tokens):]==tokens
        return sum(peer[i:i+len(tokens)]==tokens for i in range(len(peer)))==1
    check(len(set(tokens))==len(tokens) and int(pages[-1][4])==tokens[-1] and
          all(voted(peer) for peer in votes),"Incomplete party votes")
    for token,a,b in zip(tokens,indices,indices[1:]):
        check(token and all(f[2]==token and not any(f[5]) for f in frames[a:b]),
              "Lost page or unexpected input")
        check(["EDGE",str(a+1),"Learn_10","54","23","32","0","4","11"] in events,
              "Missing native prompt")
    end=indices[-1]
    for kind,old,new in (("0","11","5"),("1","3","1")):
        check(["EDGE",str(end+1),"Learn_10","54","23","32",kind,old,new] in events,
              "Missing native dialogue completion")
    seat=int(p2_rescue)
    if p2_rescue:
        for i,frame in enumerate(frames):
            owner=int(i>=end)
            check(all(not frame[5][j] and not frame[4][j] for j in range(players) if j!=owner),
                  "Unexpected controls on a neutral seat")
    check(not frames[end][2] and any(not f[2] and f[4][seat]&(15 if seat else UP) and
          math.dist(frames[end][3][seat],f[3][seat])>1 for f in frames[end+1:]),
          "Hero did not regain control")
    return dict(regroup=base+together,pages=len(tokens),votes=players*len(tokens),
                release=base+end,shared_ticks=len(frames))


def verify_tutorial(folder):
    summary=json.loads((folder/"traversal.json").read_text())
    frames=[json.loads(line) for line in (folder/"frames.jsonl").read_text().splitlines()]
    check(len(frames)==summary["shared_ticks"],"Truncated capture")
    learn=[f for f in frames if f[1]=="learn_10"]
    traces=[p for p in sorted(folder.glob("*.trace"))
            if p.read_text().startswith("VISIT 1 Learn_10\n")]
    check(len(traces)==1,"Expected one destination visit")
    events=[line.split() for line in traces[0].read_text().splitlines()]
    return tutorial(learn,events,summary["votes"],summary.get("p2_rescue",False))


def guide_votes(guides, votes, frames, p2, require_motion=True, *, players=4):
    """Audit the peers separately from native prompt registration."""
    from campaign.compile_events import GUIDES
    expected=[54,79,63]
    check(guides and [entry["actor"] for entry in guides]==expected[:len(guides)],
          "Unexpected guide order")
    check(players in (2,3,4) and len(votes)==players,"Incomplete party votes")
    result=[]
    all_tokens=[]
    for i,entry in enumerate(guides):
        actor=entry["actor"]
        tag,_,count=GUIDES[actor]
        tokens=entry["tokens"]
        check(entry["tagged"] and len(tokens)==count and all(
            (token&0xff000000)==(tag | (page<<24)) and token&0xffffff
            for page,token in enumerate(tokens,1)),"Unexpected guide page")
        all_tokens.extend(tokens)
        a,b=entry["begin"]-1,entry["end"]-1
        last=guides[i+1]["begin"]-1 if i+1<len(guides) else len(frames)
        check(0<=a<b<last<=len(frames) and not frames[b][2] and
              all(not any(row[5]) for row in frames[a:b]),"Input submitted during a guide")
        seat=int(p2)
        resumed=next((row[0] for row in frames[b:last] if not row[2] and row[4][seat]&15 and
                      math.dist(row[3][seat],frames[b][3][seat])>1),None)
        if require_motion:
            check(resumed is not None,"No player movement after guide "+str(actor))
        result.append(dict(actor=actor,pages=count,release=frames[b][0],movement=resumed))
    check(len(set(all_tokens))==len(all_tokens) and all(
        [token for token in peer if token in all_tokens]==all_tokens for peer in votes),
        "Missing, duplicated or reordered guide votes")
    return result


def verify_guides(folder,require_motion=True):
    from campaign.check_guide import recorded
    native=recorded(folder)["guides"]
    summary=json.loads((folder/"traversal.json").read_text())
    with (folder/"frames.jsonl").open(encoding="ascii") as source:
        frames=[row for row in map(json.loads,source) if row[1]=="learn_10"]
    check(frames and frames[-1][0]==summary["shared_ticks"],"Incomplete guide recording")
    return guide_votes(native,summary["votes"],frames,summary.get("p2_rescue",False),require_motion)


def verify_p2_rescue(folder):
    """Tie the handoff, applied inputs, native grant and four wire peers to one entry."""
    from qa.first_cage import verify_capture
    summary=json.loads((folder/"traversal.json").read_text())
    check(summary.get("learn_entry") and summary.get("p2_rescue") and not summary["follow"],
          "Expected an independent P2 rescue from a verified entry")
    tutorial_proof=verify_tutorial(folder)
    repeat=summary.get("cage_lum",False)
    pilot=Pilot(learn_entry=True,dialogue=summary["dialogue"],
                revision=summary["revision"],p2_rescue=True,cage_lum=repeat,
                camera_bypass=summary.get("camera_bypass",False),
                second_cage=summary.get("second_cage",False))
    rewards=read_receipts(folder/"rewards.jsonl") if repeat else {}
    lums=read_receipts(folder/"lum.jsonl") if repeat else {}
    with (folder/"frames.jsonl").open(encoding="ascii") as source:
        for line in source:
            tick,level,scene,xyz,held,sent=json.loads(line)
            check(list(pilot.controls(level,scene,xyz,reward=rewards.get(tick),
                                      lum=lums.get(tick)))==sent,"Altered P2 route")
            check(pilot.p2_active==(tick>=tutorial_proof["release"]),"Unpaired handoff")
    with (folder/"rewards.jsonl").open(encoding="ascii") as rows:
        shared=reward_receipt(rows,allow_second=summary.get("second_cage",False))
    host_proof=verify_capture(folder)
    check(host_proof["seat"]==2 and host_proof["fire"]>tutorial_proof["release"] and
          shared["grant"]==host_proof["grant"] and shared["after"]==host_proof["count"] and
          shared["confirmed_until"]<=tutorial_proof["shared_ticks"],
          "No shared grant from the verified P2 shot")
    return dict(tutorial=tutorial_proof,host=host_proof,party=shared,
                camera_bypass=summary.get("camera_bypass",False))


def read_receipts(path):
    observed={}
    with path.open(encoding="ascii") as rows:
        for line in rows:
            tick,values=json.loads(line)
            check(tick not in observed and len(values)==4 and values.count(values[0])==4,
                  "Inconsistent peer receipts")
            observed[tick]=values[0]
    return observed


def lum_receipt(samples, grant, onward=False):
    """Keep the one-time reward and reversible grille edge independent."""
    first=last=hit=opened=None
    for tick in sorted(samples):
        count,word,gate=samples[tick]
        check(all(type(v) is int and 0<=v<2**32 for v in (count,word,gate)) and count<256,
              "Invalid Lum readback")
        if first is None:
            first=tick,count
            check(tick<=grant and not word&LUM_BIT and not gate&GATE_BIT,"Already owned at entry")
        else:
            check(tick==last+1,"Missing Lum readback")
        if word&LUM_BIT and hit is None:
            hit=tick
        if gate&GATE_BIT and opened is None:
            check(hit is not None,"Grille moved before the Lum")
            opened=tick
        check(bool(word&LUM_BIT)==(hit is not None) and
              ((onward and hit is not None and tick>hit) or
               count==(first[1]+int(hit is not None))%256),
              "Lum bit and native counter disagree")
        last=tick
    check(hit is not None and grant<hit<=last-30,"No sustained Lum after the rescue")
    return dict(actor=81,key=1399,hit=hit,grille=opened,before=first[1],after=samples[hit][0],until=last)


def verify_lum(folder):
    from qa.first_cage import verify_capture
    from qa.flag_sync import samples
    summary=json.loads((folder/"traversal.json").read_text())
    check(summary.get("learn_entry") and summary.get("cage_lum") and not summary["follow"],
          "Expected a cage Lum recording")
    cage=verify_capture(folder)
    with (folder/"rewards.jsonl").open(encoding="ascii") as rows:
        shared=reward_receipt(rows,allow_second=summary.get("second_cage",False))
    check(shared["grant"]==cage["grant"] and shared["after"]==cage["count"] and
          cage["seat"]==1+int(summary["p2_rescue"]),"Cage attribution differs")
    observations=read_receipts(folder/"lum.jsonl")
    receipt=lum_receipt(observations,cage["grant"],summary.get("second_cage",False))
    world,=folder.glob("*.world.log")
    flags=samples(world,host=True,channel=b"FLAGS")
    cells=samples(world,host=True,channel=b"CELLS")
    for t,values in observations.items():
        check(t in flags and t in cells and values==[flags[t][2],cells[t][43],cells[t][36]],
              "Lum readings differ from host")
    hit=receipt["hit"]
    check(receipt["until"]==summary["shared_ticks"]==shared["confirmed_until"],
          "Truncated peer evidence")
    targets={}
    with world.open(encoding="ascii") as stream:
        for line in stream:
            if not line.startswith("WORLD "):
                continue
            row=line.split()
            tick=int(row[1])
            if tick in (hit-1,hit):
                check(tick not in targets and row[5]=="0","Ambiguous WORLD")
                item,=[a.split(",") for a in row[6:] if a.startswith("81,")]
                check(item[1:3]==["Lums","Alw_Lums_Model"],"Wrong Lum identity")
                targets[tick]=int(item[3])&7
    check(targets=={hit-1:6,hit:3},"Missing fixed Lum retirement")
    if receipt["grille"] is not None:
        trace,=folder.glob("*.trace")
        edges=[r.split() for r in trace.read_text().splitlines() if r.startswith("EDGE ")]
        gate=receipt["grille"]
        starts=[int(r[1]) for r in edges if hit<=int(r[1])<=gate and
                r[2:]==["Learn_10","77","27","40","0","2","4"]]
        check(len(starts)==1 and
              ["EDGE",str(gate),"Learn_10","77","27","40","0","4","3"] in edges,
              "No native grille transition")
        receipt["opening"]=starts[0]
    return dict(cage=cage,lum=receipt)


def reward_receipt(lines,allow_second=False):
    """Require the first ownership edge and single increment on all peers."""
    first=previous=change=second=None
    for line in lines:
        tick,values=json.loads(line)
        check(len(values)==4 and values.count(values[0])==4,"Different reward snapshots")
        count,word=values[0]
        check(type(count) is int and 0<=count<=255 and type(word) is int and 0<=word<2**32,
              "Out-of-range reward")
        if first is None:
            first=tick,count
            check(not word&128,"Cage already owned at entry")
        else:
            check(tick==previous+1,"Missing reward tick")
        if change is None and word&128:
            change=tick
        if allow_second and word&256 and second is None:
            check(change is not None and change<tick,"Second rescue before the first")
            second=tick
        check(bool(word&128)==(change is not None) and
              (not allow_second or bool(word&256)==(second is not None)) and
              count==(first[1]+int(change is not None)+int(second is not None))%256,
              "Counter, ownership or repeat award disagrees")
        previous=tick
    check(change is not None and first[0]+30<=change<=previous-30,"Missing sustained cage award")
    result=dict(seats=4,key=840,grant=change,before=first[1],after=(first[1]+1)%256,confirmed_until=previous)
    if second is not None:
        check(second<=previous-30,"Insufficient second grant readback")
        result.update(second=second,final=count)
    return result


def grille_motion(path,opening,crossed,finished):
    """Measure the actual translating grille separately from its AI and bit."""
    positions={}
    with path.open(encoding="ascii") as source:
        for line in source:
            if not line.startswith("WORLD "):
                continue
            row=line.split()
            tick=int(row[1])
            if not opening<=tick<=finished:
                continue
            check(row[5]=="0" and tick not in positions,"Partial or repeated host frame")
            gate,=[v.split(",") for v in row[6:] if v.startswith("77,")]
            check(gate[1:3]==["Cage","SUN_Grille_Cage"] and int(gate[3])&7==6,
                  "Incorrect or inactive grille")
            x,y,z=map(float,gate[6:9])
            check(math.isfinite(x) and abs(y-CAGE_GRILLE[1])<.05 and
                  abs(z-CAGE_GRILLE[2])<.05,"Grille moved off its track")
            positions[tick]=x
    check(list(positions)==list(range(opening,finished+1)) and opening<crossed<=finished,
          "Incomplete grille motion")
    check(abs(positions[opening]-CAGE_GRILLE[0])<.1 and
          positions[crossed]-positions[opening]>2.4 and
          all(0<=positions[t+1]-positions[t]<.08 for t in range(opening,finished)),
          "No continuous grille opening under the player")
    return round(positions[finished]-positions[opening],3)


def lum_contact(lines,tick,seat):
    """A grant in CELLS cannot by itself identify which player touched it."""
    records=[line.split() for line in lines]
    key=["Learn_10",str(tick),"81"]
    check(records.count(["YELLOW",*key,"3","5","4"])==1 and
          records.count(["KEYBIT","1399","43","0",str(LUM_BIT)])==1 and
          [r[4:] for r in records if r[:4]==["CONTACT",*key]]==
          [["1",str(seat),"1","1","0","1"]],"No unique native Lum 81 contact")


def fixed_lum_contacts(lines,observations):
    """Reconcile every P2 contact with its native key and four peer receipts."""
    events=[line.split() for line in lines if line.startswith(("YELLOW ","CONTACT ","KEYBIT "))]
    hits={}
    previous=0
    for tick in sorted(observations):
        count,word,_=observations[tick]
        if word!=previous:
            added=word^previous
            actor=next((a for a,key in LEARN_LUM_KEYS.items() if added==1<<((key-1)%32)),None)
            check(actor and actor not in hits and bool(word&added) and (hits or actor==81),
                  "Unexpected Lum ownership change")
            hits[actor]=tick
            n=len(hits)
            expected=[f"YELLOW Learn_10 {tick} {actor} 3 {6-n} {5-n}",
                      f"CONTACT Learn_10 {tick} {actor} 1 2 1 {n} 0 {n}",
                      f"KEYBIT {LEARN_LUM_KEYS[actor]} 43 {previous} {word}"]
            check(events[:3]==[row.split() for row in expected],"Native Lum contact mismatch")
            del events[:3]
        check(count==(len(hits)-1)%256,"Incorrect shared Lum ordinal")
        previous=word
    check(hits and not events,"Missing or duplicate Lum receipt")
    return hits


def verify_fixed_lums(folder):
    """Report actual live acquisitions separately from later durable captures."""
    from net.checkpoints import weighted_items
    from net.progress import _load
    from qa.checkpoint_live import world_fields
    proof=verify_lum(folder)
    log,=folder.glob("*.credit.log")
    hits=fixed_lum_contacts(log.read_text().splitlines(),read_receipts(folder/"lum.jsonl"))
    check(hits[81]==proof["lum"]["hit"],"Cage Lum timestamp differs")
    path,=folder.glob("campaign.json.*.osc")
    saved=_load(path,"Learn_10")
    check(saved is not None,"Invalid campaign checkpoint")
    tick,_,state,_=saved
    fields=world_fields(state)
    word=int.from_bytes(fields["42[43]"][-1],"little")
    ordinal=int.from_bytes(fields[45][-1],"little")
    weights=weighted_items(state)
    persisted={a for a,key in LEARN_LUM_KEYS.items() if word & (1<<((key-1)%32))}
    check(ordinal==(len(persisted)-1)%256 and persisted=={a for a in hits if hits[a]<=tick} and
          {((a,9,13 if a==81 else 19),1) for a in persisted}==weights,
          "Checkpoint Lum keys or weights differ")
    return dict(p2_contacts=hits,missing=sorted(LEARN_LUM_KEYS.keys()-hits.keys()),
                checkpoint=tick,saved=sorted(persisted))


def verify_lower(folder):
    """One P2 run through both guides, the Lum, the grille and the lower channel."""
    rescue=verify_p2_rescue(folder)
    proof=verify_lum(folder)
    guides=verify_guides(folder)
    lum=proof["lum"]
    check(len(guides)>=2 and lum.get("opening") and
          guides[0]["release"]<rescue["host"]["grant"]<guides[1]["release"]<=lum["hit"]<=lum["opening"],
          "Missing ordered first rescue, guide and Lum")
    trace,=folder.glob("*.trace")
    edges=[r.split() for r in trace.read_text().splitlines() if r.startswith("EDGE ")]
    for actor in ("81 9 13 0 3 2","80 3 41 0 2 5"):
        check(edges.count(["EDGE",str(lum["hit"]),"Learn_10",*actor.split()])==1,
              "Missing native Lum or controller edge")
    lum_contact(trace.with_suffix(".credit.log").read_text().splitlines(),lum["hit"],2)
    with (folder/"frames.jsonl").open(encoding="ascii") as source:
        frames=list(map(json.loads,source))
    crossed=gate_passage(frames,1,lum["opening"],lum["grille"])
    world,=folder.glob("*.world.log")
    travel=grille_motion(world,lum["opening"],crossed,lum["grille"])
    anchor=SecondRoute.path[1][1]
    previous=frames[crossed-1][3][1]
    for tick,level,scene,xyz,held,sent in frames[crossed:]:
        pos=xyz[1]
        check(level=="learn_10" and not scene and math.dist(previous,pos)<1,
              "Interrupted lower-channel traversal")
        if tick>lum["grille"] and held[1]&15 and math.dist(pos,anchor)<8:
            return dict(**proof,guides=guides,crossed=crossed,travel=travel,lower=tick)
        previous=pos
    raise RuntimeError("No independent P2 motion into the lower channel")


def ledge_grab(states,tick,clip):
    """Match the approach, snap to edge, hanging and landing sequence."""
    if (states.get(tick)!=(0,clip) or states.get(tick+1)!=(0,clip)
            or states.get(tick+2)!=(0,20)):
        return False
    for t in range(tick+3,tick+43):
        if t not in states:
            return False
        if states[t]==(4,28):
            if not all(states.get(k)==(4,28) for k in range(t,t+5)):
                return False
            for k in range(t+5,t+80):
                flags=states.get(k,(None,))[0]
                if flags!=4:
                    return all(states.get(j,(None,))[0]==1 for j in range(k,k+3))
    return False


def south_grab(states,tick):
    return ledge_grab(states,tick,22)


def river_passage(frames, movement, start, goals):
    """Match the clone's pre-step position to the preceding shared frame."""
    crossings={}
    expected=start
    generation=None
    stable=0
    states={}
    snap=None
    bank_snap=None
    for row in movement:
        if not row or row[0]!="MOVE1" or row[2]!="2" or int(row[1])<start:
            continue
        tick=int(row[1])
        check(tick==expected and 1<tick<=len(frames),"Missing P2 river step")
        expected+=1
        if generation is None:
            generation=int(row[3])
        check(generation>0 and int(row[3])==generation and row[4]=="Learn_10",
              "Changed river actor")
        n,level,scene,xyz,held,_=frames[tick-1]
        pos=list(map(float,row[11:]))
        name,target,radius=goals[len(crossings)]
        check(n==tick and level=="learn_10" and not scene and len(pos)==3 and
              pos==frames[tick-2][3][1] and int(row[5])==int(row[7])==held[1],
              "Unmatched P2 river step")
        states[tick]=int(row[9]),int(row[10])>>16
        step=math.dist(pos,xyz[1])
        if not step<2:
            # The ledge animation can snap horizontally onto the grab
            # point. Validate the following animation before accepting it.
            check(step<2.6 and abs(pos[2]-xyz[1][2])<.01,
                  "Discontinuous P2 river step")
            if name=="bridge" and bank_snap is None and states[tick]==(0,82):
                check(math.dist(pos,(-85.5,284.83,-25.39))<.8 and
                      math.dist(xyz[1],(-83.22,284.73,-25.39))<.8,
                      "Unexpected lower bank snap")
                bank_snap=tick,82
            elif name in ("river_end","north_shelf") and bank_snap is None and states[tick]==(0,81):
                check(math.dist(pos,(-95,222,-2.9))<1.5 and
                      math.dist(xyz[1],(-93.45,223.85,-2.9))<1.5,
                      "Unexpected north bank snap")
                bank_snap=tick,81
            else:
                check(name=="south_shelf" and snap is None and math.dist(xyz[1],target)<4.5,
                      "Discontinuous P2 river step")
                snap=tick
        if int(row[9])==1 and math.dist(pos,target)<radius:
            stable+=1
        else:
            stable=0
        if stable==3:
            if bank_snap is not None:
                check(ledge_grab(states,*bank_snap),"Unverified bank grab")
                bank_snap=None
            if name=="south_shelf" and snap is not None:
                check(south_grab(states,snap),"Unverified south ledge grab")
            crossings[name]=tick-2
            stable=0
            if len(crossings)==len(goals):
                return crossings
    raise RuntimeError("Missing grounded river waypoint: "+goals[len(crossings)][0])


def verify_river(folder,*,tunnel=False):
    proof=verify_lower(folder)
    check(not json.loads((folder/"traversal.json").read_text()).get("camera_bypass"),
          "Diagnostic camera bypass")
    with (folder/"frames.jsonl").open(encoding="ascii") as source:
        frames=list(map(json.loads,source))
    # The character can jump past the waterfall marker without stopping.
    # Require sustained ground contact before and beyond it instead.
    required={"bridge","upper_bank","upstream","river_end"}
    if tunnel:
        required.update(("north_shelf","south_shelf","tunnel","south_turn","slope_exit"))
    else:
        required.add("far_bank")
    path=SecondRoute.tunnel if tunnel else SecondRoute.ledges
    goals=[g for g in path if g[0] in required]
    check(len(goals)==len(required),"Missing river route definition")
    log,=folder.glob("*.movement.log")
    with log.open() as stream:
        proof["grounded"]=river_passage(frames,map(str.split,stream),proof["lower"],goals)
    return proof


def check_guide_guest(status,guides):
    """Require an isolated P2 approach, native start and motion after voting."""
    check([g["actor"] for g in guides]==[54,79,63],"Missing third guide")
    start=status["start_frame"]
    check(start and guides[1]["release"]<start<guides[2]["release"],
          "Third guide did not start in order")
    nearby=[s for s in status["seats"] if s["in_range"] is not None]
    check(len(nearby)==1 and nearby[0]["seat"]==2 and nearby[0]["owner"]>0
          and nearby[0]["in_range"]<=start,"Ambiguous third guide activation")
    check(guides[2]["movement"] and guides[2]["movement"]>guides[2]["release"],
          "No P2 control after third guide")
    return dict(seat=2,owner=nearby[0]["owner"],first_near=nearby[0]["in_range"],
                start=start,release=guides[2]["release"],movement=guides[2]["movement"])


def guide_flight(world,frame,first_prompt):
    """Measure actor 63 on the exact native 2 -> 3 transition."""
    start,level,scene,players=frame[:4]
    check(level=="learn_10" and not scene and 0<start<first_prompt,"Invalid launch frame")
    flight=[]
    for line in world:
        if not line.startswith("WORLD "):
            continue
        tick=int(line.split(" ",2)[1])
        if tick<start or tick>first_prompt:
            continue
        check(tick==start+len(flight),"Missing or repeated flight frame")
        guides=[item.split(",") for item in line.split() if item.startswith("63,")]
        check(len(guides)==1 and guides[0][1:3]==["murfy","SDZ_MurfyAOJ"] and
              len(guides[0])==9,"Unexpected launch actor")
        pos=tuple(map(float,guides[0][-3:]))
        check(not flight or math.dist(pos,flight[-1])<1.,"Discontinuous guide flight")
        flight.append(pos)
    check(len(flight)==first_prompt-start+1,"Missing flight frame")
    to_host,to_guest=(math.dist(flight[0],player) for player in players[:2])
    check(math.isfinite(to_host) and math.isfinite(to_guest),"Invalid guide position")
    return dict(to_host=round(to_host,3),to_guest=round(to_guest,3),
                arrival=round(math.dist(flight[-1],players[1]),3),
                prompt_delay=first_prompt-start)


def verify_guide_guest(folder,*,check_flight=False):
    from campaign.check_guide import recorded
    result=verify_river(folder,tunnel=True)
    review=recorded(folder,required=(54,79,63),check_approach=True)
    check(not review["unshared_prompts"],"Unshared local prompt")
    result["third_guide"]=check_guide_guest(review["approach"],result["guides"])
    if check_flight:
        start=result["third_guide"]["start"]
        with (folder/"frames.jsonl").open() as source:
            frame=next(row for row in map(json.loads,source) if row[0]==start)
        world,=folder.glob("*.world.log")
        with world.open() as source:
            flight=guide_flight(source,frame,review["guides"][2]["begin"])
        check(flight["to_host"]<=16 and flight["to_guest"]>20 and
              flight["arrival"]<=8 and flight["prompt_delay"]<=540,
              "Unexpected guest guide flight")
        result["flight"]=flight
    return result


def shaft_attempt(folder,release,owner):
    """Audit the guest's jump inputs in the shaft without claiming a climb."""
    movement,=folder.glob("*.movement.log")
    previous=last=None
    jumps=[]
    high=None
    with movement.open() as stream:
        for row in map(str.split,stream):
            if row[0]!="MOVE1" or row[2]!="2" or int(row[1])<=release:
                continue
            tick=int(row[1])
            check(int(row[3])==owner and row[4]=="Learn_10","Changed shaft actor")
            point=tuple(map(float,row[11:]))
            if math.dist(point[:2],(21.458,151.879))>1.5:
                previous=last=None
                continue
            check(last is None or tick==last+1,"Missing shaft step")
            held=int(row[7])&JUMP
            if held and previous==0:
                jumps.append(tick)
            high=point[2] if high is None else max(high,point[2])
            previous,last=held,tick
    check(jumps,"No observed jump presses in shaft")
    return dict(first=jumps[0],last=jumps[-1],presses=len(jumps),peak=round(high,3))


def shaft_contacts(rows,release,owner):
    """Match the native controller's paired writes to the guest who entered."""
    events=[]
    active=False
    last=release
    for row in rows:
        if not row or row[0]!="SHAFT":
            continue
        tick,seat,generation,before,after,reads,flag=map(int,row[1:])
        check(tick>last and seat==2 and generation==owner and reads>0,
              "Ambiguous shaft ownership")
        check(before==(2 if active else 1) and after in (1,2) and flag==after-1,
              "Unpaired shaft flag")
        if before!=after:
            events.append((tick,flag))
        active=after==2
        last=tick
    check(events,"No native P2 shaft entry")
    return events


def verify_shaft(folder):
    proof=verify_guide_guest(folder)
    guide=proof["third_guide"]
    release,owner=guide["release"],guide["owner"]
    log,=folder.glob("*.interaction.log")
    with log.open() as stream:
        events=shaft_contacts(map(str.split,stream),release,owner)
    proof["shaft"]=shaft_attempt(folder,release,owner)
    proof["shaft"]["contacts"]=events
    return proof


def shaft_alignment(tick,before,after,states,writes):
    """A native wall grab reorients horizontally before the next jump."""
    # Contact may start in the falling animation or two ticks earlier,
    # with a pair of clip 8 samples before the same stationary hang.
    falling=states.get(tick)==(0,6,0) and states.get(tick+1)==(0,0,0)
    reaching=([states.get(i) for i in range(tick-2,tick+2)]==
              [(0,6,0),(0,0,0),(0,8,0),(0,8,0)])
    return (writes.get(tick-1)==1 and 19<before[2]<21.4 and
            abs(after[2]-before[2])<.01 and math.dist(before,after)<1.8 and
            (falling or reaching) and
            all(states.get(k)==(0,20,0) for k in range(tick+2,tick+10)) and
            any(states.get(k)==(0,20,JUMP) and states.get(k+1)==(0,4,JUMP)
                for k in range(tick+10,tick+20)))


def shaft_landing(frames,rows,events,owner):
    """Prove the ascent with host inputs, shared positions and stable feet."""
    first=expected=events[0][0]
    writes=dict(events)
    rows=[row for row in rows if row and row[0]=="MOVE1" and row[2]=="2"
          and int(row[1])>=first]
    states={int(r[1]):(int(r[9]),int(r[10])>>16,int(r[7])) for r in rows}
    held=grounded=presses=0
    active=False
    for row in rows:
        tick=int(row[1])
        check(tick==expected and 1<tick<=len(frames) and int(row[3])==owner
              and row[4]=="Learn_10","Changed or missing shaft actor")
        expected+=1
        n,level,scene,xyz,keys,_=frames[tick-1]
        pos=list(map(float,row[11:]))
        check(n==tick and level=="learn_10" and not scene and
              int(row[5])==int(row[7])==keys[1] and pos==frames[tick-2][3][1] and
              (math.dist(pos,xyz[1])<1.6 or shaft_alignment(tick,pos,xyz[1],states,writes)),
              "Unmatched shaft movement")
        if tick==first:
            check(math.dist(pos,(21.46,151.88,-8.29))<5,"Missing shaft approach")
        active=writes.get(tick,active)
        if active and keys[1]&JUMP and not held&JUMP:
            presses+=1
        held=keys[1]
        check(math.dist(pos[:2],(21.46,151.88))<6,"Left the shaft before landing")
        grounded=grounded+1 if int(row[9])==1 and pos[2]>=21.4 and not active else 0
        if grounded==3:
            check(presses>=2,"Missing wall jump inputs")
            return dict(start=first,landing=tick-2,presses=presses,height=round(pos[2],3))
    raise RuntimeError("No stable upper landing")


def verify_climb(folder):
    proof=verify_shaft(folder)
    log,=folder.glob("*.movement.log")
    frames=[json.loads(line) for line in (folder/"frames.jsonl").read_text().splitlines()]
    with log.open() as stream:
        proof["climb"]=shaft_landing(frames,map(str.split,stream),
                                      proof["shaft"]["contacts"],proof["third_guide"]["owner"])
    return proof


def verify_second(folder):
    from qa.first_cage import verify_capture
    proof=verify_lum(folder)
    guides=verify_guides(folder)
    check(len(guides)==3,"Missing downstream guide")
    cage=verify_capture(folder,actor=64)
    with (folder/"rewards.jsonl").open(encoding="ascii") as source:
        shared=reward_receipt(source,allow_second=True)
    gate=proof["lum"]["grille"]
    seat=proof["cage"]["seat"]-1
    check(gate and cage["seat"]==seat+1 and shared.get("second")==cage["grant"]
          and shared.get("final")==cage["count"],"Missing independent second grant")
    check(guides[0]["release"]<shared["grant"]<guides[1]["release"]<=proof["lum"]["hit"]
          <=gate<guides[2]["release"]<cage["grant"],"Out-of-order progression")
    with (folder/"frames.jsonl").open(encoding="ascii") as source:
        frames=[json.loads(line) for line in source]
    crossed=gate_passage(frames,seat,proof["lum"]["opening"],guides[2]["release"])
    check(any(math.dist(f[3][seat],SECOND_CAGE)<11 and f[4][seat]&FIRE
              for f in frames[guides[2]["release"]:cage["grant"]]),"No attack at cage 64")
    return dict(**proof,guides=guides,crossed=crossed,second=cage,shared=shared)


def verify_upper(folder):
    """Prove the two rescues and the earned upper checkpoint on one visit."""
    from qa.marker_receipt import verify as marker
    result=verify_second(folder)
    landing=verify_climb(folder)
    saved=marker(folder)
    check(saved["level"]=="Learn_10" and saved["mask"]==15 and
          saved["trigger"]==dict(actor=65,seat=2,after_restore=False) and
          saved["registered_world"],"Missing native upper checkpoint")
    release=landing["third_guide"]["release"]
    climb=landing["climb"]
    check(release<climb["start"]<climb["landing"]<=saved["checkpoint"]<
          result["second"]["grant"],"Out-of-order upper rescue")
    # Tie the simulated guest camera to the native movement matrix. Check
    # both the approach and the departure, not just one isolated packet.
    log,=folder.glob("*.heading.log")
    axes=[]
    for line in log.read_text().splitlines():
        row=line.split()
        if row[2]!="2" or int(row[1])<=release or not int(row[5])&15:
            continue
        check(len(row)==11 and row[0]=="HEADING1" and row[4]=="Learn_10" and
              int(row[3])==landing["third_guide"]["owner"] and
              int(row[6])>0 and int(row[7])>0 and int(row[8])==16385 and
              math.dist(tuple(map(float,row[9:])),(0,1))<.0005,
              "Unexpected guest camera basis")
        axes.append(int(row[1]))
    check(axes and min(axes)<climb["start"] and max(axes)>saved["checkpoint"],
          "Missing P2 camera samples around climb")
    return dict(first=result["cage"],lum=result["lum"],climb=climb,marker=saved,
                camera_samples=len(axes),second=result["second"],shared=result["shared"])


def gate_passage(frames,seat,gate,end):
    """Require motion through the local grille opening, not a sector reset."""
    prior=None
    for tick,level,scene,xyz,held,sent in frames[max(0,gate-2):end]:
        p=xyz[seat]
        if scene or level!="learn_10" or math.dist(p[:2],CAGE_GRILLE[:2])>=2.4:
            prior=None
            continue
        if prior and math.dist(prior,p)>1:
            prior=None
        if prior is None and p[2]>=CAGE_GRILLE[2]-.1:
            prior=p
        elif prior is not None and tick>=gate and p[2]<CAGE_GRILLE[2]-2:
            return tick
        elif prior is not None:
            prior=p
    raise RuntimeError("No continuous descent through the grille")


if __name__=="__main__":
    cli=argparse.ArgumentParser(description=__doc__)
    mode=cli.add_mutually_exclusive_group(required=True)
    mode.add_argument("--review",type=Path)
    mode.add_argument("--landmarks",action="store_true")
    mode.add_argument("--verify",type=Path)
    mode.add_argument("--tutorial",type=Path)
    mode.add_argument("--reward",type=Path)
    mode.add_argument("--verify-p2",type=Path,help="Verify guide, P2 hit and four-seat grant together")
    mode.add_argument("--verify-lum",type=Path,help="Verify Lum 81 after the native cage grant")
    mode.add_argument("--fixed-lums",type=Path,help="Report verified P2 yellow Lum contacts and saved keys")
    mode.add_argument("--verify-guides",type=Path,help="Verify native guide releases and four votes per page")
    mode.add_argument("--guide-votes",type=Path,help="Verify guide releases and votes without claiming movement")
    mode.add_argument("--verify-lower",type=Path,help="Verify P2 Lum contact, moving grille and lower entry")
    mode.add_argument("--verify-river",type=Path,help="Check P2 inputs and landings through the far bank")
    mode.add_argument("--verify-tunnel",type=Path,help="Check the north and south landings and passage through the tunnel")
    mode.add_argument("--verify-guide-guest",type=Path,help="Check an isolated P2 approach to the third guide")
    mode.add_argument("--verify-guide-flight",type=Path,help="Also require a short flight near P2")
    mode.add_argument("--shaft-attempt",type=Path,help="Measure native jump attempts after guide release")
    mode.add_argument("--verify-shaft",type=Path,help="Check P2 contact and climbing flag after the third guide")
    mode.add_argument("--verify-climb",type=Path,help="Require continuous guest ascent and upper landing")
    mode.add_argument("--verify-second",type=Path,help="Verify both rescues and grille traversal")
    mode.add_argument("--verify-upper",type=Path,help="Check P2 camera, ascent, native checkpoint and both rescues")
    mode.add_argument("--record",action="store_true")
    cli.add_argument("--follow",action="store_true",help="Mirror P1 inputs on the other three seats")
    cli.add_argument("--p2-rescue",action="store_true",
                     help="P1 through guide, then only P2 approaches and fires")
    cli.add_argument("--cage-lum",action="store_true",help="Continue a verified entry toward Lum 81")
    cli.add_argument("--second-cage",action="store_true",help="Continue past Lum 81 and explore toward cage 64")
    cli.add_argument("--five-lums",action="store_true",help="Try all five pickups from a Learn_10 entry or first rescue")
    cli.add_argument("--long",action="store_true",help="Observe up to 6400 post-rescue frames and 33 idle hub frames")
    cli.add_argument("--camera-bypass",action="store_true",
                     help="Diagnostic only: steer P2 around the stationary V15 host camera")
    origin=cli.add_mutually_exclusive_group()
    origin.add_argument("--entry-from",type=Path,help="Resume a verified Learn_10 entry in a new private save")
    origin.add_argument("--resume-from",type=Path,help="Stage an earned first cage for --five-lums")
    cli.add_argument("--dialogue",action="store_true",help="Tap Space during the initial tutorial stop")
    args=cli.parse_args()
    if (args.resume_from or args.long) and not args.five_lums:
        cli.error("--resume-from and --long require --five-lums")
    if args.five_lums:
        if not args.record or not (args.entry_from or args.resume_from) or args.camera_bypass or args.follow:
            cli.error("--five-lums requires --record with --entry-from or --resume-from and independent controls")
        args.dialogue=args.p2_rescue=args.second_cage=True
    if args.p2_rescue and (args.follow or not args.record):
        cli.error("--p2-rescue requires --record with independent controls")
    if (args.cage_lum or args.second_cage) and (args.follow or not args.record or not (args.entry_from or args.resume_from)):
        cli.error("Post-cage exploration requires a recorded entry or first rescue and independent controls")
    if args.camera_bypass and not args.p2_rescue:
        cli.error("--camera-bypass requires --p2-rescue")
    if args.record:
        root=ROOT/"buildlogs/evidence"
        root.mkdir(exist_ok=True,parents=True)
        folder=Path(tempfile.mkdtemp(prefix="five-lum-restored-" if args.resume_from else "traversal-",dir=root))
        print("Traversal evidence",folder,flush=True)
        asyncio.run(record(folder,args.follow,args.entry_from,args.dialogue,args.p2_rescue,args.cage_lum,
                           args.camera_bypass,args.second_cage,args.five_lums,args.resume_from,args.long))
    elif args.review:
        print(review(args.review))
    elif args.landmarks:
        landmarks()
    elif args.tutorial:
        print("PASS tutorial",verify_tutorial(args.tutorial))
    elif args.verify_p2:
        print("PASS P2 rescue",verify_p2_rescue(args.verify_p2))
    elif args.verify_lum:
        print("PASS cage Lum",verify_lum(args.verify_lum))
    elif args.fixed_lums:
        print("Fixed Lums",verify_fixed_lums(args.fixed_lums))
    elif args.verify_guides:
        print("PASS guide handoffs",verify_guides(args.verify_guides))
    elif args.guide_votes:
        print("PASS native guide votes",verify_guides(args.guide_votes,False))
    elif args.verify_lower:
        print("PASS lower entry",verify_lower(args.verify_lower))
    elif args.verify_river:
        print("PASS river",verify_river(args.verify_river))
    elif args.verify_tunnel:
        print("PASS tunnel",verify_river(args.verify_tunnel,tunnel=True))
    elif args.verify_guide_guest:
        print("PASS guest guide",verify_guide_guest(args.verify_guide_guest))
    elif args.verify_guide_flight:
        print("PASS guest guide flight",verify_guide_guest(args.verify_guide_flight,check_flight=True))
    elif args.shaft_attempt:
        guide=verify_guide_guest(args.shaft_attempt)["third_guide"]
        print("Observed shaft inputs",shaft_attempt(args.shaft_attempt,guide["release"],guide["owner"]))
    elif args.verify_shaft:
        print("PASS guest shaft contact",verify_shaft(args.verify_shaft)["shaft"])
    elif args.verify_climb:
        print("PASS upper landing",verify_climb(args.verify_climb)["climb"])
    elif args.verify_second:
        print("PASS second rescue",verify_second(args.verify_second))
    elif args.verify_upper:
        print("PASS upper route",json.dumps(verify_upper(args.verify_upper)))
    elif args.reward:
        with (args.reward/"rewards.jsonl").open(encoding="ascii") as rows:
            print("PASS first cage ownership",reward_receipt(rows))
    else:
        print("PASS early traversal",verify(args.verify))
