/*****************************************************************************
**
**  FILE   :	SupportFunc.h
**
**  PURPOSE:	
**
**	Author:		Konstantin Polyakov
**
*****************************************************************************/

#ifndef __SUPPORTFUNC_H__
#define __SUPPORTFUNC_H__

#include "windows.h"
#include "GlobalVars.h"

void DelSpacesAroundStr ( char *pResultStr, char *pStr, USHORT Len );
BOOL ReadConfigData();
BOOL RemoveFileName(char *pFullPath);
void ConvertWildCardToRegexA(std::string& pattern);
void ConvertWildCardToRegexW(std::wstring& pattern);

template <typename TString> 
void ReplaceAll(TString &str, const TString &from, const TString &to)
{
    size_t pos = 0;
    
    while ((pos = str.find(from, pos)) != TString::npos) {
        str.replace(pos, from.length(), to);
        pos += to.length();
    }
}




#endif


