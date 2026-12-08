/*****************************************************************************
**
**  FILE   :	SupportFunc.h
**
**  PURPOSE:	
**
**	Author:		Konstantin Polyakov
**
*****************************************************************************/

#pragma once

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


/*****************************************************************************
    Routine:     DelSpacesAroundStr
------------------------------------------------------------------------------
    Description:
                Removes spaces in the beginning and end of string

    Arguments:
                pStr - pointer to string

    Return Value:

*****************************************************************************/

template<typename TChar>
void DelSpacesAroundStr(TChar* pResultStr, TChar* pStr, USHORT Len)
{
    USHORT i = Len;
    USHORT StrLen;

    // count postfix spaces
    while ((pStr[i - 1] == 32 || pStr[i - 1] == 0x0D) && i > 0)
    {
        i--;
    }

    StrLen = i;
    i = 0;

    // count prefix spaces
    while (pStr[i] == 32 && i < StrLen)
    {
        i++;
    }

    StrLen -= i;

    // get substring between spaces
    memcpy(pResultStr, &pStr[i], StrLen * sizeof(TChar));
    pResultStr[StrLen] = 0;
}
