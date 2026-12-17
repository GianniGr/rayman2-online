"""python -B -m campaign.ski_movie_fixture (MSVC x86 developer shell).

Use the typed Ly actors and production readers with the real ski ride.
No game objects or retail code are compiled or linked.
"""
from pathlib import Path
import subprocess
import tempfile

from campaign.ski_recovery_profiles import verify

HERE = Path(__file__).resolve().parent


def fixture():
    def part(file, start, end):
        source = (HERE/file).read_text(encoding="utf-8")
        i = source.index(start)
        return source[i:source.index(end, i+len(start))]

    ly = "test_ly_rescue.c"
    text = part(ly, "enum {", "static int oso_reflex(")
    text = text.replace("c[9]", "c[46]").replace("Bast_22", "Ski_60")
    text = text.replace("void *g_hMainActor,", "int eEngineMode; void *g_hMainActor,")
    text = text.replace('"Ski_60",a+1', '"Ski_60",1,a+1')
    text += part(ly, "static int oso_party_paused(", "int oso_world_cell_value(")
    text += part(ly, "static const char *fn_szFind", "static const char *level=")
    text += part(ly, "static void actor(", "static void edge(")
    text += part(ly, "static void link(", "static void node(")
    text += part("oso_poloc_dialogue.h", "static const char *oso_poloc_field(", "/* /e5:")
    text += part("oso_ly_rescue.h", "static HIE_tdstSuperObject *oso_ly_find", "/* I2r1")
    text += part("oso_ly_rescue.h", "static int oso_ly_text(", "static int oso_ly_cast(")
    text += part("oso_mine_movie.h", "static AI_tdstMind *oso_mine_movie_mind(", "static int oso_mine_movie_rule(")
    text += part("oso_clark_movie.h", "static int oso_clark_ready(", "static HIE_tdstSuperObject *oso_clark_ray(")
    text += part("oso_director.h", "static int oso_comport_id(AI_tdstScriptAI *table, void *value, unsigned long *id)\n{", "#ifndef OSO_DIRECTOR_TEST")
    return text


def main():
    verify()
    with tempfile.TemporaryDirectory() as tmp:
        work = Path(tmp)
        (work/"ski_types.h").write_text(fixture(), encoding="utf-8")
        with (work/"ski_votes.h").open("w", encoding="utf-8") as out:
            campaign = (HERE/"oso_campaign.h").read_text(encoding="utf-8")
            out.write(campaign[campaign.index("static unsigned long oso_last_campaign_tick;"):
                               campaign.index("static void oso_campaign_wipe(")])
            out.write(campaign[campaign.index("static int oso_same_audience("):
                               campaign.index("/* Submap suffixes")])
        subprocess.run(["cl", "/nologo", "/std:c11", "/W3", "/WX", "/utf-8",
                        "/D_CRT_SECURE_NO_WARNINGS", "/I.", str(HERE/"test_ski_movie.c")],
                       cwd=work, check=True)
        subprocess.run([str(work/"test_ski_movie.exe")], cwd=work, check=True)


if __name__ == "__main__":
    main()
