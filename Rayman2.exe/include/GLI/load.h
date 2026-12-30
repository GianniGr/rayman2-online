#ifndef _LOAD_H_
#define _LOAD_H_

#include "HDL/HDL.h"

#ifdef EXTERN_GLI
#undef EXTERN_GLI
#endif
#define EXTERN_GLI extern

#define GLI_C_SectionTexture "Texture"
#define GLI_C_SectionVisualMaterial "Material"
#define GLI_C_SectionGeometric "Geometric"
#define GLI_C_SectionPhysical "Physical"
#define GLI_C_SectionSpecialEffect "SpecialEffect"
#define GLI_C_SectionElementIndexedTriangles "ElementIndexedTriangles"
#define GLI_C_SectionElementFaceMapDescriptors "ElementFaceMapDescriptors"
#define GLI_C_SectionElementSprites "ElementSprites"
#define GLI_C_SectionElementTMeshes "ElementTMeshes"
#define GLI_C_SectionElementLines "ElementLines"
#define GLI_C_SectionElementSpheres "ElementSpheres"
#define GLI_C_SectionElementAlignedBoxes "ElementAlignedBoxes"
#define GLI_C_SectionElementPoints "ElementPoints"
#define GLI_C_SectionElementCones "ElementCones"
#define GLI_C_SectionFaceMapDescriptor "FaceMapDescriptor"
#define GLI_C_SectionSprite "Sprite"

typedef struct GLI_tdstGeometricInfo_
{
  char a_cFileName[255];
  char a_cSectionName[255];
  ACP_tdxHandleOfObject hObject;
} GLI_tdstGeometricInfo;

extern ACP_tdxHandleOfObject GLI_pLoadGeometricInFile(char *szGeometricName);
extern ACP_tdxHandleOfObject GLI_pLoadBinGeometricInFile(char *szGeometricName);

extern void GLI_vLoadMODFile(char *szPathName, char *szFileName, GLI_tdstGeometricInfo **h_xGeometricInFile, ACP_tdxIndex *p_xNbGeometric);

extern void GLI_vInitLoad();
extern double GLI_dGetFileVersion(char *szGeometricFile);
extern double GLI_dGetUnitInMeterInFile(char *szGeometricFile);
extern void GLI_vSetPathOfTexture(char *szLoadPath);
extern char *GLI_fn_szGetPathOfTexture(void);

extern void GLI_fn_vPrepareSaveMaterialBinaryBloc();

#endif
