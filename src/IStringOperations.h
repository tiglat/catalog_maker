#pragma once

#include <string_view>

#include "windows.h"

// Non-owning view of a string. Type depends on TChar:
//     char  -> std::string_view
//     WCHAR -> std::wstring_view
// It is used to pass parts of parsed lines without copying them.
template <typename TChar>
using TStringView = std::basic_string_view<TChar>;

template <typename TChar, typename TString> class IStringOperations
{
public:
    static const TChar* FILE_NAME_COLUMN;
    static const TChar* EXT_COLUMN;
    static const TChar* SIZE_COLUMN;
    static const TChar* DATE_COLUMN;
    static const TChar* TIME_COLUMN;
    static const TChar* CREATION_DATE_COLUMN;
    static const TChar* CREATION_TIME_COLUMN;
    static const TChar* ATTR_COLUMN;

    static const TChar* FOOTER_TOTAL_FILES;
    static const TChar* FOOTER_TOTAL_SIZE;

    // Column delimiter of the delimiter-separated (CSV-like) output format.
    // Never appears in Windows file names, so no escaping is needed.
    static const TChar CSV_DELIMITER;


    virtual bool IsNotNullOrEmpty(const TChar* pStr) const = 0;
    virtual size_t StrLen(const TChar* pStr) const = 0;
    virtual const TChar* StrChr(const TChar* pStr, TChar ch) const = 0;
    virtual const TChar* StrRChr(const TChar* pStr, TChar ch) const = 0;

    /*****************************************************************************
        Routine:     StrNChr
    ------------------------------------------------------------------------------
        Description:
                    Count the number of "ch" symbols in the string

        Arguments:
                    pStr	- string to analyze
                    ch      - symbol to count

        Return Value:
                    Return number of "ch" symbols

    *****************************************************************************/
    
    virtual UINT StrNChr(const TChar* pStr, const TChar ch) const = 0;
    virtual INT StrCaseInsensitiveCmp(const TChar* pLhsStr, const TChar* pRhsStr) const = 0;

    // Case insensitive comparison of the first Count characters.
    // Unlike StrCaseInsensitiveCmp it does not require null-terminated strings,
    // so it can compare a field which is a TStringView.
    virtual INT StrNCaseInsensitiveCmp(const TChar* pLhsStr, const TChar* pRhsStr, size_t Count) const = 0;

    virtual TChar* StrTok(TChar* strToken, const TChar* strDelimit) = 0;
    virtual TChar* StrCpy(TChar* destination, const TChar* source) = 0;
    virtual TChar* StrCat(TChar* destination, const TChar* source) = 0;
    virtual TChar* StrStr(const TChar* destination, const TChar* source) = 0;

    virtual TChar* StrNCpy(TChar* dst, size_t dst_len, const TChar* src, size_t src_len) = 0;
    virtual TChar* StrNCat(TChar* destination, const TChar* source, UINT len) = 0;

    virtual TString ConvertDateToString(const SYSTEMTIME& DateTime) = 0;
    virtual TString ConvertTimeToString(const SYSTEMTIME& DateTime) = 0;
    virtual TString ConvertFileSizeToString(DWORD64 num) = 0;
    virtual TString ConvertIntToString(DWORD num) = 0;
    virtual DWORD64 ConvertStringToInt(const TString& Str) = 0;
    virtual DWORD64 ConvertStringToInt(const TChar* Str) = 0;

    // Converts a string view to an integer without allocating memory.
    virtual DWORD64 ConvertStringToInt(const TStringView<TChar>& Str) = 0;

    virtual TString GetEndLineChars() = 0;
    virtual TString const& GetLongNamePrefix() = 0;

};

