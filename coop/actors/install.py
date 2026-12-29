"""Install the optional native co-op actors on the pinned OpenSpace checkout."""
from pathlib import Path
import sys


def camera_controls(data):
    """Use the submitting viewport for ground steering and wall side motion."""
    dot = b'        xDotX = MTH3D_M_xDotProductVector(pPersoV0, pCamV0);'
    if data.count(dot)!=1 or b'Plane 2: the wire carries' in data:
        raise SystemExit('Missing or repeated vertical joystick basis in Procedur.c')
    data = data.replace(dot,b'''#ifdef RAYMAN2_REGRESS
        /* Plane 2: the wire carries projected camera Y. Reconstruct
           X = Y cross world up locally, keeping the native pitch for Z.
           Never write through the camera's matrix pointers. */
        {
            extern int oso_control_heading(void *,float *,float *);
            extern void oso_record_axis(float,float);
            float down_x,down_y;
            if (hCamera==g_stEngineStructure.h_StdCamCaracter &&
                oso_control_heading(p_SuperObjPerso,&down_x,&down_y)>0) {
                stI.xX=down_y;
                stI.xY=-down_x;
                stI.xZ=MTH_C_ZERO;
                pCamV0=&stI;
                oso_record_axis(down_x,down_y);
            }
        }
#endif
'''+dot)
    test = b'        if (bVectorToTargetIsNull || (iYValue < 0) ||'
    axis = b'            stJ = *pCamV1;\n            stJ.xZ = MTH_C_ZERO;'
    if data.count(test)!=1 or data.count(axis)!=1:
        raise SystemExit('Missing or ambiguous horizontal joystick basis in Procedur.c')
    data = data.replace(test,b'''        extern int oso_control_heading(void *,float *,float *);
        extern void oso_record_axis(float,float);
        float oso_x=0, oso_y=0;
        int oso_basis_mode=oso_control_heading(p_SuperObjPerso,&oso_x,&oso_y);
        if (oso_basis_mode || bVectorToTargetIsNull || (iYValue < 0) ||''')
    cross = b'            MTH3D_M_vCrossProductVector(&stI, &stJ, &stK);'
    prefix,rest=data.split(axis)
    if cross not in rest:
        raise SystemExit('Missing native joystick matrix')
    return prefix+axis+b'''
            if (oso_basis_mode>0) { stJ.xX=oso_x; stJ.xY=oso_y; }'''+rest.replace(
        cross,b'            if (oso_basis_mode) oso_record_axis(stJ.xX,stJ.xY);\n'+cross,1)


