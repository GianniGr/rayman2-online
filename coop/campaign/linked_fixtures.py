"""python -B -m campaign.linked_fixtures from an MSVC x86 developer shell.

These two standalone tests use PC-width pointers. Globox also verifies
installed level data and streams normalized signature fields over stdin.
"""
from pathlib import Path
import re
import struct
import subprocess
import tempfile

from campaign import clark_switch_profiles as clark
from campaign.glob_profiles import verify, levels, read_level, NAME, DIGESTS, SITES, FLOWER, ATTACK, node

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent


def fixture():
    # Borrow only the typed Ly fixture structs, setup helpers and actual
    # production readers. No source copy or game compilation required.
    def part(file,a,b):
        src=(ROOT/"campaign"/file).read_text(encoding="utf-8")
        return src[src.index(a):src.index(b,src.index(a)+len(a))]
    ly="test_ly_rescue.c"
    text=part(ly,"enum {","static int oso_reflex(")
    text=text.replace("a[51]","a[90]").replace("c[9]","c[46]").replace("Bast_22","GLob_10")
    text=text.replace("AI_tdstDsgMem *p_stDsgMem;","AI_tdstDsgMem *p_stDsgMem; void *p_stAIModel;")
    text=text.replace("unsigned ucHitPoints,","unsigned ucSaveHitPoints,ucHitPoints,")
    text=text.replace("void *p_stEngObjValue,*pComport;","void *p_stEngObjValue,*pComport,*p_stModel; char *szString;")
    text=text.replace("Brain *h_Brain;","Brain *h_Brain; void *h_StandardGame;")
    text=text.replace("    Std st;","    float x,z; struct Actor *hGlobalMatrix,*platform; "
                      "int ulTypeOfLinkedObject,complex,staged; Std st;")
    text+=part(ly,"static int oso_party_paused(","int oso_world_cell_value(")
    text+=part(ly,"static const char *fn_szFind","static int oso_seat(")
    text+=part(ly,"static void actor(","static void edge(")
    text+=part(ly,"static void link(","static void node(")
    text+=part("oso_poloc_dialogue.h","static const char *oso_poloc_field(","/* /e5:")
    text+=part("oso_ly_rescue.h","static HIE_tdstSuperObject *oso_ly_find","/* I2r1")
    text+=part("oso_ly_rescue.h","static int oso_ly_text(","static int oso_ly_cast(")
    text+=part("oso_mine_movie.h","static AI_tdstMind *oso_mine_movie_mind(","static int oso_mine_movie_rule(")
    eligible=part("oso_director.h","static unsigned oso_campaign_live(","static unsigned oso_campaign_survivors(")
    eligible+=part("oso_morb_change.h","static HIE_tdstSuperObject *oso_morb_hero(","/* Function.c, DistanceToPerso")
    eligible+=part("../life/oso_life.h","void *oso_live_support(unsigned seat)\n{","/* Character scripts")
    eligible+=part("../combat/oso_combat_pool.h","typedef struct {","static uint64_t oso_shot_serial;")
    eligible+=part("../targeting/oso_bast_barrel.h","uint64_t oso_bast_barrel_serial(","#elif")
    eligible+=part("../targeting/oso_jano_contact.h","uint64_t oso_jano_contact_serial(","#elif")
    return text.replace("live=13,owner=4,","roster=13,").replace("return live;","return roster;"),eligible


def signatures():
    # Pipe just the typed signature fields into volatile fixture memory.
    # Drop absolute addresses. Don't store or invoke any retail instructions.
    d=read_level(levels(),NAME,DIGESTS)
    out=bytearray()
    starts=[start for sites in SITES.values() for _,_,start in sites]
    for start in [*starts,*FLOWER,*(offset for _,_,offset in ATTACK)]:
        while True:
            depth,tag,arg=node(d,start)
            if tag not in (0,1,2,3,4,5,9,11,12,13):
                arg=int(tag==23 and arg==0x1a22d8)
            out+=struct.pack("<BBI",depth,tag,arg)
            if not depth: break
            start+=8
    return bytes(out)


