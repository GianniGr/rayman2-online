LETTERS=b"/* Render through Rayman's loaded alphabet. Never borrow a script text slot,\n * retain a material across loads, or interpret a player name as markup. */\nint oso_native_line(GLD_tdstViewportAttributes *hud,const char *text,int length,\n                    int size,int colour,float x,float y,int *width,int *height)\n{\n    AGO_JFFTXT line={0};\n    unsigned char plain[64],rgb[3],force;\n    int i,dx,dy,cx,cy,advance=0,ink=0,drop=0;\n    float alpha,band;\n    if (!hud || !hud->dwWidth || !hud->dwHeight || !text || length<1 ||\n        length>=(int)sizeof plain || size<5 || size>24) return 0;\n    band=(float)hud->dwWidth;\n#ifdef RAYMAN2_WIDESCREEN\n    GLI_tdeSafeAreaAnchor anchor=GLI_g_eSafeAreaAnchor;\n    if (GLI_g_xSafeAreaRatio<1) band*=GLI_g_xSafeAreaRatio;\n#endif\n    if (!(band>0)) return 0;\n    JFFTXT_GetSizeValues((float)size,&dx,&dy,&cx,&cy);\n    for (i=0;i<length;++i) {\n        unsigned c=JFFTXT_toupper((unsigned char)text[i]);\n        if (c<32 || (c>=127 && c<=160)) return 0;\n        if (c=='/') c=';'; /* native slash glyph */\n        else if (c==':') c='='; /* literal colon: s_2point */\n        else if (c=='_') {\n            /* Slot 63 is the exclamation mark. Lower a native hyphen. */\n            c='-';\n            drop=cy>>2;\n        }\n        if (c==' ') advance+=(int)(dx*.6f);\n        else {\n            unsigned index=c>160 ? c-64 : c-32;\n            if (!GLI_pGetVisualMaterialForLetter(index)) {\n                if (!GLI_pGetVisualMaterialForLetter('?' - 32)) return 0;\n                c='?';\n            }\n            ++ink;\n            advance+=dx;\n        }\n        plain[i]=(unsigned char)c;\n    }\n    if (!ink) return 0;\n    plain[length]=0;\n    *width=(int)(advance*band*.001f+.999f);\n    *height=(int)((cy+drop)*hud->dwHeight*.001f+.999f);\n    if (!colour) return ink;\n    line.pString=plain;\n    line.ucTransparency=255;\n    line.bOther=JFFTXT_FORCED_COLOR;\n    line.ucForcedColor=(unsigned char)colour;\n    /* Projected nameplates use the full screen; undo just the horizontal\n     * centering that the native sprite renderer applies to all letters. */\n    line.vPos.xX=500.f+(x-hud->dwWidth*.5f)*1000.f/band;\n    line.vPos.xY=y*1000.f/hud->dwHeight;\n    line.vPos.xZ=(float)size;\n    alpha=GLI_vGetGlobalAlpha();\n    force=g_GLI_bForceAAAColor;\n    memcpy(rgb,g_GLI_ForcedAAAColor,sizeof rgb);\n#ifdef RAYMAN2_WIDESCREEN\n    GLI_g_eSafeAreaAnchor=GLI_C_eSafeAreaCentre;\n#endif\n    if (!drop) JFFTXT_vDrawString(hud,&line);\n    else {\n        unsigned char glyph[2]={0};\n        float top=line.vPos.xY;\n        line.pString=glyph;\n        for (i=0;i<length;++i) {\n            if (plain[i]==' ') line.vPos.xX+=(int)(dx*.6f);\n            else {\n                glyph[0]=plain[i];\n                line.vPos.xY=top+((text[i]=='_' && plain[i]=='-') ? drop : 0);\n                JFFTXT_vDrawString(hud,&line);\n                line.vPos.xX+=dx;\n            }\n        }\n    }\n#ifdef RAYMAN2_WIDESCREEN\n    GLI_g_eSafeAreaAnchor=anchor;\n#endif\n    memcpy(g_GLI_ForcedAAAColor,rgb,sizeof rgb);\n    g_GLI_bForceAAAColor=force;\n    GLI_vSetGlobalAlpha(alpha);\n    return ink;\n}\n"
"""Install the shared renderer hooks last, after traversal and sector transforms."""
UNITS=("AGO/AGO.c","SCT/Sectdraw.c","GAM/GameEng.c")

def project(ago,sector,game):
    key=b"if (oso_razor_view_hide(hCharacterSO)) continue;"
    if sector.count(key)!=1 or b"oso_hide_teammate(" in sector or b"oso_native_line(" in ago:
        raise ValueError("Unexpected HUD or sector source")
    guard=b"""#ifdef OSO_CONTACT_GUEST
        { extern int oso_hide_teammate(void *);
          if (oso_hide_teammate(hCharacterSO)) continue; }
#endif
        """
    early=b'if (!GetModuleHandleA("GliGL3vf.dll")) oso_draw_label();'
    late=b'if (GetModuleHandleA("GliGL3vf.dll")) oso_draw_label();'
    if game.count(early)!=1 or game.count(late)!=1:
        raise ValueError("Unexpected fixed viewport")
    return {"AGO/AGO.c":ago+b"\n"+LETTERS,
            "GAM/GameEng.c":game.replace(early,b"oso_draw_label();").replace(late,b""),
            "SCT/Sectdraw.c":sector.replace(key,guard+key)}


def install(src):
    for name,value in project(*((src/n).read_bytes() for n in UNITS)).items():
        (src/name).write_bytes(value)
