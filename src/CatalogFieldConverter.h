#pragma once

#include <algorithm>
#include <string>
#include <string_view>

#include "windows.h"

#include "GlobalVars.h"
#include "IStringOperations.h"

/*****************************************************************************
    Class:       CatalogFieldConverter
------------------------------------------------------------------------------
    Description:
                Converts values of catalog file fields (name, size, date, time,
                attributes) to the values stored in TFileInfo. It is shared by
                all parsers of catalog formats.

    Template parameters:
                TChar   - char type (char or WCHAR)
                TString - string type (std::string or std::wstring)

*****************************************************************************/
template <typename TChar, typename TString>
class CatalogFieldConverter
{
private:

    // Length of a date field in the "dd.mm.yyyy" format
    static const USHORT DATE_FIELD_LENGTH = 10;

    // Length of a time field in the "hh:mm.ss" format
    static const USHORT TIME_FIELD_LENGTH = 8;

    // Length of an attributes field in the "rahs" format
    static const USHORT ATTR_FIELD_LENGTH = 4;

    // Separator of digit groups in a file size
    static const TChar SIZE_GROUP_SEPARATOR = ',';

    // Pointer to proxy class with functions for string manipulation.
    // It could be object of AnsiStringOperations or WideStringOperations class.
    IStringOperations<TChar, TString> *_pStringOperations;

public:

    explicit CatalogFieldConverter(IStringOperations<TChar, TString> *pOps)
        : _pStringOperations(pOps)
    {
    }

    /*****************************************************************************
        Routine:     TrimField
    ------------------------------------------------------------------------------
        Description:
                    Removes spaces and end of line characters around a field
                    value

        Arguments:
                    Field - [in] field value

        Return Value:
                    Trimmed field value

    *****************************************************************************/

    TStringView<TChar> TrimField(const TStringView<TChar> &Field) const
    {
        size_t Begin = 0;
        size_t End = Field.length();

        while (Begin < End && IsSpaceOrEndOfLine(Field[Begin]))
        {
            ++Begin;
        }

        while (End > Begin && IsSpaceOrEndOfLine(Field[End - 1]))
        {
            --End;
        }

        return Field.substr(Begin, End - Begin);
    }

    /*****************************************************************************
        Routine:     CopyName
    ------------------------------------------------------------------------------
        Description:
                    Copies a name to the fixed size name buffer of the file
                    information. The name is truncated if it doesn't fit

        Arguments:
                    Name         - [in] name for copying
                    pDestination - [out] name buffer of TFileInfo

        Return Value:
                    None

    *****************************************************************************/

    void CopyName(const TStringView<TChar> &Name, TChar *pDestination) const
    {
        size_t Length = Name.length();

        if (Length > PATH_LENGTH - 1)
        {
            Length = PATH_LENGTH - 1;
        }

        memcpy(pDestination, Name.data(), Length * sizeof(TChar));
        pDestination[Length] = 0;
    }

    /*****************************************************************************
        Routine:     AppendExtToName
    ------------------------------------------------------------------------------
        Description:
                    Appends an extension to a name stored in the fixed size name
                    buffer of the file information. The extension is added with
                    a leading dot and truncated if it doesn't fit. An empty
                    extension is ignored

        Arguments:
                    pDestination - [in, out] name buffer of TFileInfo
                    Ext          - [in] extension to append

        Return Value:
                    None

    *****************************************************************************/

    void AppendExtToName(TChar *pDestination, const TStringView<TChar> &Ext) const
    {
        if (Ext.empty())
        {
            return;
        }

        size_t Length = _pStringOperations->StrLen(pDestination);

        if (Length >= PATH_LENGTH - 1)
        {
            return;
        }

        pDestination[Length++] = '.';

        for (size_t i = 0; i < Ext.size() && Length < PATH_LENGTH - 1; i++)
        {
            pDestination[Length++] = Ext[i];
        }

        pDestination[Length] = 0;
    }

    /*****************************************************************************
        Routine:     ApplySize
    ------------------------------------------------------------------------------
        Description:
                    Extracts a file size from a field value and stores it in
                    the file information. Digit group separators are removed.
                    An empty or invalid value is ignored

        Arguments:
                    Field    - [in] size field value like "1,234,567"
                    FileInfo - [out] structure describing file in the string

        Return Value:
                    None

    *****************************************************************************/

    void ApplySize(const TStringView<TChar> &Field, TFileInfo<TChar> &FileInfo) const
    {
        const TStringView<TChar> Value = TrimField(Field);

        if (Value.empty() || !IsFileSize(Value))
        {
            return;
        }

        // fast path: without digit group separators the value is converted directly
        if (Value.find(SIZE_GROUP_SEPARATOR) == TStringView<TChar>::npos)
        {
            FileInfo.iSize = _pStringOperations->ConvertStringToInt(Value);
            return;
        }

        // remove digit group separators
        TString Digits;
        Digits.reserve(Value.size());

        for (TChar Ch : Value)
        {
            if (Ch != SIZE_GROUP_SEPARATOR)
            {
                Digits.push_back(Ch);
            }
        }

        FileInfo.iSize = _pStringOperations->ConvertStringToInt(Digits);
    }

    /*****************************************************************************
        Routine:     ApplyDate
    ------------------------------------------------------------------------------
        Description:
                    Extracts a file date from a field value in the "dd.mm.yyyy"
                    format and stores it in the file information.
                    An empty or invalid value is ignored

        Arguments:
                    Field    - [in] date field value
                    FileInfo - [out] structure describing file in the string

        Return Value:
                    None

    *****************************************************************************/