def fixture_helpers(src, movie=None):
    """Use the installed kit's readers, rather than a second mock decoder."""
    impact = (src/"combat/oso_impact.h").read_text(encoding="latin1")
    pieces = [impact[impact.index("typedef struct {"):impact.index("static OsoImpact *oso_impact_find")],
              "static OsoImpact oso_drop; static unsigned oso_drop_read; static unsigned long oso_drop_read_frame;"]
    cast = (src/"world/oso_teensie_animation.h").read_text(encoding="ascii")
    pieces.append(cast[cast.index("typedef struct {"):cast.index("static const OsoTeensieCast *oso_teensie_cast_site")])
    pieces.append(cast[cast.index("static unsigned oso_teensie_frames"):cast.index("/* PC state list order")])
    pieces.append(cast[cast.index("#define OSO_TEENSIE_HIDDEN"):cast.index("static unsigned oso_teensie_sample")])
    for name, functions in (
        ("interaction_policy", "oso_interaction_valid oso_guest_poll_frame"),
        ("credit_ledger", "oso_lum_mask oso_lum_next_mask oso_owned_key"),
        ("platform", "oso_read_int"),
        ("entities", "oso_name_char oso_coord oso_read_label oso_read_pos oso_parse_entity oso_decode_world"),
        ("poloc_dialogue", "oso_poloc_field"),
        ("ly_rescue", "oso_ly_find oso_ly_link oso_ly_value oso_ly_mind"),
        ("temple_movie", "oso_tm_rule oso_tm_ref oso_tm_arg"),
        ("morb_change", "oso_morb_hero"),
        ("clark_movie", "oso_clark_ray"),
        ("director", "oso_campaign_live"),
        ("pickups", "oso_barrel_rule"),
        ("impact", "oso_impact_find oso_report_current oso_impact_matches oso_switch_host oso_live_shooter "
                   "oso_switch_visible oso_impact_consume oso_native_operand"),
    ):
        folder = ("combat" if name == "impact" else
                  "world" if name in ("interaction_policy", "credit_ledger", "platform",
                                      "entities", "pickups") else "campaign")
        text = (src/folder/f"oso_{name}.h").read_text(encoding="latin1")
        for fn in functions.split():
            match, = re.findall(r"^(?:static |int )[^\n;]*\b" + fn + r"\([^;]+?\n\{.*?^\}", text, re.S | re.M)
            pieces.append(match)
    if movie is None:
        movie = read_level(levels(), clark.check_clark.NAME, clark.check_clark.KNOWN)
    # Only normalized selector fields, without relocations or executable trees.
    for phase, root, count in ((2, 0xa55f7, 69), (24, 0xad11f, 34)):
        pieces.append(f"static AI_tdstNodeInterpret site{phase}[]={{")
        for i in range(count):
            depth, tag, v = node(movie, root+8*i)
            if tag == 23 and v == 0x1a22d8:
                field = ".p_stEngObjValue=&ray.obj"
            else:
                field = f".lValue={v if tag in (0,1,2,3,4,11,12,13,37) else 0}"
            pieces.append(f"{{{tag},{depth},{{{field}}}}},")
        pieces.append("{8,0,{0}}};")
    return "\n".join(pieces)


def main():
    verify(levels())
    movie = read_level(levels(), clark.check_clark.NAME, clark.check_clark.KNOWN)
    clark.verify(movie)
    with tempfile.TemporaryDirectory() as tmp:
        work = Path(tmp)
        harness, eligibility = fixture()
        (work/"fixture.h").write_text(harness, encoding="utf-8")
        (work/"eligible.h").write_text(eligibility, encoding="utf-8")
        (work/"helpers.h").write_text(fixture_helpers(ROOT, movie), encoding="latin1")
        for name in ("test_glob", "test_clark_switch"):
            exe = work / (name + ".exe")
            options = ["/wd4505"] if name=="test_glob" else []
            subprocess.run(["cl", "/nologo", "/std:c11", "/W4", "/WX", "/utf-8",
                            *options, "/I.", str(HERE/(name+".c")), "/Fe:"+str(exe)],
                           cwd=work, check=True)
            subprocess.run([str(exe)], input=signatures() if name=="test_glob" else None,
                           cwd=work, check=True)


if __name__=="__main__":
    main()
