#pragma once

#include <string>
#include <string_view>
#include "IStringOperations.h"

class AnsiStringOperations : public IStringOperations<char, std::string>
{
public:

    virtual bool IsNotNullOrEmpty(const char* pStr) const;

    virtual size_t StrLen(const char* pStr) const;
    virtual const char* StrChr(const char* pStr, char ch) const;
    virtual const char* StrRChr(const char* pStr, char ch) const;
    virtual UINT StrNChr(const char* pStr, const char ch) const;
    virtual INT StrCaseInsensitiveCmp(const char* pLhsStr, const char* pRhsStr) const;
    virtual INT StrNCaseInsensitiveCmp(const char* pLhsStr, const char* pRhsStr, size_t Count) const;
    virtual char* StrTok(char* strToken, const char* strDelimit);
    virtual char* StrCpy(char* destination, const char* source);
    virtual char* StrCat(char* destination, const char* source);
    virtual char* StrStr(const char* destination, const char* source);

    virtual char* StrNCpy(char* dst, size_t dst_len, const char* src, size_t src_len);
    virtual char* StrNCat(char* destination, const char* source, UINT len);

    virtual std::string ConvertDateToString(const SYSTEMTIME& DateTime);
    virtual std::string ConvertTimeToString(const SYSTEMTIME& DateTime);
    virtual std::string ConvertFileSizeToString(DWORD64 num);
    virtual std::string ConvertIntToString(DWORD num);
    virtual DWORD64 ConvertStringToInt(const std::string& Str);
    virtual DWORD64 ConvertStringToInt(const char* Str);
    virtual DWORD64 ConvertStringToInt(const std::string_view& Str);

    virtual std::string  GetEndLineChars();
    virtual std::string const& GetLongNamePrefix();

};

