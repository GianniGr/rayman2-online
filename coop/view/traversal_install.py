def project(draw):
    def once(raw,key,new):
        if raw.count(key)!=1:
            raise ValueError(key)
        return raw.replace(key,new)
    if b"oso_traversal_" in draw or b"\r" in draw:
        raise ValueError("Unexpected hierarchy source")
    dn=b"\n"
    original=draw
    key = b"        fn_v3dDataUpdateLightCounter(_hSprObj);"
    draw = once(draw, key, key + b"""
        extern void oso_traversal_camera(HIE_tdstSuperObject *,POS_tdstCompletePosition *);
        oso_traversal_camera(_hSprObj,g_p_stCurrentInCamCoordsMatrix);""".replace(b"\n", dn))
    key = b"        HIE_vSetCharactereRLI ( 0, 0, 0, 0 ) ;"
    draw = once(draw, key, b"        oso_traversal_camera(NULL,NULL);" + dn + key)
    first = draw.index(b"void fn_vSendOneModuleToViewPort(")
    last = draw.index(b"/* 0x00416DB0 */", first)
    body = draw[first:last]
    signature = body[:body.index(b"{")].rstrip()
    private = once(signature, b"void fn_vSendOneModuleToViewPort(",
                   b"static void oso_traversal_send(")
    body = once(body, signature, once(private, b"long _lDrawMask)", b"long _lDrawMask, void *part)"))
    # Keep the actual node for masks, alpha and lens flare bookkeeping.
    # Only the two physical-object lookups in the PO branch use the part.
    for func in (b"PO_fn_hGetBoundingVolume", b"PO_fn_hGetVisualSet"):
        key = func + b"(HIE_fn_hGetSuperObjectObject(_hSprObj))"
        body = once(body, key, func + b"(part ? part : HIE_fn_hGetSuperObjectObject(_hSprObj))")
    wrapper = signature + b"""
{
    extern int oso_traversal_module(HIE_tdstSuperObject *,POS_tdstCompletePosition *,void **,int);
    POS_tdstCompletePosition *top=g_p_stCurrentInCamCoordsMatrix,saved,matrix;
    long depth=HIE_g_lNbMatrixInCameraStack;
    void *physical=NULL;
    int replace=depth>1 && depth<HIE_C_lMaxMatrixInStack &&
        top==HIE_g_a_stCameraMatrixStack+depth-1 &&
        HIE_fn_ulGetSuperObjectType(_hSprObj)==HIE_C_ulPO ?
        oso_traversal_module(_hSprObj,&matrix,&physical,0) : 0;
    if (replace<0) return;
    if (replace) { saved=*top; *top=matrix; }
    oso_traversal_send(_hVpt,_hSprObj,_lDrawMask,physical);
    if (replace==2 && oso_traversal_module(_hSprObj,&matrix,&physical,1)==1) {
        *top=matrix;
        oso_traversal_send(_hVpt,_hSprObj,_lDrawMask,physical);
    }
    if (replace) *top=saved;
}

""".replace(b"\n", dn)
    draw = draw[:first] + body + wrapper + draw[last:]
    # Keep the host version of the module entry point verbatim.
    a=b"void fn_vSendOneModuleToViewPort("
    b=b"/* 0x00416DB0 */"
    old=original[original.index(a):original.index(b,original.index(a))]
    changed=draw[first:draw.index(b,first)]
    draw=once(draw,changed,b"#ifdef OSO_CONTACT_GUEST\n"+changed+b"#else\n"+old+b"#endif\n")
    for start in (b"        extern void oso_traversal_camera(", b"        oso_traversal_camera(NULL,NULL);"):
        i=draw.index(start)
        j=draw.index(b"\n",i)
        if start.startswith(b"        extern"):
            j=draw.index(b"\n",j+1)
        draw=draw[:i]+b"#ifdef OSO_CONTACT_GUEST\n"+draw[i:j]+b"\n#endif"+draw[j:]
    return draw


def install(src):
    path=src/"HIE/HieDraw.c"
    path.write_bytes(project(path.read_bytes()))
