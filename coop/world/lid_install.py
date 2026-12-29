"""Final native splices, after contact, pose, traversal and targeting."""
UNITS=("GAM/GameEng.c","GAM/Collisio.c","HIE/HieDraw.c","GAM/PlayAnim/PlayAnim.c")

def project(unit,raw,reverse=False):
    def once(key,after):
        nonlocal raw
        if reverse:
            if raw.count(after)!=1:
                raise ValueError((unit,after))
            raw=raw.replace(after,key)
            return
        if raw.count(key)!=1 or after in raw:
            raise ValueError((unit,key))
        raw=raw.replace(key,after)
    if unit==UNITS[0]:
        key=b"        fn_vTreatDynamicHierarchyOfPlatForms(gp_stDynamicWorld);"
        once(key,b"#ifdef OSO_CONTACT_GUEST\n        p542_begin();\n#endif\n"+key)
    elif unit==UNITS[1]:
        key=b"    void *hStaticCollSet = PO_fn_hGetCollideSet(HIE_fn_hGetSuperObjectObject(_hModule));"
        once(key,b"""#ifdef OSO_CONTACT_GUEST
    extern POS_tdstCompletePosition *oso_hatch_collision(HIE_tdstSuperObject *,
        HIE_tdstSuperObject *,POS_tdstCompletePosition *);
#endif
"""+key)
        key=b"        if (p_stStaticGeoColl)\n        {\n"
        once(key,key+b"""            POS_tdstCompletePosition *p542_matrix=HIE_fn_hGetSuperObjectGlobalMatrix(_hModule);
#ifdef OSO_CONTACT_GUEST
            p542_matrix=oso_hatch_collision(_hDynamicCharacter,_hModule,p542_matrix);
#endif
""")
        once(b"                HIE_fn_hGetSuperObjectGlobalMatrix(_hModule),",b"                p542_matrix,")
    elif unit==UNITS[2]:
        key=b"        if (oso_pose_count && !bOnPlatform &&"
        once(key,b"""#ifdef OSO_CONTACT_GUEST
        extern unsigned oso_hatch_ready;
        if ((oso_pose_count || oso_hatch_ready) && !bOnPlatform &&
#else
"""+key+b"\n#endif")
    elif unit==UNITS[3]:
        key=b"static POS_tdxHandleToPosition  PLA_g_d_stMatrixHeap;"
        once(key,key+b"\n"+OWNER)
        key=b"        PLA_g_a_wStateOfSupObjHeap[PLA_g_ulCurrentPosInSupObjHeap] = 1;"
        once(key,key+b"""
        if (!++p542_alloc[PLA_g_ulCurrentPosInSupObjHeap])
            ++p542_alloc[PLA_g_ulCurrentPosInSupObjHeap];""")
    else:
        raise ValueError(unit)
    return raw

def install(src,owner=False,reverse=False):
    units=UNITS[-1:] if owner else UNITS[:-1]
    changes={src/name:project(name,(src/name).read_bytes(),reverse) for name in units}
    for path,raw in changes.items():
        path.write_bytes(raw)

OWNER=b'/* Read-only PLA ownership test. Excludes the shared overflow cell. */\nstatic unsigned long p542_alloc[__PLA_NB_MAX_SUPOBJ__];\nunsigned long oso_hatch_owner(const HIE_tdstSuperObject *node)\n{\n    if (PLA_g_d_stSupObjHeap)\n        for (unsigned i=0;i<__PLA_NB_MAX_SUPOBJ__;i++)\n            if (node==PLA_g_d_stSupObjHeap+i)\n                return PLA_g_a_wStateOfSupObjHeap[i]==1 ? p542_alloc[i] : 0;\n    return 0;\n}\n'
