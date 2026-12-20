"""Install after temple_movie_install. Observe evaluated operands in both builds."""
from pathlib import Path


def overlay(src, *, learn_only=False):
    edits = {}
    def after(unit, marker, callback):
        path = src / "AI" / (unit + ".c")
        raw = edits.setdefault(path, path.read_bytes())
        key = marker.encode("ascii")
        if raw.count(key) != 1 or callback.encode("ascii") in raw:
            raise ValueError(f"{path}: missing or duplicate {marker}")
        pos = raw.index(key)
        line = raw[raw.rfind(b"\n", 0, pos)+1:pos]
        prefix = line[:len(line)-len(line.lstrip())]
        nl = b"\r\n" if raw.startswith(b"\r\n", pos+len(key)) else b"\n"
        edits[path] = raw.replace(key, key+nl+prefix+callback.encode("ascii"))

    if not learn_only:
        vulca(src, edits, after)
    learn(src, edits, after)
    return edits


def vulca(src, edits, after):
    header = src / "oso_vulca_movie.h"
    if header.exists():
        raise ValueError(f"Existing {header}")
    edits[header] = Path(__file__).with_name(header.name).read_bytes()
    after("Function", "oso_tm_range(p_SuperObjPerso,hNewSuperObjPerso,p_stValue->uParam.p_stEngObjValue,p_stTree,xReal); }",
          "{ extern float oso_vulca_range(void *,void *,void *,void *,float); "
          "xReal=oso_vulca_range(p_SuperObjPerso,hNewSuperObjPerso,p_stValue->uParam.p_stEngObjValue,p_stTree,xReal); }")
    after("Intell", "oso_axel_ref(p_SuperObjPerso,p_stTree,M_GetSetParam_p_stEngineObjValue(p_stValue)); }",
          "{ extern void *oso_vulca_ref(void *,void *,void *); "
          "M_GetSetParam_p_stEngineObjValue(p_stValue)="
          "oso_vulca_ref(p_SuperObjPerso,p_stTree,M_GetSetParam_p_stEngineObjValue(p_stValue)); }")
    after("Procedur", "oso_tm_active(p_SuperObjPerso,p_stTree,p_stActivateObject); }",
          "{ extern void oso_vulca_active(void *,void *,void *); "
          "oso_vulca_active(p_SuperObjPerso,p_stTree,p_stActivateObject); }")
    after("Cond", "pressed=oso_tm_button(p_SuperObjPerso,hHandle,p_stTree,pressed); }",
          "{ extern long oso_vulca_button(void *,void *,void *,long); "
          "pressed=oso_vulca_button(p_SuperObjPerso,hHandle,p_stTree,pressed); }")
    after("Intell", "oso_tm_event(p_SuperObjPerso,p_stTree,M_GetSetParam_lValue(p_stValue));",
          "{ extern void oso_vulca_event(void *,void *,long); "
          "oso_vulca_event(p_SuperObjPerso,p_stTree,M_GetSetParam_lValue(p_stValue)); }")
    after("Procedur", "oso_tm_max(p_SuperObjPerso,p_stTree,oso_object,ucValue,0); }",
          "{ extern void oso_vulca_signal(void *,void *,void *,unsigned); "
          "oso_vulca_signal(p_SuperObjPerso,p_stTree,oso_object,ucValue); }")


def learn(src, edits, after):
    # Learn #51 shares the OLD_THX interpreter sites, but approaches on
    # ground via I5. Observe the actual C27 result without replacing it.
    header = src / "oso_learn_movie.h"
    if header.exists():
        raise ValueError(f"Existing {header}")
    edits[header] = Path(__file__).with_name(header.name).read_bytes()
    after("Function", "oso_vulca_range(p_SuperObjPerso,hNewSuperObjPerso,p_stValue->uParam.p_stEngObjValue,p_stTree,xReal); }",
          "{ extern void oso_lm_range(void *,void *,void *,void *,float); "
          "oso_lm_range(p_SuperObjPerso,hNewSuperObjPerso,p_stValue->uParam.p_stEngObjValue,p_stTree,xReal); }")
    after("Cond", "*p_lValue=(long)((ulSurfState & C_WOT_ulGround)==C_WOT_ulGround);",
          "{ extern void oso_lm_ground(void *,void *,void *,long); "
          "oso_lm_ground(p_SuperObjPerso,hNewSuperObjPerso,p_stTree,*p_lValue); }")
    after("Cond", "pressed=oso_vulca_button(p_SuperObjPerso,hHandle,p_stTree,pressed); }",
          "{ extern long oso_lm_button(void *,void *,void *,long); "
          "pressed=oso_lm_button(p_SuperObjPerso,hHandle,p_stTree,pressed); }")
    after("Intell", "oso_vulca_event(p_SuperObjPerso,p_stTree,M_GetSetParam_lValue(p_stValue)); }",
          "{ extern void oso_lm_event(void *,void *,long); "
          "oso_lm_event(p_SuperObjPerso,p_stTree,M_GetSetParam_lValue(p_stValue)); }")
    after("Procedur", "oso_vulca_signal(p_SuperObjPerso,p_stTree,oso_object,ucValue); }",
          "{ extern void oso_lm_signal(void *,void *,void *,unsigned); "
          "oso_lm_signal(p_SuperObjPerso,p_stTree,oso_object,ucValue); }")
