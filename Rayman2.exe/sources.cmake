# The game's source files by module (Rayman2.exe/src/<module>), included by the CMakeLists.txt above.
# r2_sources(LIST FOLDER FILES...): the files of one module folder.
function(r2_sources list folder)
  list(TRANSFORM ARGN PREPEND ${CMAKE_CURRENT_LIST_DIR}/src/${folder}/)
  set(${list} ${${list}} ${ARGN} PARENT_SCOPE)
endfunction()

set(R2_SOURCES)
r2_sources(R2_SOURCES AGO AGO.c)
r2_sources(R2_SOURCES AI Action.c ActMain.c ActParam.c ActTable.c AI_Proto.c AITools.c CAM_Act.c
  CAM_Base.c CAM_Cond.c CAM_Fnct.c CAM_Proc.c CAM_Tool.c CAM_Vis.c Cond.c ConvAct.c ConvCond.c
  ConvFild.c ConvFunc.c ConvKey.c ConvOper.c ConvProc.c ConvVar.c DataRay2.c DsgMem.c Fields.c
  Function.c Getset.c Intell.c Keyword.c List.c MGT_Proc.c Operator.c Procedur.c procMorf.c
  StrIntel.c WParc.c WPgraphe.c WPWayPt.c)
r2_sources(R2_SOURCES CMP/Specif PC_BitIO.c PC_Codec.c PC_Diff.c PC_Lzss.c)
r2_sources(R2_SOURCES COL Box.c CollGO.c CollGOCo.c CollGOUt.c CsEltEdg.c CsSphElt.c OctreeGO.c)
r2_sources(R2_SOURCES ERM CpaError.c sdl_erm.c)
r2_sources(R2_SOURCES FIL FIL_file.c FIL_ini.c FIL_path.c)
r2_sources(R2_SOURCES FIL/Specif PC_ConcatFile.c PC_Directory.c PC_File.c)
r2_sources(R2_SOURCES GAM AlwAct.c Always.c Basic.c Caps.c ChanList.c Clock.c Collisio.c DspFix.c
  effect.c Engine.c Family.c fonfont.c fonmem.c fontext.c GAM_advset.c GAM_errlog.c GAM_gamedir.c
  GAM_langonce.c GAM_userdir.c GameEng.c GameITF.c GameMain.c GamOpt.c GamSave.c HitPts.c ia_dnm.c
  Initeng.c Input.c Micros.c Objinit.c ObjsTbls.c ObjType.c sdl_main.c TextFrmt.c ToolCam.c
  ToolMatr.c ZdxStuff.c ZeMem.c)
r2_sources(R2_SOURCES GAM/Actions 3dData.c AllActs.c AnimFx.c Brain.c cineinfo.c CollSet.c Dynam.c
  MS_Micro.c MSlight.c MSMag.c MSPrtSrc.c MSSound.c MSWay.c SectInfo.c StdGame.c)
r2_sources(R2_SOURCES GAM/PlayAnim a3x_cach.c a3x_int.c a3x_intn.c a3x_mem.c Anim.c PlaBlend.c
  PlayAnim.c playevts.c)
r2_sources(R2_SOURCES GAM/Specif PC_Engine.c PC_Levelload.c Rumble.c)
r2_sources(R2_SOURCES GAM/STRUCTUR State.c)
r2_sources(R2_SOURCES GEO Culling.c Element.c GeoBdVol.c GeoMem.c GeoObj.c GeoObj2.c)
r2_sources(R2_SOURCES GLI Camera.c DevLimit.c DevQual.c DevVpt.c GLI_fastload.c GLI_hwdrv.c
  GLI_ratio.c Init_Gli.c Light.c Material.c matstack.c Object.c PixFmt.c Proj.c Tex.c TexSna.c
  u_Draw.c VisuaSet.c WatrPlan.c)
r2_sources(R2_SOURCES GLI/Specif GLI_Drivers.c PC_DisplayMode.c PC_DllInterface.c PC_Fog.c
  PC_LinearOp.c PC_MenuBackground.c PC_TextureCompression.c PC_TextureFormat.c PC_VertexColours.c)
r2_sources(R2_SOURCES GMT cpagmt.c GmtInit.c GmtVFunc.c GmtZone.c)
r2_sources(R2_SOURCES HIE HieBlend.c HieDraw.c HieMtStk.c HiePick.c HieSpObj.c)
r2_sources(R2_SOURCES INO INO.c sdl_ino.c)
r2_sources(R2_SOURCES INT Inters.c IntersGO.c)
r2_sources(R2_SOURCES IPO IPO.c)
r2_sources(R2_SOURCES IPT IPT_Anal.c IPT_Hist.c IPT_Kwan.c IPT_Main.c IPT_Save.c)
r2_sources(R2_SOURCES IPT/Specif sdl_ipt.c)
r2_sources(R2_SOURCES ISI ISI_Func.c)
r2_sources(R2_SOURCES MEC DNMCame.c DNMDynam.c DNMMTH.c DNMRepor.c hidcard.c hMecMatC.c MECBase.c
  MECBhv.c MECCol.c MecMatCa.c MECOpt.c MECPfm.c MECTools.c)
