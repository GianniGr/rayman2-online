"""Reversible final guest splices on the reviewed x86 native sources."""
from hashlib import sha256

PLA = "GAM/PlayAnim/PlayAnim.c"
COL = "MEC/MECCol.c"
DYN = "GAM/Actions/Dynam.c"
IA = "GAM/ia_dnm.c"
COND = "AI/Cond.c"
TOOLS = "MEC/MECTools.c"
LOAD = "MMG/SNA_reloc.c"
FREE = "GAM/ZeMem.c"
PINS = {
    PLA: "39db2a7ae332914dc38102526370a060cecc42e70d7c1e3088a6b7a7c27a6f65",
    COL: "65415c39afae966b06e971a96978d526f65629398c9b82cca9f4c0e7269110a8",
    DYN: "704c0406b7c14e700413707053f838906e194a8147e5212dedc1260cf315bba1",
    IA: "3a0c06842c4e065225dc94b3b2e0ef2d061e8267604f15465d1aa7403bdf6456",
    COND: "5028a2c6bdddfc1cd8fc4415941e8f738a37991b7e4ea8c5123f3360d19b88e0",
    TOOLS: "4ad620bf50d512178a0e014474c945b2a286879adf3b7bdccf8eeda59362fbad",
    LOAD: "a8b0ac7d4a214003b20bfe1696acc0ce2d5512bfac3270af9ef7dac7b525aaa6",
    FREE: "6d8d2c0396c265e8f97da59d2f2d709a476c3a2a654fcc8bcd0008d7819df16f",
}
AFTER = {'GAM/PlayAnim/PlayAnim.c': '5295c9b0ccab7bda30fc688970166337013faa6cb25c59ab4cf3fe3974be7019', 'MEC/MECCol.c': '91e52ee0b2f2f30af0023b8643ccad91b3b3495d4c8654b41904bb7e7cd56ecb', 'GAM/Actions/Dynam.c': '2f07213207762e117d4bcc1a75c6f8d1a1160976d3f6ddf9e04e0c4ea4446a2a', 'GAM/ia_dnm.c': '093fc08455455bd3a1dfe00fce62f0e0c5887fd0c2dedd6b16dd9643a919a858', 'AI/Cond.c': 'f9501719835f41f23e05e5c4a17be68a80c67080fa16cb840cdf74cb0cdd3b4a', 'MEC/MECTools.c': '05b65a0f66527a9c5edc60f1dbd73dba6bfdb87935f6f73056395218e6429ecb', 'MMG/SNA_reloc.c': 'fff7544c416d6630f56e05fcb411431a065a6ce5c772f9105a174ec2f60d6071', 'GAM/ZeMem.c': '03339e544c86b36c140309f5e34c9715adfdf9c1d667e424887cd7474871a13e'}
HEADERS = {'oso_entities.h': 'f1b835cd152e724f25f8c6496545dfc0d6c4358386cbdcd2855c9b13a981c178', 'oso_razor_view.h': '61a6aa94f40e6c612e6e80df0771ddd4dd71cddd223297957f5076d61a65f398'}
DEFINE = "OSO_CONTACT_GUEST"
LINE = b"\ntarget_compile_definitions(Rayman2 PRIVATE OSO_CONTACT_GUEST)\n"
OWNER = br'''/* One instance, in the guest PLA owner. Engine thread only. No saved
 * report or node address is ever converted back into a pointer. */
#include <stdint.h>
#include <string.h>

#if __PLA_NB_MAX_SUPOBJ__ != 512L
#error Review PLA allocator and overflow cell
#endif

/* Keep old addresses even across replacement of the heap. Leave the
 * marker index at most half full. Never evict a denial. */
#define P473_MARKS 4096u
#define P473_BUCKETS 1024u
#define P473_WAYS 8u
typedef struct { uintptr_t key; unsigned serial; } P473Mark;
typedef struct { uintptr_t slot; const P473Mark *mark; unsigned serial; } P473Proof;
static struct {
    P473Mark marks[P473_MARKS];
    P473Proof proofs[P473_BUCKETS][P473_WAYS];
    unsigned count, refused, missed;
} p473;

static unsigned p473_hash(uintptr_t key)
{
    return ((uint32_t)(key >> 2) * 2654435761u) >> 20;
}

/* Return the existing marker or its insertion position. */
static P473Mark *p473_find(uintptr_t key)
{
    unsigned i=p473_hash(key);
    while (p473.marks[i].key && p473.marks[i].key!=key)
        i=(i+1u)&(P473_MARKS-1u);
    return &p473.marks[i];
}

void oso_contact_reset(void)
{
    memset(p473.proofs,0,sizeof p473.proofs);
}

/* Only matching, current proofs count. A stale record can be reclaimed;
 * a full bucket suppresses the new query without displacing a live one. */
static P473Proof *p473_proof(uintptr_t slot)
{
    P473Proof *b=p473.proofs[p473_hash(slot)&(P473_BUCKETS-1u)], *empty=NULL;
    for (unsigned i=0;i<P473_WAYS;++i) {
        if (b[i].slot==slot) return b+i;
        if (!b[i].slot || b[i].serial!=b[i].mark->serial) empty=b+i;
    }
    return empty;
}

int oso_contact_live(const DNM_tdstObstacle *slot)
{
    uintptr_t key=(uintptr_t)DNM_M_p_stObstacleGetObject(slot);
    const P473Mark *m;
    const P473Proof *p;
    if (!key) return 0;
    if (!p473.count || !(m=p473_find(key))->key) return 1;
    p=p473_proof((uintptr_t)slot);
    return p && p->slot==(uintptr_t)slot && p->mark==m && p->serial==m->serial;
}

/* A forget never reads report bytes, including newly allocated storage. */
void oso_contact_write(const DNM_tdstObstacle *slot,int fresh)
{
    P473Proof *p;
    uintptr_t key;
    const P473Mark *m;
    if (!p473.count) return;
    p=p473_proof((uintptr_t)slot);
    if (p && p->slot==(uintptr_t)slot) p->slot=0;
    if (!fresh) return;
    key=(uintptr_t)DNM_M_p_stObstacleGetObject(slot);
    if (!key || !(m=p473_find(key))->key) return;
    if (!p) { ++p473.missed; return; }
    p->slot=(uintptr_t)slot;
    p->mark=m;
    p->serial=m->serial;
}

/* Copy only existing proof metadata. Unwritten source fields may contain
 * indeterminate bytes. An ordinary or historical slot needs no record. */
static void p473_inherit(const DNM_tdstObstacle *dst,const DNM_tdstObstacle *src)
{
    const P473Proof *from=src ? p473_proof((uintptr_t)src) : NULL;
    P473Proof *to=p473_proof((uintptr_t)dst);
    if (to && to->slot==(uintptr_t)dst) to->slot=0;
    if (!from || from->slot!=(uintptr_t)src || from->mark->serial!=from->serial) return;
    if (!to) { ++p473.missed; return; }
    *to=*from;
    to->slot=(uintptr_t)dst;
}

/* Only after a complete report memcpy, or with NULL for lifetime changes. */
void oso_contact_copy(const DNM_tdstReport *dst,const DNM_tdstReport *src)
{
    if (!dst || dst==src || !p473.count) return;
#define P473_COPY(field) p473_inherit(&dst->field,src ? &src->field : NULL)
    P473_COPY(m_stObstacle);
    P473_COPY(m_stGround);
    P473_COPY(m_stWall);
    P473_COPY(m_stCharacter);
    P473_COPY(m_stWater);
    P473_COPY(m_stCeil);
#undef P473_COPY
}

static int p473_owned(const HIE_tdstSuperObject *node)
{
    if (PLA_g_d_stSupObjHeap)
        for (unsigned i=0;i<__PLA_NB_MAX_SUPOBJ__;i++)
            if (node==PLA_g_d_stSupObjHeap+i) return PLA_g_a_wStateOfSupObjHeap[i]==1;
    return 0; /* Includes shared overflow node 512. */
}

/* Called only after the complete mesh and actor-child checks. All vetoes
 * precede publication, including a bad last zoom cell or marker exhaustion. */
int oso_contact_commit(MS_tdxHandleTo3dData d)
{
    uintptr_t keys[76];
    unsigned n=0,extra=0;
    if (!d) return 0;
    for (CHN_tdxHandleToChannel c=d->hFirstActiveChannel;c;c=c->p_stNextActiveChannel) {
        HIE_tdstSuperObject *node[2]={c->hSupObject,c->hZoomSupObject};
        if (!node[0]) return 0;
        for (unsigned j=0;j<2 && node[j];++j) {
            uintptr_t key=(uintptr_t)node[j];
            if (n>=76 || !p473_owned(node[j])) return 0;
            for (unsigned i=0;i<n;++i) if (keys[i]==key) return 0;
            keys[n++]=key;
            if (!p473_find(key)->key) ++extra;
        }
    }
    if (p473.count+extra>P473_MARKS/2) { ++p473.refused; return 0; }
    for (unsigned i=0;i<n;++i) {
        P473Mark *m=p473_find(keys[i]);
        if (!m->key) { m->key=keys[i]; ++p473.count; }
        if (!++m->serial) { oso_contact_reset(); m->serial=1; }
    }
    return 1;
}
'''


