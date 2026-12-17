"""Install OSRI1 EVENT taps last in setup(root), after combat, action guards and P65.

Only the six interpreter/engine C sources are edited. The coordinator installs
the observer in GameEng's director and wires the visit, pair, edge and loss taps.
"""
from pathlib import Path


class _Source:
    """Match complete lines in the unmodified file. Preserve unrelated bytes."""

    def __init__(self, path):
        self.path = path
        data = path.read_bytes()
        if b"oso_ri_event" in data:
            raise ValueError(f"Existing OSRI1 taps in {path}")
        self.lines = data.splitlines(keepends=True)
        self.keys = [line.strip() for line in self.lines]
        self.inserts = {}

    def find(self, *lines, start=0, stop=None):
        keys = [line.encode("ascii") for line in lines]
        end = len(self.keys) if stop is None else stop
        sites = [i for i in range(start, end - len(keys) + 1)
                 if self.keys[i:i + len(keys)] == keys]
        if len(sites) != 1:
            raise ValueError(f"Missing or ambiguous OSRI1 hook in {self.path}: {lines!r}")
        return sites[0]

    def insert(self, line, code, *, before=False):
        at = line if before else line + 1
        if at in self.inserts:
            raise ValueError(f"Overlapping OSRI1 hooks in {self.path}:{at + 1}")
        original = self.lines[line]
        indent = original[:len(original) - len(original.lstrip())]
        nl = b"\r\n" if original.endswith(b"\r\n") else b"\n"
        self.inserts[at] = nl.join((b"#ifdef RAYMAN2_REGRESS",
                                     indent + code.encode("ascii"), b"#endif", b""))

    def render(self):
        self.insert(0, "extern void oso_ri_event(const char *,void *,void *,void *,int,long);",
                    before=True)
        out = self.lines.copy()
        for at in sorted(self.inserts, reverse=True):
            out.insert(at, self.inserts[at])
        return b"".join(out)


def _wrapper(obj):
    return f"{obj} && {obj}->h_StandardGame ? M_GetSuperObject({obj}) : NULL"


def _flags(obj):
    return f"int ri_before={obj} && {obj}->h_StandardGame ? {obj}->h_StandardGame->ucMiscFlags : -1;"


def _ai(op, target, arg, *, cursor="p_stTree", flags="-1"):
    return f'oso_ri_event("{op}",p_SuperObjPerso,{target},{cursor},{flags},{arg});'


def _engine(op, target, arg="0"):
    return f'oso_ri_event("{op}",NULL,{target},NULL,ri_before,{arg});'


def _procedures(src):
    # These are distinct calls with identical guards. Keep both before the
    # dispatch: a recyclable target must never be followed after a kill.
    clear = src.find("case eProc_KillPersoAndClearVariable:")
    plain = src.find("case eProc_KillPerso:")
    end = src.find("default:", start=plain, stop=src.find("case eProc_ForcePersoHandling:"))
    for start, stop, proc in ((clear, plain, 140), (plain, end, 139)):
        call = src.find("if (oso_world_guard_action(hKilledObject)) return p_stTree;",
                        "if (!OSO_SCRIPT_ALLOWED(hKilledObject,0,0u)) return p_stTree;",
                        "fn_vKillEngineObjectOrAlwaysByPointer(hKilledObject);",
                        start=start, stop=stop) + 2
        src.insert(call, _ai("KILL_CALL", _wrapper("hKilledObject"), proc), before=True)

    for obj, func, op, active in (
        ("p_stActivateObject", "fn_vForceActiveAnObject", "ACTIVATE", 1),
        ("object", "fn_vDesactiveAnObject", "DEACTIVATE", 0),
    ):
        guard = f"if (!oso_world_guard_action({obj})) {{"
        declaration = ["extern void oso_razor_activate(void *,void *);"] if active else []
        call = src.find(guard, *declaration, f"{func}({obj});") + 1 + len(declaration)
        src.insert(call, _flags(obj), before=True)
        src.insert(call, _ai(op, _wrapper(obj), active, flags="ri_before"))

    # Keep P65 immediately after the native setter, and both forms ahead
    # of combat_end. Neither tap evaluates a script operand.
    lum = "oso_special_lum_set(p_SuperObjPerso,oso_hp_actor,ucValue);"
    extra = [lum] if lum.encode("ascii") in src.keys else []
    setter = src.find("if (oso_hp_token >= 0) {", "fn_vSetHitPoints(oso_hp_object,ucValue);",
                      *extra, "oso_razor_set(p_SuperObjPerso,oso_hp_actor,0,ucValue);")
    src.insert(setter + 1 + len(extra), _ai("SET", "oso_hp_actor", "ucValue"))
    maximum = src.find("if (OSO_SCRIPT_ALLOWED(oso_object,1,ucValue)) {",
                       "fn_vSetHitPointsMax(oso_object,ucValue);")
    src.insert(maximum + 1, _ai("MAX", _wrapper("oso_object"), "ucValue"))
    sub = src.find("if (oso_hp_token >= 0) {", "(void) fn_ucSubHitPoints(oso_hp_object,ucValue);",
                   "if (oso_hp_token) oso_combat_end(oso_hp_actor, oso_hp_token);")
    src.insert(sub + 1, _ai("SUB", "oso_hp_actor", "ucValue"))
    change = src.find("AI_v_InternalChangeComportProcedure(p_SuperObjPerso, 0,",
                      "AI_M_p_stGetIntelligence(p_stMind), stParam.uParam.p_stEngObjValue,",
                      "(char)(p_stMind->bDoingIntel == 0));")
    src.insert(change, _ai("CHANGE_CALL", "p_SuperObjPerso", 69, cursor="p_stNext"), before=True)


