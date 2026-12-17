"""Extend native sector activation while retaining one hierarchy update."""


def deck_visibility(raw, *, animation):
    """Extend just the two unseen tests, leaving every other native veto in place."""
    nl = b"\r\n" if b"\r\n" in raw else b"\n"
    if animation:
        old = b"&& (ulCurrentBits & (GAM_C_CustBitUnseenFrozen | GAM_C_CustBitUnseenFrozenAnimPlayer)))"
        new = old[:-1] + nl + b"                    && !oso_morb_deck_near(hCharacter))"
    else:
        old = b"!= (GAM_C_CustBitUnseenFrozen | GAM_C_CustBitOutOfVisibility);"
        new = old[:-1] + nl + b"        || oso_morb_deck_near(p_stSuperObj);"
    if b"oso_morb_deck_near" in raw or raw.count(old) != 1:
        raise ValueError("Missing or ambiguous platform visibility gate")
    return b"extern int oso_morb_deck_near(void *);" + nl + raw.replace(old, new)


def instrument(raw: bytes) -> bytes:
    newline = b"\r\n" if b"\r\n" in raw else b"\n"
    data = raw.replace(b"\r\n", b"\n")
    signature = b"void fn_vFillDynamicHierarchy(HIE_tdstSuperObject *_hSOCurrentSector, ACP_tdxBool _bInit)\n{"
    start = b"    bNewSector = (ACP_tdxBool) (_bInit || ( SECT_cGetCounterInSector(_hSOCurrentSector) != cCounter ));"
    end = b"    M_ForEachAlwaysActiveCharacterNode(hCharAlwaysActiveNode,i)"
    condition = b"if (hActualSector != g_hSOCurrentMainSector)"
    clear = b"        fn_vClearDynamicHierarchy(hOldSector);"
    isolate = b"            HIE_fn_vIsolate(hCharacter);"
    previous = b"        g_hSOPreviousMainSector = hOldSector;"
    stamps = [b"_hSOCurrentSector", b"hChildSector",
              b"fn_h_SectInfoGetCurrentSector(((struct tdstEngineObject_ *)HIE_fn_hGetSuperObjectObject(hCharacter))->h_SectInfo)"]
    if b"oso_sector_union.h" in data or any(data.count(key) != 1 for key in
                                           (signature, start, end, condition, previous, clear, isolate)):
        raise ValueError("Unexpected dynamic hierarchy layout")
    # Native insertion moves only inactive children. A sector shared by two
    # activity lists cannot activate an actor twice. Never repeat the global
    # Always, generator or viewport passes for each player.
    before, body = data.split(start)
    body, after = body.split(end)
    if signature not in before or condition not in after:
        raise ValueError("Unexpected dynamic hierarchy order")
    loop = (b"    for (oso_root = 0; oso_root < oso_sectors.count; ++oso_root)\n"
            b"    {\n        _hSOCurrentSector = oso_sectors.root[oso_root];\n"
            + b"\n".join(b"    " + line if line else b"" for line in (start + body).rstrip().splitlines())
            + b"\n    }\n\n")
    data = before + loop + end + after
    for sector in stamps:
        expr = b"SECT_cGetCounterInSector(" + sector + b") != cCounter"
        if data.count(expr) != 1:
            raise ValueError("Unexpected sector stamp")
        data = data.replace(expr, b"!oso_sector_was_active(" + sector + b", cCounter)")
    data = data.replace(signature, b'#include "../oso_sector_union.h"\n' + signature + b"\n    int oso_root;")
    data = data.replace(condition, b"if (oso_sector_changed(hActualSector))")
    data = data.replace(previous, b"        if (hOldSector != hActualSector)\n    " + previous)
    data = data.replace(clear, b"        oso_sector_reenter();\n" + clear)
    # Keep a live rider's parent through a rebuild even if the actor has
    # already crossed beyond all players' activity lists.
    data = data.replace(isolate, b"            extern int oso_keep_occupied_platform(void *);\n"
                        b"            if (oso_keep_occupied_platform(hCharacter)) continue;\n" + isolate)
    # The complete installer has installed the view by this stage. Standalone
    # sector tests also exercise the engine before any view hooks exist.
    if b"oso_view_apply();" in data:
        anchor = b"        oso_view_apply();\n        oso_preview_begin(1);"
        if data.count(anchor) != 1 or data.count(b"oso_view_apply();") != 1:
            raise ValueError("Unexpected guest view placement")
        data = data.replace(anchor, anchor.replace(b"        oso_preview_begin(1);",
            b"        oso_guest_rule_trace(oso_view_slot,oso_view_actors);\n        oso_preview_begin(1);"))
    return data.replace(b"\n", newline)


def keep_active(raw, *, moving):
    """Keep the original single-player checks. Retain secondary coverage."""
    data = raw
    if b"oso_sector_retained" in raw or b"oso_keep_occupied_platform" in raw:
        raise ValueError("Duplicate sector retention hook")
    if moving:
        old = b"(p_stSectInfo->hCurrentSector != g_hSOCurrentMainSector);"
        if raw.count(old) != 1:
            raise ValueError("Unexpected moving actor sector test")
        data = data.replace(old, old[:-2] + b" && !oso_sector_retained(p_stSectInfo->hCurrentSector)"
                            b" && !oso_keep_occupied_platform(_hCharacter));")
    else:
        for sector in (b"hListInActiveSector", b"hCurrentSector"):
            call = b"fn_vReInitActorsWhenSectorBecomesActive(" + sector + b");"
            if raw.count(call) != 1:
                raise ValueError("Unexpected sector entry reset")
            data = data.replace(call, b"if (!oso_sector_retained(" + sector + b")) " + call)
        reset = b"fn_vInitOneObject(p_stTreatObject,OTI_WhenGoOutOfZone);"
        if raw.count(reset) != 1:
            raise ValueError("Unexpected occupied platform reset")
        data = data.replace(reset, b"if (!oso_keep_occupied_platform(hTreatCharacter)) " + reset)
    newline = b"\r\n" if b"\r\n" in raw else b"\n"
    return (b"extern int oso_sector_retained(void *);" + newline +
            b"extern int oso_keep_occupied_platform(void *);" + newline + data)
