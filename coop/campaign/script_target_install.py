"""Backport Torisutan/rayman2-pc-sdl efcf9971196b3e6362f698e795b36a718c966f85 (#21).

Remove this final installer and its call once the engine pin supplies both
guards and passes the same host and client script fixtures without this layer.
"""
from hashlib import sha256

UNIT = "AI/Operator.c"
BEFORE = "998408b25a98410fc8f4593b0b9472217acbf8d0690174b5eb92ef133db6de78"
AFTER = "7a05f1eb3e4ac00111cf0faa00ef52f1c99c84cbbdb5b09aebe15940e25f567f"


def edits():
    read = b"  hSuperObjPerso = (HIE_tdstSuperObject *)M_GetSetParam_p_stSupObjValue(&stValue);\n"
    yield read, b"""#ifdef RAYMAN2_FIX_BUGS
  /* BUGS.md #21 (efcf9971): Nobody has no engine object. */
  if (!M_GetSetParam_p_stEngineObjValue(&stValue)) {
      *hSuperObjPersoFound = NULL;
      return p_stTree;
  }
#endif
""" + read
    resolve = b"        p_stTree=fn_p_stOperatorGetPerso(hCurrentSuperObjPerso,p_stTree,&hNewCurrentSuperObjPerso);\n"
    yield resolve, resolve + b"""#ifdef RAYMAN2_FIX_BUGS
        if (!hNewCurrentSuperObjPerso) break; /* No actor to redirect. */
#endif
"""
    use = b"\tfn_vSetUltraOperatorPerso(hCurrentSuperObjPerso,hNewCurrentSuperObjPerso);\n"
    yield use, b"""#ifdef RAYMAN2_FIX_BUGS
    /* BUGS.md #21 (efcf9971): check the final co-op target before dispatch. */
    if (!hNewCurrentSuperObjPerso) {
        M_Full_GetSetParam_Integer(p_stValue, 0);
        return fn_p_stSkipThisArgument(p_stTree);
    }
#endif
""" + use


def operator(raw, reverse=False):
    source, target = (AFTER, BEFORE) if reverse else (BEFORE, AFTER)
    if sha256(raw).hexdigest() != source:
        raise ValueError("Unexpected input " + UNIT)
    for old, new in edits():
        if reverse:
            old, new = new, old
        if raw.count(old) != 1:
            raise ValueError("Unexpected script guard anchor: " + UNIT)
        raw = raw.replace(old, new)
    if sha256(raw).hexdigest() != target:
        raise ValueError("Unexpected output " + UNIT)
    return raw


def install(src):
    path = src / UNIT
    path.write_bytes(operator(path.read_bytes()))
