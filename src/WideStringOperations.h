#pragma once

#include "windows.h"
#include <string>
#include <string_view>
#include "IStringOperations.h"

class WideStringOperations : public IStringOperations<WCHAR, std::wstring>
{
public:
    virtual bool IsNotNullOrEmpty(const WCHAR* pStr) const;
    virtual size_t StrLen(const WCHAR* pStr) const;
    virtual const WCHAR* StrChr(const WCHAR* pStr, WCHAR ch) const;
    virtual const WCHAR* StrRChr(const WCHAR* pStr, WCHAR ch) const;
    virtual UINT StrNChr(const WCHAR* pStr, const WCHAR ch) const;
    virtual INT StrCaseInsensitiveCmp(const WCHAR* pLhsStr, const WCHAR* pRhsStr) const;
    virtual INT StrNCaseInsensitiveCmp(const WCHAR* pLhsStr, const WCHAR* pRhsStr, size_t Count) const;
    virtual WCHAR* StrTok(WCHAR* strToken, const WCHAR* strDelimit);
    virtual WCHAR* StrCpy(WCHAR* destination, const WCHAR* source);
    virtual WCHAR* StrCat(WCHAR* destination, const WCHAR* source);
    virtual WCHAR* StrStr(const WCHAR* destination, const WCHAR* source);

    virtual WCHAR* StrNCpy(WCHAR* dst, size_t dst_len, const WCHAR* src, size_t src_len);
    virtual WCHAR* StrNCat(WCHAR* destination, const WCHAR* source, UINT len);

    virtual std::wstring ConvertDateToString(const SYSTEMTIME& DateTime);
    virtual std::wstring ConvertTimeToString(const SYSTEMTIME& DateTime);
    virtual std::wstring ConvertFileSizeToString(DWORD64 num);
    virtual std::wstring ConvertIntToString(DWORD num);
    virtual DWORD64 ConvertStringToInt(const std::wstring& Str);
    virtual DWORD64 ConvertStringToInt(const WCHAR* Str);
    virtual DWORD64 ConvertStringToInt(const std::wstring_view& Str);

    virtual std::wstring GetEndLineChars();
    virtual std::wstring const& GetLongNamePrefix();
};

