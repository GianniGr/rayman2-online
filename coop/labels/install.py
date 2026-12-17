"""Install the remote-player label into a checkout with the native actor hooks."""
from pathlib import Path
import sys


def install(checkout):
    src = Path(checkout) / 'Rayman2.exe' / 'src'
    path = src / 'GAM' / 'GameEng.c'
    header = src / 'oso_labels.h'
    raw = path.read_bytes()
    source = raw.replace(b'\r\n', b'\n')
    include = b'void fn_vDisplayFix(void)\n{'
    draw = b'    GLI_xSendListToViewport(&g_stEngineStructure.stFixViewportAttr);'
    if header.exists() or source.count(draw) != 1 or source.count(include) != 1:
        raise SystemExit('Expected pinned GameEng.c without labels')
    source = source.replace(include, b'#include "../oso_labels.h"\n' + include)
    source = source.replace(draw, b'    if (!GetModuleHandleA("GliGL3vf.dll")) oso_draw_label();\n' + draw + b'\n    if (GetModuleHandleA("GliGL3vf.dll")) oso_draw_label();')
    header.write_bytes(Path(__file__).with_name(header.name).read_bytes())
    path.write_bytes(source.replace(b'\n', b'\r\n') if b'\r\n' in raw else source)


if __name__ == '__main__':
    install(sys.argv[1])