r2_sources(R2_SOURCES MGT MGTInit.c MGTMain.c)
r2_sources(R2_SOURCES MMG CpaMmg.c sdl_mmg.c SNA_file.c)
r2_sources(R2_SOURCES MMG/Specif PC_DscFile.c PC_Init.c PC_SNA.c PC_SNAReloc.c)
r2_sources(R2_SOURCES MOR u_morph.c)
r2_sources(R2_SOURCES MTH MTH_Debug.c MTH_fopt.c)
r2_sources(R2_SOURCES PCS PhysColl.c)
r2_sources(R2_SOURCES PIC Picking.c)
r2_sources(R2_SOURCES PO PhObjs.c)
r2_sources(R2_SOURCES POS PosBlend.c Position.c)
r2_sources(R2_SOURCES PRT PointPrt.c PrtMeca.c PrtSrc.c SegmtPrt.c SprtPrt.c)
r2_sources(R2_SOURCES RAY/Specif PC_Light.c)
r2_sources(R2_SOURCES RND RND_Main.c)
r2_sources(R2_SOURCES SAI MmgSai.c SAI_main.c SAI_Priv.c SAI_Pub.c SAI_Save.c)
r2_sources(R2_SOURCES SCT Sectdraw.c Sectmir.c Sector.c)
r2_sources(R2_SOURCES SHW ShadDraw.c)
r2_sources(R2_SOURCES SND sdl_snd.c SND_file.c snderr.c sndfile.c sndldbin.c sndmem.c sndplay.c
  sndreal.c sndrnd.c sndrndom.c sndseq.c sndspace.c sndswtch.c sndtheme.c SndThrd.c sndvect.c
  sound3d.c)
r2_sources(R2_SOURCES SND/Specif PC_Drivers.c)
r2_sources(R2_SOURCES TMP TmpMain.c TmpMem.c)
r2_sources(R2_SOURCES TMR sdl_timer.c Timer.c)
r2_sources(R2_SOURCES VIG/Specif PC_Vignette.c)

# What the game needs from the system itself, with the entry point: one file per system (GAM/GAM_system.h)
if(WIN32)
  r2_sources(R2_SOURCES GAM/Specif PC_System.c)
else()
  # LDR: the C runtime names and Windows paths the original's file functions expect
  r2_sources(R2_SOURCES GAM/Specif LNX_System.c)
  r2_sources(R2_SOURCES LDR/Specif U_files.c U_script.c)
endif()

# What the modern renderer takes from the engine (RAYMAN2_MODERN)
set(R2_MODERN_SOURCES)
r2_sources(R2_MODERN_SOURCES SCT SctScene.c)
r2_sources(R2_MODERN_SOURCES GLI MatScene.c)

# The level loaders of 64-bit targets (RAYMAN2_WIDE_LEVELS): the files' 32-bit images rebuilt with wide pointers
set(R2_WIDE_SOURCES)
r2_sources(R2_WIDE_SOURCES AI/Specif WideDsg.c WideGrph.c WideRule.c WideWP.c)
r2_sources(R2_WIDE_SOURCES COL/Specif WideOct.c)
r2_sources(R2_WIDE_SOURCES FON/Specif WideFon.c)
r2_sources(R2_WIDE_SOURCES GAM/Specif WideAcz.c WideAlw.c WideAni.c WideCine.c WideColl.c WideDynm.c
  WideEng.c WideFml.c WideLgt.c WideLoad.c WideLvl.c WideMicr.c WideOTyp.c WideSnd.c WideStdG.c
  WideSwap.c WideTbl.c WideWLst.c WideZdx.c)
r2_sources(R2_WIDE_SOURCES GLI/Specif WideCam.c WideGeo.c WideLight.c WideTex.c WideVmt.c)
r2_sources(R2_WIDE_SOURCES GMT/Specif WideGmt.c)
r2_sources(R2_WIDE_SOURCES HIE/Specif WideHie.c)
r2_sources(R2_WIDE_SOURCES IPO/Specif WideIPO.c)
r2_sources(R2_WIDE_SOURCES IPT/Specif WideIpt.c)
r2_sources(R2_WIDE_SOURCES MEC/Specif WideDnm.c)
r2_sources(R2_WIDE_SOURCES MMG SNA_wide.c)
r2_sources(R2_WIDE_SOURCES PO/Specif WideCS.c WidePO.c WideVS.c)
r2_sources(R2_WIDE_SOURCES SCT/Specif WideSct.c)
r2_sources(R2_WIDE_SOURCES SND/Specif WideBnk.c)

# The Dreamcast's level data (RAYMAN2_DREAMCAST_LEVELS)
set(R2_DREAMCAST_SOURCES)
r2_sources(R2_DREAMCAST_SOURCES GAM/Specif DCConv.c DCInput.c DCLevel.c DCLoad.c DCScript.c
  DCWalk.c)
r2_sources(R2_DREAMCAST_SOURCES GLI GLI_pvr.c GLI_pvrtex.c)