def install(checkout):
    src = Path(checkout) / 'Rayman2.exe' / 'src'
    staged = {}
    procedure = src / 'AI' / 'Procedur.c'
    staged[procedure]=camera_controls(procedure.read_bytes().replace(b'\r\n', b'\n'))

    def replace(name, anchor, updated):
        path = src / 'GAM' / name
        data = staged.get(path, path.read_bytes().replace(b'\r\n', b'\n'))
        if data.count(anchor.encode()) != 1:
            raise SystemExit('Expected one actor hook at %s: %s' % (name, anchor))
        staged[path] = data.replace(anchor.encode(), updated.encode())

    def insert(name, anchor, extra):
        replace(name, anchor, anchor + '\n' + extra)

    insert('Always.c', 'ACP_tdxBool __cdecl fn_bIsInFix(struct tdstEngineObject_ *p_stObject);',
           '#define OSO_ACTORS_IMPLEMENTATION\n#include "../oso_actors.h"')
    # Use the main actor as the model only for this one synchronous allocation.
    # Never mutate the game's model list or its templates.
    insert('Always.c', 'if (h_AlwaysModelChild->otObjectModelType == otObjectModelType)\n        {',
           '            if (oso_source) h_AlwaysModelChild = oso_source;')
    anchor = 'g_a_stStructureHandleFunction[j].p_fn_vCopyCloneMSFunction(p_stEngineObject, h_AlwaysModelChild->p_stAlwaysObject);'
    replace('Always.c', anchor, '''if (oso_source && &p_stEngineObject->h_Brain == (void *)&M_VoidMiniStructurePointer(p_stEngineObject, j))
                    p_stEngineObject->h_Brain = &oso_allocating->brain;
                else {
                    ''' + anchor + '''
                    /* The live player's current frame can own a temporary
                       angular matrix. It is not a shared model resource.
                       The animation step allocates the clone's own matrix. */
                    if (oso_source && &p_stEngineObject->h_3dData == (void *)&M_VoidMiniStructurePointer(p_stEngineObject, j))
                        p_stEngineObject->h_3dData->stFrame3d.p_stAngularSpeedMatrix = NULL;
                    if (oso_source && &p_stEngineObject->h_StandardGame == (void *)&M_VoidMiniStructurePointer(p_stEngineObject, j))
                        p_stEngineObject->h_StandardGame->ucMiscFlags |= GAM_C_Always;
                }''')
    insert('Always.c', 'ulRank = otPersonalType - C_AlwaysObjectType;\n    h_SuperObject = HIE_fn_hGetElementFromSuperObjectTab(g_stAlways.d_stAlwaysSuperObject,ulRank);',
           '    oso_actor_freed(h_SuperObject);')
    insert('Always.c', 'void fn_vLastDesinitAlwaysStructure(void)\n{', '    oso_actor_teardown();')
    anchor = 'void __cdecl fn_vTreatCharactersInSector(HIE_tdstSuperObject *hCharacter)'
    replace('GameEng.c', anchor, '''#include "../oso_actors.h"
#include "../oso_razor_driver.h"
static void oso_native_step(HIE_tdstSuperObject *hCharacter);
static void oso_cinematic_step(void *actor);
''' + anchor + '''
{
    if (oso_razor_view_guard(hCharacter)) return;
    int borrowed = oso_actor_enter(hCharacter);
    if (borrowed < 0) return;
    if (borrowed) oso_cinematic_step(hCharacter);
    oso_razor_driver_scope(hCharacter);
    oso_native_step(hCharacter);
    oso_razor_driver_scope(NULL);
    if (borrowed) { oso_cinematic_step(NULL); oso_pad_leave(); }
}

static void oso_native_step(HIE_tdstSuperObject *hCharacter)''')
    # Later installers prepend the life, encounter and checkpoint helpers
    # and insert roster synchronization immediately after actor allocation.
    replace('GameEng.c', 'void fn_vEngine(void)',
            '#include "../oso_join_placement.h"\nvoid fn_vEngine(void)')
    insert('GameEng.c', '        hMainChar = GAM_g_hMainCharacterSO;',
           '        oso_actor_tick(hMainChar);\n        oso_place_late_joiners();')
    for name in ('oso_actors.h', 'oso_seats.h', 'oso_actor_io.h', 'oso_controls.h', 'oso_join_placement.h',
                 'oso_cinematic_hold.h', 'oso_chair_arrival.h', 'oso_driver_pad.h',
                 'oso_driver_binding.h', 'oso_shell_ride.h', 'oso_ski_ride.h', 'oso_ski_loss.h',
                 'oso_mine_ride.h', 'oso_mine_loss.h', 'oso_plum_presence.h',
                 'oso_vehicle_publish.h', 'oso_bonus_race.h', 'oso_razor_driver.h'):
        header = src / name
        data = Path(__file__).with_name(name).read_bytes()
        if header.exists() and (name == 'oso_actors.h' or header.read_bytes() != data):
            raise SystemExit('Conflicting actor header: %s' % header)
        if not header.exists():
            staged[header] = data
    for path, data in staged.items():
        path.write_bytes(data.replace(b'\n', b'\r\n') if path.exists() and b'\r\n' in path.read_bytes() else data)


if __name__ == '__main__':
    install(sys.argv[1])
