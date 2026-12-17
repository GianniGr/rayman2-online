"""Read the installed PC Helic_30 cinematic controllers, without launching a game.

python -B -m campaign.check_guardian_outro
Only the captured native scene and EXIT can establish a live departure.
"""
import json
from pathlib import Path
import struct

from campaign.guardian_progress import LANDMARKS
from qa.grapple_script import ROOT, matches, read_level, require
from targeting.check_guardian import KNOWN, NAME, DESTINATION, cinematic_exit


def verify(data, destination):
    cinematic_exit(data,destination)
    # Distinguish the two OLD_THX actors and their two matching pairs
    # of camera and scripted hero. Neither has a direct World exit rule.
    for slot,standard,family,model,identity in (
        (24,0x4e4d,15,19,b"NIK_SUN_CamAnim_THX"),
        (25,0x5e6d,16,20,b"NIK_OLD_THX"),
        (27,0x65dd,18,22,b"NIK_Ray_Helic30"),
        (28,0x7235,19,23,b"STN_Cam_Distance"),
        (29,0x75a9,20,24,b"STN_fleche_helpeuse"),
        (30,0x7a65,16,20,b"NIK_OLD_THX_Helic30D"),
        (31,0x7c61,18,22,b"NIK_Ray_Helic30D"),
        (32,0x7e55,15,19,b"NIK_SUN_CamAnim_THX_Helic30D")):
        require(struct.unpack_from("<III",data,standard)==(family,model,slot-1) and
                data.startswith(identity+b"\0",standard+80),f"Unexpected cinematic actor {slot}")
    for label,offset in (("arrow",0x5c518),("shaft",0x5beb0),("controller",0x55574)):
        position=struct.unpack_from("<fff",data,offset)
        require(tuple(round(v,3) for v in position)==LANDMARKS[label],f"Wrong {label} position")
    # StandardGame's owning engine object leads to the brain, the shared
    # script table and the instance-specific DSG buffer.
    for offset,value in (
        (0x5d21,0x7e55ea8),(0x5f89,0x790dbe8),(0x6e65b,0x790dc00),
        (0x7919,0x7e579f0),(0x7ad1,0x791bf00),(0x7c973,0x790dc00),
        (0x6e673,0x7910430),(0x70ea3,0x7910444),(0x70ea7,9),
        (0x6fe5f,0x79190f8),(0x7c98f,0x791d0c4),
        (0x6f6e7,88),(0x6f6eb,8),(0x6f6f7,92),(0x6f717,100)):
        require(struct.unpack_from("<I",data,offset)[0]==value,f"Unexpected reference at {offset:#x}")
    for buffer,first_actor,controller,actor in ((0x79b6b,0x7aabf6c,0x7aac05c,0x7ab2824),
                                                (0x7db37,0x7aac260,0x7ab30d4,0x7ab317c)):
        require(struct.unpack_from("<I",data,buffer+8)[0]==first_actor and
                struct.unpack_from("<IIII",data,buffer+88)==(0,controller,0x21515a0,actor),
                "Wrong cinematic actor bindings")
    # The upper scene also lists a cutscene guardian ahead of its camera.
    require(struct.unpack_from("<I",data,0x7db37+12)[0]==0x7ab3238,"Wrong upper camera")
    matches(data,0x71517,(0,0),(1,50),(11,1),(0,8))
    matches(data,0x715b7,(0,9),(4,88),(12,1),(4,69),(28,0x7910480))
    matches(data,0x7692b,(4,88),(12,1),(4,69),(28,0x7910468),
            (0,9),(4,88),(12,1),(4,69),(28,0x7910450))


if __name__=="__main__":
    settings=json.loads((ROOT/"patched/local.json").read_text(encoding="utf-8-sig"))
    levels=Path(settings["gog"]).parent/"Data/World/Levels"
    verify(read_level(levels,NAME,KNOWN),read_level(levels,DESTINATION,KNOWN))
    print("Verified separate upper and lower controllers, camera bindings and Poloc_30 script")
