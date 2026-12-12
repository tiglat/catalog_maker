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

template <typename TChar>
constexpr std::basic_string_view<TChar> make_sv(const char* str, const wchar_t* wstr) {
    if constexpr (std::is_same_v<TChar, char>) {
        return str;
    }
    else if constexpr (std::is_same_v<TChar, wchar_t>) {
        return wstr;
    }
}

#define LIT(TChar, str) make_sv<TChar>(str, L##str)

template<typename TChar>
std::basic_string<TChar> ConvertWildCardToRegex(std::basic_string_view<TChar> mask)
{
    // 1. Обработка классического "*.*" -> любые символы (включая отсутствие точки)
    if (mask == LIT(TChar, "*.*")) {
        return std::basic_string<TChar>(LIT(TChar, "^.*$"));
    }

    std::basic_string<TChar> regex_str;
    regex_str.reserve(mask.size() * 2 + 2);
    regex_str += static_cast<TChar>('^');

    // 2. Если маска заканчивается на ".*" (например, "file.*"), 
    // расширение вместе с точкой можно сделать необязательным: (\..*)?
    const auto dot_star = LIT(TChar, ".*");
    bool ends_with_dot_star = mask.size() >= 2 && mask.substr(mask.size() - 2) == dot_star;
    if (ends_with_dot_star) {
        mask.remove_suffix(2);
    }

    for (TChar c : mask) {
        switch (c) {
        case static_cast<TChar>('*'):
            regex_str += LIT(TChar, ".*");
            break;
        case static_cast<TChar>('?'):
            regex_str += static_cast<TChar>('.');
            break;
        case static_cast<TChar>('.'):
        case static_cast<TChar>('\\'):
        case static_cast<TChar>('+'):
        case static_cast<TChar>('^'):
        case static_cast<TChar>('$'):
        case static_cast<TChar>('('):
        case static_cast<TChar>(')'):
        case static_cast<TChar>('['):
        case static_cast<TChar>(']'):
        case static_cast<TChar>('{'):
        case static_cast<TChar>('}'):
        case static_cast<TChar>('|'):
            regex_str += static_cast<TChar>('\\');
            regex_str += c;
            break;
        default:
            regex_str += c;
            break;
        }
    }

    if (ends_with_dot_star) {
        regex_str += LIT(TChar, R"((\..*)?)");
    }

    regex_str += static_cast<TChar>('$');
    return regex_str;
}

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
