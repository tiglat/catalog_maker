#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "windows.h"

#include "GlobalVars.h"
#include "IStringOperations.h"
#include "ICatalogLineParser.h"
#include "CatalogFieldConverter.h"

/*****************************************************************************
    Class:       CsvLineParser
------------------------------------------------------------------------------
    Description:
                Parses lines of the delimiter separated format of a file list.
                Columns are separated with IStringOperations::CSV_DELIMITER
                which never appears in file names, so quoting is not used.
                The format has a single header line with names of columns and
                allows empty fields.

    Template parameters:
                TChar   - char type (char or WCHAR)
                TString - string type (std::string or std::wstring)

*****************************************************************************/
template <typename TChar, typename TString>
class CsvLineParser : public ICatalogLineParser<TChar, TString>
{
private:

    // Describes what data is stored in a column of the format
    enum class ColumnKind {
        IGNORED,
        NAME,
        EXT,
        SIZE,
        DATE,
        TIME,
        ATTR
    };

    // Pointer to proxy class with functions for string manipulation.
    // It could be object of AnsiStringOperations or WideStringOperations class.
    IStringOperations<TChar, TString> *_pStringOperations;

    // Converts values of fields to the values of TFileInfo
    CatalogFieldConverter<TChar, TString> _FieldConverter;

    bool _IsHeaderParsed = false;

    // Kinds of the columns in the order they are stored in the file
    std::vector<ColumnKind> _Columns;

public:

    explicit CsvLineParser(IStringOperations<TChar, TString> *pOps)
        : _pStringOperations(pOps), _FieldConverter(pOps)
    {
    }

    /*****************************************************************************
        Routine:     ParseHeaderLine
    ------------------------------------------------------------------------------
        Description:
                    Analyses the header line of a list and stores kinds of the
                    columns to use them to read content lines later

        Arguments:
                    pLine - [in] header line of a list

        Return Value:
                    true if the line matches the format

    *****************************************************************************/

    bool ParseHeaderLine(TChar *pLine) override
    {
        StripEndOfLine(pLine);

        const std::vector<TStringView<TChar>> Fields = SplitFields(pLine);

        // the first column of any list is the file name column
        if (Fields.empty() || !IsColumnName(Fields[0], _pStringOperations->FILE_NAME_COLUMN))
        {
            return false;
        }

        _Columns.clear();
        _Columns.reserve(Fields.size());
        _Columns.push_back(ColumnKind::NAME);

        for (size_t i = 1; i < Fields.size(); i++)
        {
            _Columns.push_back(GetColumnKind(Fields[i]));
        }

        _IsHeaderParsed = true;

        return true;
    }

    bool IsHeaderComplete() const override
    {
        return _IsHeaderParsed;
    }

    /*****************************************************************************
        Routine:     ParseItemLine
    ------------------------------------------------------------------------------
        Description:
                    Extracts information about a file from a content line by
                    using kinds of the columns. Absent fields are treated as
                    empty ones, extra fields are ignored

        Arguments:
                    pLine    - [in] content line of a list
                    FileInfo - [out] structure describing file in the string

        Return Value:
                    None

    *****************************************************************************/

    void ParseItemLine(TChar *pLine, TFileInfo<TChar> &FileInfo) override
    {
        StripEndOfLine(pLine);

        const std::vector<TStringView<TChar>> Fields = SplitFields(pLine);

        TStringView<TChar> Name;
        TStringView<TChar> Ext;

        for (size_t i = 0; i < _Columns.size() && i < Fields.size(); i++)
        {
            switch (_Columns[i])
            {
            case ColumnKind::NAME:
                // a file name may contain spaces, so it is not trimmed
                Name = Fields[i];
                break;

            case ColumnKind::EXT:
                Ext = _FieldConverter.TrimField(Fields[i]);
                break;

            case ColumnKind::SIZE:
                _FieldConverter.ApplySize(Fields[i], FileInfo);
                break;

            case ColumnKind::DATE:
                _FieldConverter.ApplyDate(Fields[i], FileInfo);
                break;

            case ColumnKind::TIME:
                _FieldConverter.ApplyTime(Fields[i], FileInfo);
                break;

            case ColumnKind::ATTR:
                _FieldConverter.ApplyAttr(Fields[i], FileInfo);
                break;

            case ColumnKind::IGNORED:
                break;
            }
        }

        // the name is stored to the fixed size buffer, the extension is appended to it
        _FieldConverter.CopyName(Name, FileInfo.Name);
        _FieldConverter.AppendExtToName(FileInfo.Name, Ext);

        // a name of a directory ends with '\'
        if (!Name.empty() && Name[Name.length() - 1] == '\\')
        {
            FileInfo.Attr |= 0x10;
        }
    }

private:

