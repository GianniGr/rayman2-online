#ifndef __ACP_OPENFILE_H
#define __ACP_OPENFILE_H

  extern char g_cCDROM;
  extern char g_sLanguage[255];

#define ACP_M_OPENFILE(fonction,returnValue,error,filename,paramList)\
{\
	char szTemp[255];\
	returnValue = ##fonction####paramList##;\
	if (returnValue == error)\
	{\
		strcpy( szTemp, filename);\
		sprintf(filename,"%c:\\%s",g_cCDROM,szTemp);\
		returnValue = ##fonction####paramList##;\
		strcpy(filename,szTemp);\
	}\
}

#define ACP_M_OPENLANGFILE(fonction,returnValue,error,pathFileName,paramList)\
{\
    char szTemp[255];\
    char szPath[255];\
	char *p_cFileName;\
	returnValue = ##fonction####paramList##;\
	if (returnValue == error)\
	{\
	  strcpy( szTemp, pathFileName);\
	  p_cFileName = strrchr( szTemp, '\\' );\
	  strncpy( szPath, szTemp, p_cFileName - szTemp + 1);\
	  szPath[p_cFileName - szTemp + 1] = '\0';\
	  sprintf(pathFileName,"%c:\\%s%s%s",g_cCDROM,szPath,g_sLanguage,p_cFileName);\
	  returnValue = ##fonction####paramList##;\
	  strcpy(pathFileName,szTemp);\
	}\
}

#endif