    void ApplyDate(const TStringView<TChar> &Field, TFileInfo<TChar> &FileInfo) const
    {
        const TStringView<TChar> Value = TrimField(Field);

        if (!IsFileDate(Value))
        {
            return;
        }

        FileInfo.Day = (DWORD)_pStringOperations->ConvertStringToInt(Value.substr(0, 2));
        FileInfo.Month = (DWORD)_pStringOperations->ConvertStringToInt(Value.substr(3, 2)) - 1;
        FileInfo.Year = (DWORD)_pStringOperations->ConvertStringToInt(Value.substr(6, 4)) - 1900;
    }

    /*****************************************************************************
        Routine:     ApplyTime
    ------------------------------------------------------------------------------
        Description:
                    Extracts a file time from a field value in the "hh:mm.ss"
                    format and stores it in the file information.
                    An empty or invalid value is ignored

        Arguments:
                    Field    - [in] time field value
                    FileInfo - [out] structure describing file in the string

        Return Value:
                    None

    *****************************************************************************/

    void ApplyTime(const TStringView<TChar> &Field, TFileInfo<TChar> &FileInfo) const
    {
        const TStringView<TChar> Value = TrimField(Field);

        if (!IsFileTime(Value))
        {
            return;
        }

        FileInfo.Hour = (DWORD)_pStringOperations->ConvertStringToInt(Value.substr(0, 2));
        FileInfo.Minute = (DWORD)_pStringOperations->ConvertStringToInt(Value.substr(3, 2));
        FileInfo.Second = (DWORD)_pStringOperations->ConvertStringToInt(Value.substr(6, 2));
    }

    /*****************************************************************************
        Routine:     ApplyAttr
    ------------------------------------------------------------------------------
        Description:
                    Extracts file attributes from a field value like "rahs" and
                    stores them in the file information. Symbol '-' means that
                    the attribute is not set. An empty or invalid value is
                    ignored

        Arguments:
                    Field    - [in] attributes field value
                    FileInfo - [out] structure describing file in the string

        Return Value:
                    None

    *****************************************************************************/

    void ApplyAttr(const TStringView<TChar> &Field, TFileInfo<TChar> &FileInfo) const
    {
        const TStringView<TChar> Value = TrimField(Field);

        if (!IsFileAttr(Value))
        {
            return;
        }

        DWORD Attributes = 0;

        for (size_t i = 0; i < ATTR_FIELD_LENGTH; i++)
        {
            switch (Value[i])
            {
            case 'a':
                Attributes |= 0x20;
                break;

            case 'h':
                Attributes |= 0x02;
                break;

            case 'r':
                Attributes |= 0x01;
                break;

            case 's':
                Attributes |= 0x04;
                break;
            }
        }

        FileInfo.Attr |= Attributes;
    }

private:

    static bool IsDigit(TChar Ch)
    {
        return Ch >= '0' && Ch <= '9';
    }

    static bool IsSpaceOrEndOfLine(TChar Ch)
    {
        return Ch == ' ' || Ch == 0x0D || Ch == 0x0A;
    }

    /*****************************************************************************
        Routine:     IsFileSize
    ------------------------------------------------------------------------------
        Description:
                    Determines if the value is a file size

        Arguments:
                    Value - [in] field value

        Return Value:
                    true if the value contains digits and group separators only

    *****************************************************************************/

    static bool IsFileSize(const TStringView<TChar> &Value)
    {
        for (size_t i = 0; i < Value.length(); i++)
        {
            if (!IsDigit(Value[i]) && Value[i] != SIZE_GROUP_SEPARATOR)
            {
                return false;
            }
        }

        return true;
    }

    /*****************************************************************************
        Routine:     IsFileDate
    ------------------------------------------------------------------------------
        Description:
                    Determines if the value is a file date

        Arguments:
                    Value - [in] field value

        Return Value:
                    true if the value has the "dd.mm.yyyy" format

    *****************************************************************************/

    static bool IsFileDate(const TStringView<TChar> &Value)
    {
        if (Value.length() != DATE_FIELD_LENGTH)
        {
            return false;
        }

        return IsDigit(Value[0]) &&
            IsDigit(Value[1]) &&
            Value[2] == '.' &&
            IsDigit(Value[3]) &&
            IsDigit(Value[4]) &&
            Value[5] == '.' &&
            IsDigit(Value[6]) &&
            IsDigit(Value[7]);
    }

    /*****************************************************************************
        Routine:     IsFileTime
    ------------------------------------------------------------------------------
        Description:
                    Determines if the value is a file time

        Arguments:
                    Value - [in] field value

        Return Value:
                    true if the value has the "hh:mm.ss" format

    *****************************************************************************/

    static bool IsFileTime(const TStringView<TChar> &Value)
    {
        if (Value.length() != TIME_FIELD_LENGTH)
        {
            return false;
        }

        return IsDigit(Value[0]) &&
            IsDigit(Value[1]) &&
            Value[2] == ':' &&
            IsDigit(Value[3]) &&
            IsDigit(Value[4]) &&
            Value[5] == '.' &&
            IsDigit(Value[6]) &&
            IsDigit(Value[7]);
    }

    /*****************************************************************************
        Routine:     IsFileAttr
    ------------------------------------------------------------------------------
        Description:
                    Determines if the value is a file attributes

        Arguments:
                    Value - [in] field value

        Return Value:
                    true if the value has the "rahs" format

    *****************************************************************************/

    static bool IsFileAttr(const TStringView<TChar> &Value)
    {
        if (Value.length() != ATTR_FIELD_LENGTH)
        {
            return false;
        }

        for (size_t i = 0; i < ATTR_FIELD_LENGTH; i++)
        {
            if (Value[i] != 'r' &&
                Value[i] != 'a' &&
                Value[i] != 'h' &&
                Value[i] != 's' &&
                Value[i] != '-'
                )
            {
                return false;
            }
        }

        return true;
    }
};