def edits():
    # Forward declarations use the actual opaque struct tags, before any
    # includes. There is only one definition of each function, in PLA.
    live = b"struct DNM_stObstacle;\nextern int oso_contact_live(const struct DNM_stObstacle *);\n"
    write = b"struct DNM_stObstacle;\nextern void oso_contact_write(const struct DNM_stObstacle *,int);\n"
    copy = (b"struct DNM_stReport;\n"
            b"extern void oso_contact_copy(const struct DNM_stReport *,const struct DNM_stReport *);\n")
    reset = b"extern void oso_contact_reset(void);\n"
    for name, decl in ((PLA, b""), (COL, write), (IA, live+write), (COND, live),
                       (DYN, copy), (TOOLS, copy), (LOAD, reset), (FREE, reset)):
        yield name, None, b"#ifndef OSO_CONTACT_GUEST\n#error Guest contact configuration required\n#endif\n" + decl

    key = b"static unsigned short PLA_g_a_wStateOfSupObjHeap[__PLA_NB_MAX_SUPOBJ__];"
    yield PLA, key, key + b'\n#include "DNM/DNM_types.h"\n' + OWNER
    key = b"    memset(PLA_g_a_wStateOfSupObjHeap, 0, sizeof(short) * __PLA_NB_MAX_SUPOBJ__);"
    yield PLA, key, b"    oso_contact_reset();\n" + key
    key = b"                SNA_fn_ulFRead(stBlockInfo.p_cBeginBlock, 1, ulSize, &stStream);"
    yield LOAD, key, b"                oso_contact_reset();\n" + key
    key = b"    GLI_PC_fn_vUnloadTexturesOfKey(2);"
    yield FREE, key, b"    oso_contact_reset();\n" + key
    key = b"    memset ( _p_stReport, 0, sizeof(DNM_tdstReport) );"
    yield TOOLS, key, b"    oso_contact_copy(_p_stReport,NULL);\n" + key

    # Both allocation paths, both free paths. A missing collision report
    # never causes a walk of uninitialized or released storage.
    key = b"    DNM_M_vDynamicsSetCollisionReport ( p_stDynamic, bCollision );"
    yield DYN, key, key + b"\n    if (bCollision) oso_contact_copy(DNM_M_p_stDynamicsGetReport(p_stDynamic),NULL);"
    key = b"    if (DNM_M_bDynamicsIsAlways(p_stDynamic))"
    yield DYN, key, (b"    if (DNM_M_bDynamicsIsCollisionReport(p_stDynamic))\n"
                     b"        oso_contact_copy(DNM_M_p_stDynamicsGetReportWithoutCheckAccess(p_stDynamic),NULL);\n") + key
    key = b"\t\t\tmemcpy ( p_stReport, DNM_M_p_stDynamicsGetReport(_p_stSrc), DNM_C_xCloneReportBytes );"
    yield DYN, key, (b"\t\t{\n" + key + b"\n\t\t\toso_contact_copy(p_stReport,DNM_M_p_stDynamicsGetReport(_p_stSrc));"
                     b"\n\t\t}\n\t\telse oso_contact_copy(p_stReport,NULL);")

    for slot in (b"Obstacle", b"Character", b"Water", b"Ground", b"Wall", b"Ceil"):
        indent = b"\t" if slot == b"Obstacle" else b"\t\t"
        key = indent + b"DNM_M_ReportSet%s ( p_stReport, DNM_M_p_stReportGet%s(&g_stReport) );" % (slot, slot)
        yield COL, key, key + b"\n" + indent + b"oso_contact_write(&p_stReport->m_st%s,1);" % slot
    key = b"\tDNM_M_p_stObstacleSetObject (p_stObstacle,hCollideSupObj);"
    yield COL, key, key + b"\n\toso_contact_write(p_stObstacle,1);"
    char = b"DNM_M_p_stReportGetCharacter(p_stDynamReport)"
    for indent, val in ((b"    ", b"_h_LastCollidedCharacter"), (b"\t\t", b"NULL")):
        key = indent + b"DNM_M_p_stObstacleSetObject(%s,%s);" % (char, val)
        yield IA, key, key + b"\n" + indent + b"oso_contact_write(%s,0);" % char

    key = b"    hGmt = DNM_M_hObstacleGetCollidedMaterial(p_stObstacle);"
    yield IA, key, b"    if (!oso_contact_live(p_stObstacle)) return;\n" + key
    key = b"\tp_stObjectCollided=DNM_M_p_stObstacleGetObject(%s);" % char
    yield IA, key, b"\tif (!oso_contact_live(%s)) return NULL;\n" % char + key
    key = b"        && ((hObstacleObj = DNM_M_p_stObstacleGetObject(%s)) != (void *)0) )" % char
    yield COND, key, b"        && oso_contact_live(%s)\n" % char + key