def _functions(src):
    sub = src.find("if (oso_token >= 0) {", "lValue = (long)fn_ucSubHitPoints(p_stObject, oso_amount);",
                   "if (oso_token) oso_combat_end(oso_target, oso_token);")
    src.insert(sub + 1, _ai("SUBGET", "oso_target", "oso_amount"))


def _actions(src):
    src.insert(src.find("oso_razor_wait(p_SuperObjPerso,lTimer); }"),
               _ai("WAIT", "p_SuperObjPerso", "lTimer"))


def _objects(src):
    obj = "p_stObject"
    so = _wrapper(obj)
    init = src.find("void __cdecl fn_vInitOneObject(struct tdstEngineObject_ *p_stObject, "
                    "enum tdeObjectTreeInit_ eObjIniType)", "{", "long i;")
    src.insert(init + 2, _flags(obj))
    done = src.find("if (eObjIniType==OTI_MapLoaded)",
                    "fn_vAllSecondPassAreDone(p_stObject->h_StandardGame);")
    src.insert(done + 1, _engine("INIT", so, "eObjIniType"))

    on = src.find("fn_vStandardGameSetIsActivable(p_stObject->h_StandardGame, 1);",
                  "M_ActivateObject(p_stObject);")
    src.insert(on, _flags(obj), before=True)
    src.insert(on + 1, _engine("FORCED_ON", so))
    off = src.find("fn_vStandardGameSetIsActivable(p_stObject->h_StandardGame, 0);",
                   "fn_vStandardGameSetIsDesactivateAtAll(p_stObject->h_StandardGame, 0);",
                   "M_UnactivateObject(p_stObject);")
    src.insert(off, _flags(obj), before=True)
    src.insert(off + 2, _engine("FORCED_OFF", so))

    # Capture the fixed kill even for policy 2, outside the narrower
    # OI_NeverBackWhenTaken retirement branch. Leave the if/else intact.
    policy = "p_stObject->h_StandardGame->eInitFlagWhenDeadOrTaken"
    mark = src.find("fn_vStandardGameSetIsDesactivateAtAll(p_stObject->h_StandardGame, 1);")
    src.insert(mark, _flags(obj), before=True)
    killed = src.find("fn_vInitOneObject(p_stObject,OTI_Always);", "else",
                      "M_UnactivateObject(p_stObject);")
    src.insert(killed + 2, _engine("KILLED", so, policy))
    src.insert(src.find("oso_director_retired(M_GetSuperObject(p_stObject));"),
               _engine("RETIRED", so, policy))


def _move(src, first, last, op, so):
    src.insert(first, f"int ri_before=M_GetMSHandle({so},StandardGame)->ucMiscFlags;", before=True)
    src.insert(last, _engine(op, so))


def _unactivate(so):
    return f"M_UnactivateObject((struct tdstEngineObject_*)HIE_fn_hGetSuperObjectObject({so}));"


def _hierarchy(src):
    insert = src.find("M_ActivateObject(p_stObject);", "if (_bNewInsert)")
    _move(src, insert, insert, "INSERT", "_hCharacter")
    clear = src.find("if (oso_keep_occupied_platform(hCharacter)) continue;",
                     "HIE_fn_vIsolate(hCharacter);") + 1
    tail = src.find("HIE_fn_vSuperObjectAddTail(gp_stInactiveDynamicWorld, hCharacter);", "}")
    _move(src, clear, tail + 1, "CLEAR", "hCharacter")
    for so in ("hChild", "hCharacter"):
        off = src.find(_unactivate(so))
        _move(src, off, off, "DESINIT", so)


def _sector(src):
    _move(src, src.find("HIE_fn_vIsolate(_hCharacter);"), src.find(_unactivate("_hCharacter")),
          "SECTOR_OFF", "_hCharacter")


def install(root):
    """Preflight every anchor before writing any file in the disposable tree."""
    src = Path(root) / "Rayman2.exe/src"
    edits = {}
    for name, patch in (("AI/Procedur.c", _procedures), ("AI/Function.c", _functions),
                        ("AI/ActMain.c", _actions), ("GAM/Objinit.c", _objects),
                        ("GAM/GameEng.c", _hierarchy), ("GAM/Actions/SectInfo.c", _sector)):
        source = _Source(src / name)
        patch(source)
        edits[source.path] = source.render()
    for path, data in edits.items():
        path.write_bytes(data)