    /*****************************************************************************
        Routine:     SplitFields
    ------------------------------------------------------------------------------
        Description:
                    Splits a line into fields. Empty fields are kept because
                    the format allows them

        Arguments:
                    pLine - [in] line of a list

        Return Value:
                    Fields of the line

    *****************************************************************************/

    std::vector<TStringView<TChar>> SplitFields(const TChar *pLine) const
    {
        std::vector<TStringView<TChar>> Fields;

        const TChar *pField = pLine;
        const TChar *pDelimiter = nullptr;

        while ((pDelimiter = _pStringOperations->StrChr(pField, _pStringOperations->CSV_DELIMITER)) != nullptr)
        {
            Fields.emplace_back(pField, pDelimiter - pField);
            pField = pDelimiter + 1;
        }

        Fields.emplace_back(pField);

        return Fields;
    }

    /*****************************************************************************
        Routine:     StripEndOfLine
    ------------------------------------------------------------------------------
        Description:
                    Removes end of line characters from a line in the buffer.
                    They are not a part of any field

        Arguments:
                    pLine - [in, out] line of a list

        Return Value:
                    None

    *****************************************************************************/

    void StripEndOfLine(TChar *pLine) const
    {
        size_t Length = _pStringOperations->StrLen(pLine);

        while (Length > 0 && (pLine[Length - 1] == 0x0D || pLine[Length - 1] == 0x0A))
        {
            pLine[--Length] = 0;
        }
    }

    /*****************************************************************************
        Routine:     GetColumnKind
    ------------------------------------------------------------------------------
        Description:
                    Determines what data is stored in a column by its name.
                    Unknown columns like CrDate and CrTime are ignored because
                    TFileInfo keeps no such data

        Arguments:
                    Field - [in] name of a column

        Return Value:
                    Kind of the column

    *****************************************************************************/

    ColumnKind GetColumnKind(const TStringView<TChar> &Field) const
    {
        if (IsColumnName(Field, _pStringOperations->EXT_COLUMN))
        {
            return ColumnKind::EXT;
        }

        if (IsColumnName(Field, _pStringOperations->SIZE_COLUMN))
        {
            return ColumnKind::SIZE;
        }

        if (IsColumnName(Field, _pStringOperations->DATE_COLUMN))
        {
            return ColumnKind::DATE;
        }

        if (IsColumnName(Field, _pStringOperations->TIME_COLUMN))
        {
            return ColumnKind::TIME;
        }

        if (IsColumnName(Field, _pStringOperations->ATTR_COLUMN))
        {
            return ColumnKind::ATTR;
        }

        return ColumnKind::IGNORED;
    }

    /*****************************************************************************
        Routine:     IsColumnName
    ------------------------------------------------------------------------------
        Description:
                    Compares a column name with an expected one. Names are
                    compared completely to distinguish Date and CrDate columns

        Arguments:
                    Field       - [in] name of a column
                    pColumnName - [in] expected name of the column

        Return Value:
                    true if the names are equal

    *****************************************************************************/

    bool IsColumnName(const TStringView<TChar> &Field, const TChar *pColumnName) const
    {
        const TStringView<TChar> Name = _FieldConverter.TrimField(Field);
        const size_t NameLength = _pStringOperations->StrLen(pColumnName);

        return Name.size() == NameLength &&
            _pStringOperations->StrNCaseInsensitiveCmp(Name.data(), pColumnName, NameLength) == 0;
    }
};
