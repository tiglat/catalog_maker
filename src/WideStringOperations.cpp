#include <string>
#include "WideStringOperations.h"

using namespace std;

const WCHAR* IStringOperations<WCHAR, wstring>::FILE_NAME_COLUMN   = L"File name";
const WCHAR* IStringOperations<WCHAR, wstring>::EXT_COLUMN         = L"Ext";
const WCHAR* IStringOperations<WCHAR, wstring>::SIZE_COLUMN        = L"Size";
const WCHAR* IStringOperations<WCHAR, wstring>::DATE_COLUMN        = L"Date";
const WCHAR* IStringOperations<WCHAR, wstring>::TIME_COLUMN        = L"Time";
const WCHAR* IStringOperations<WCHAR, wstring>::CREATION_DATE_COLUMN   = L"CrDate";
const WCHAR* IStringOperations<WCHAR, wstring>::CREATION_TIME_COLUMN   = L"CrTime";
const WCHAR* IStringOperations<WCHAR, wstring>::ATTR_COLUMN        = L"Attr";

const WCHAR* IStringOperations<WCHAR, wstring>::FOOTER_TOTAL_FILES = L"\r\ntotal files ";
const WCHAR* IStringOperations<WCHAR, wstring>::FOOTER_TOTAL_SIZE  = L"    total size ";
const WCHAR IStringOperations<WCHAR, wstring>::CSV_DELIMITER      = L'|';


bool WideStringOperations::IsNotNullOrEmpty(const WCHAR* pStr) const
{
    return pStr != nullptr && wcslen(pStr) > 0;
}

size_t WideStringOperations::StrLen(const WCHAR* pStr) const
{
    return wcslen(pStr);
}

const WCHAR* WideStringOperations::StrChr(const WCHAR* pStr, WCHAR chr) const
{
    return wcschr(pStr, chr);
}

const WCHAR* WideStringOperations::StrRChr(const WCHAR* pStr, WCHAR chr) const
{
    return wcsrchr(pStr, chr);
}

UINT WideStringOperations::StrNChr(const WCHAR* pStr, const WCHAR ch) const
{
    UINT len = (UINT)wcslen(pStr);
    UINT Counter = 0;

    for (UINT i = 0; i < len; i++)
    {
        if (pStr[i] == ch)
            Counter++;
    }

    return (Counter);
}


INT WideStringOperations::StrCaseInsensitiveCmp(const WCHAR* pLhsStr, const WCHAR* pRhsStr) const
{
    return _wcsicmp(pLhsStr, pRhsStr);
}


INT WideStringOperations::StrNCaseInsensitiveCmp(const WCHAR* pLhsStr, const WCHAR* pRhsStr, size_t Count) const
{
    return _wcsnicmp(pLhsStr, pRhsStr, Count);
}

std::wstring WideStringOperations::ConvertDateToString(const SYSTEMTIME& DateTime)
{
    constexpr USHORT BufLen = 11;
    char buf[BufLen];

    snprintf(buf, BufLen, "%02d.%02d.%4d", DateTime.wDay, DateTime.wMonth, DateTime.wYear);

    WCHAR wbuf[BufLen];
    USHORT WBufLen = sizeof(wbuf);
    memset(wbuf, 0, WBufLen);
    MultiByteToWideChar(CP_ACP, 0, buf, -1, wbuf, BufLen);

    std::wstring rv(wbuf);

    return rv;
}


std::wstring WideStringOperations::ConvertTimeToString(const SYSTEMTIME& DateTime)
{
    const USHORT BufLen = 9;
    char buf[BufLen];

    snprintf(buf, BufLen, "%02d:%02d.%02d", DateTime.wHour, DateTime.wMinute, DateTime.wSecond);

    WCHAR wbuf[BufLen];
    USHORT WBufLen = sizeof(wbuf);
    memset(wbuf, 0, WBufLen);
    MultiByteToWideChar(CP_ACP, 0, buf, -1, wbuf, BufLen);

    std::wstring rv(wbuf);

    return rv;
}


std::wstring WideStringOperations::ConvertFileSizeToString(DWORD64 num)
{
    wstring source = to_wstring(num);

    if (source.length() <= 3)
    {
        return source;
    }

    auto remainderPart = source.length() % 3;

    wstring result;
    int j = 0;

    for (size_t i = 0; i < source.length(); i++)
    {
        result.push_back(source[i]);
        j++;

        if (i + 1 == remainderPart)
        {
            result.push_back(',');
            j = 0;
        }


        if (j == 3 && i < source.length() - 1)
        {
            result.push_back(',');
            j = 0;
        }
    }

    return result;
}

std::wstring WideStringOperations::ConvertIntToString(DWORD num)
{
    return std::to_wstring(num);
}

DWORD64 WideStringOperations::ConvertStringToInt(const std::wstring& Str)
{
    return _wtoi64(Str.c_str());
}

DWORD64 WideStringOperations::ConvertStringToInt(const WCHAR* Str)
{
    return _wtoi64(Str);
}

DWORD64 WideStringOperations::ConvertStringToInt(const std::wstring_view& Str)
{
    DWORD64 Value = 0;

    for (WCHAR Ch : Str)
    {
        if (Ch < L'0' || Ch > L'9')
        {
            break;
        }

        Value = Value * 10 + (DWORD64)(Ch - L'0');
    }

    return Value;
}

std::wstring WideStringOperations::GetEndLineChars()
{
    return L"\r\n";
}

std::wstring const& WideStringOperations::GetLongNamePrefix()
{
    static const wstring prefix = L"\\\\?\\";
    return prefix;
}

WCHAR* WideStringOperations::StrTok(WCHAR* strToken, const WCHAR* strDelimit)
{
    return wcstok(strToken, strDelimit);
}

WCHAR* WideStringOperations::StrCpy(WCHAR* destination, const WCHAR* source)
{
    return wcscpy(destination, source);
}

WCHAR* WideStringOperations::StrCat(WCHAR* destination, const WCHAR* source)
{
    return wcscat(destination, source);
}

WCHAR* WideStringOperations::StrNCpy(WCHAR* dst, size_t dst_len, const WCHAR* src, size_t src_len)
{
    size_t src_size = src_len << 2;
    size_t dst_size = dst_len << 2;

    size_t size = dst_size < src_size ? dst_size : src_size;
    memcpy(dst, src, size);
    dst[dst_size > src_size ? size : size - 1] = 0;
    return dst;
}

WCHAR* WideStringOperations::StrNCat(WCHAR* destination, const WCHAR* source, UINT len)
{
    return wcsncat(destination, source, len);
}

WCHAR* WideStringOperations::StrStr(const WCHAR* destination, const WCHAR* source)
{
    return const_cast<WCHAR*> (wcsstr(destination, source));
}
