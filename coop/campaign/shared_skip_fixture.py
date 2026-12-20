"""Create shared_types.h in the native fixture working directory."""
from pathlib import Path
import sys


def readers(out):
    from campaign.ski_rescue_fixture import part
    ly="test_ly_rescue.c"
    text=part(ly,"enum {","static struct {\n    const char *szLevelName;")
    text+=part(ly,"static int actions[23]","static unsigned long oso_cut,")
    text+=part(ly,"static void actor(","static void edge(")
    text+=part("oso_poloc_dialogue.h","static const char *oso_poloc_field(","/* /e5:")
    text+=part("oso_ly_rescue.h","static AI_tdstMind *oso_ly_mind(","/* I2r1")
    text+=part("oso_mine_movie.h","static HIE_tdstSuperObject *oso_mine_movie_find(","static AI_tdstMind *oso_mine_movie_mind(")
    text+=part("oso_clark_movie.h","static int oso_clark_bit(","/* Mirror only")
    text+=part("oso_clark_movie.h","static AI_tdstNodeInterpret *oso_clark_nodes(","static float oso_clark_nearest_wp(")
    text+=part("oso_temple_movie.h","static int oso_tm_arg(","static int oso_tm_world_arg(")
    (out/"shared_types.h").write_text(text,encoding="utf-8")


if __name__ == "__main__":
    readers(Path(sys.argv[1]))