def project(read, guest, reverse=False):
    """Return only the private native delta. Shared headers are copied upstream."""
    if type(guest) is not bool or type(reverse) is not bool:
        raise TypeError("expected boolean role and direction")
    if not guest:
        return {}
    for name, pin in HEADERS.items():
        if sha256(read(name)).hexdigest() != pin:
            raise ValueError("Contact header drift: " + name)
    result = {n: read(n) for n in PINS}
    for n, data in result.items():
        if sha256(data).hexdigest() != (AFTER if reverse else PINS)[n]:
            raise ValueError("Contact input drift: " + n)
    for name, old, new in (reversed(list(edits())) if reverse else edits()):
        raw = result[name]
        if old is None:
            if reverse and not raw.startswith(new):
                raise ValueError("Contact declaration drift: " + name)
            result[name] = raw[len(new):] if reverse else new + raw
            continue
        if reverse:
            old, new = new, old
        if raw.count(old) != 1:
            raise ValueError("Contact anchor drift: " + name)
        result[name] = raw.replace(old, new)
    for n, data in result.items():
        if sha256(data).hexdigest() != (PINS if reverse else AFTER)[n]:
            raise ValueError("Contact output drift: " + n)
    return result


def install(src, cmake, guest, reverse=False):
    updates = project(lambda n: (src/n).read_bytes(), guest, reverse)
    if not updates:
        return
    raw = cmake.read_bytes()
    if (raw.count(b"OSO_WGL_CLIENT=") != 1 or b"OSO_WGL_CLIENT=1)" not in raw or
            raw.count(DEFINE.encode()) != int(reverse) or raw.count(LINE) != int(reverse)):
        raise ValueError("Contact role or build definition mismatch")
    # For disposable source checkouts. Validate the entire set before writing.
    for n, data in updates.items():
        (src/n).write_bytes(data)
    cmake.write_bytes(raw.replace(LINE, b"") if reverse else raw + LINE)
