#pragma once

#include <string>
#include <string_view>

#include "windows.h"

#include "GlobalVars.h"
#include "IStringOperations.h"
#include "ICatalogLineParser.h"
#include "CatalogFieldConverter.h"

/*****************************************************************************
    Class:       AlignedTextLineParser
------------------------------------------------------------------------------
    Description:
                Parses lines of the column aligned text format of a file list.
                The format has a two line header: column names and a dividing
                line of dashes. A name of a directory ends with '\'.
                Every column has its own start position and width.

    Template parameters:
                TChar   - char type (char or WCHAR)
                TString - string type (std::string or std::wstring)

*****************************************************************************/
template <typename TChar, typename TString>
class AlignedTextLineParser : public ICatalogLineParser<TChar, TString>
{
private:

    // Max number of data columns in a file list
    static const USHORT LIST_COLUMN_NUMBER = 6;

    // Shows what header line is expected
    enum class State {
        READ_COLUMN_NAMES,
        READ_DIVIDER_LINE,
        READ_CONTENT
    };

    // Describes layout of a column in a list
    struct TColumnInfo
    {
        // start position of a column inside row
        USHORT StartIdx;

        // width of a column (how many chars we should read from StartIdx)
        USHORT Width;
    };

    // Pointer to proxy class with functions for string manipulation.
    // It could be object of AnsiStringOperations or WideStringOperations class.
    IStringOperations<TChar, TString> *_pStringOperations;

    // Converts values of fields to the values of TFileInfo
    CatalogFieldConverter<TChar, TString> _FieldConverter;

    State _State = State::READ_COLUMN_NAMES;

    // Contains layout of all columns in a list
    TColumnInfo _ListInfo[LIST_COLUMN_NUMBER] = {0};

public:

    explicit AlignedTextLineParser(IStringOperations<TChar, TString> *pOps)
        : _pStringOperations(pOps), _FieldConverter(pOps)
    {
    }

    /*****************************************************************************
        Routine:     ParseHeaderLine
    ------------------------------------------------------------------------------
        Description:
                    Analyses the next header line of a list. The first line
                    contains column names, the second one is the dividing line
                    which defines width of every column

        Arguments:
                    pLine - [in] header line of a list

        Return Value:
                    true if the line matches the format

    *****************************************************************************/

    bool ParseHeaderLine(TChar *pLine) override
    {
        if (_State == State::READ_COLUMN_NAMES)
        {
            if (!ParseColumnNamesLine(pLine))
            {
                return false;
            }

            _State = State::READ_DIVIDER_LINE;

            return true;
        }

        if (!ParseDividerLine(pLine))
        {
            return false;
        }

        _State = State::READ_CONTENT;

        return true;
    }

    bool IsHeaderComplete() const override
    {
        return _State == State::READ_CONTENT;
    }

    /*****************************************************************************
        Routine:     ParseItemLine
    ------------------------------------------------------------------------------
        Description:
                    Extracts information about a file from a content line by
                    using the column descriptors

        Arguments:
                    pLine    - [in] content line of a list
                    FileInfo - [out] structure describing file in the string

        Return Value:
                    None

    *****************************************************************************/

    void ParseItemLine(TChar *pLine, TFileInfo<TChar> &FileInfo) override
    {
        const size_t LineLength = _pStringOperations->StrLen(pLine);

        // Columns are handled in the same order as they are stored in a list,
        // because the file extension is appended to the file name
        for (int col = 0; col < LIST_COLUMN_NUMBER; col++)
        {
            if (_ListInfo[col].StartIdx == 0)
            {
                continue;
            }

            const TStringView<TChar> Value = GetColumnValue(pLine, LineLength, _ListInfo[col]);

            switch (col)
            {
            case COL_NAME:
                SetName(Value, FileInfo);
                break;

            case COL_EXT:
                AppendExt(Value, FileInfo);
                break;

            case COL_SIZE:
                _FieldConverter.ApplySize(Value, FileInfo);
                break;

            case COL_DATE:
                _FieldConverter.ApplyDate(Value, FileInfo);
                break;

            case COL_TIME:
                _FieldConverter.ApplyTime(Value, FileInfo);
                break;

            case COL_ATTR:
                _FieldConverter.ApplyAttr(Value, FileInfo);
                break;
            }
        }
    }

private:

    /*****************************************************************************
        Routine:     ParseColumnNamesLine
    ------------------------------------------------------------------------------
        Description:
                    Analyses the first header line of a list and fills the array
                    of column descriptors which are used to read content lines

        Arguments:
                    pStr - [in] first header line of a list

        Return Value:
                    true if the line matches the format

    *****************************************************************************/

    bool ParseColumnNamesLine(TChar *pStr)
    {
        //======= find and handle column "File name" ============
        const TChar *pOffset = _pStringOperations->StrStr(pStr, _pStringOperations->FILE_NAME_COLUMN);

        // File name column is mandatory. If it is absent, parsing should be termitated
        if (pOffset == nullptr || pOffset != pStr)
        {
            return false;
        }

        _ListInfo[COL_NAME].StartIdx = 1;

        //======= find and handle other columns ============
        FindColumn(pStr, _pStringOperations->EXT_COLUMN, COL_EXT);
        FindColumn(pStr, _pStringOperations->SIZE_COLUMN, COL_SIZE);
        FindColumn(pStr, _pStringOperations->DATE_COLUMN, COL_DATE);
        FindColumn(pStr, _pStringOperations->TIME_COLUMN, COL_TIME);
        FindColumn(pStr, _pStringOperations->ATTR_COLUMN, COL_ATTR);

        return true;
    }

    /*****************************************************************************
        Routine:     FindColumn
    ------------------------------------------------------------------------------
        Description:
                    Finds start position of a column in the first header line.
                    Zero start position means that the column is absent

        Arguments:
                    pStr        - [in] first header line of a list
                    pColumnName - [in] name of the column to find
                    ColumnIdx   - [in] index of the column descriptor

        Return Value:
                    None

    *****************************************************************************/

    void FindColumn(const TChar *pStr, const TChar *pColumnName, int ColumnIdx)
    {
        const TChar *pOffset = _pStringOperations->StrStr(pStr, pColumnName);

        _ListInfo[ColumnIdx].StartIdx =
            pOffset ?
            (USHORT)(pOffset - pStr + 1) :
            0;
    }

    /*****************************************************************************
        Routine:     ParseDividerLine
    ------------------------------------------------------------------------------
        Description:
                    Analyses the dividing line of a list and calculates width of
                    every column as distance to the next column

        Arguments:
                    pStr - [in] dividing line of a list

        Return Value:
                    true if the line matches the format

    *****************************************************************************/

    bool ParseDividerLine(TChar *pStr)
    {
        // wrong file
        // File name column is mandatory. If it is absent, parsing should be termitated
        if (_ListInfo[COL_NAME].StartIdx == 0)
        {
            return false;
        }

        // Skip the last column Attr, because its width is always constant
        for (int col = 0; col < COL_ATTR; col++)
        {
            if (_ListInfo[col].StartIdx)
            {
                const TChar *pColStart = &pStr[_ListInfo[col].StartIdx - 1];
                const TChar *pColEnd = _pStringOperations->StrChr(pColStart, ' ');

                if (pColEnd == nullptr)
                {
                    return false;
                }

                _ListInfo[col].Width = static_cast<USHORT>(pColEnd - pColStart);
            }
        }

        _ListInfo[COL_ATTR].Width = 4;

        return true;
    }

    /*****************************************************************************
        Routine:     GetColumnValue
    ------------------------------------------------------------------------------
        Description:
                    Extracts a value of a column from a content line. A column
                    which is out of the line is treated as empty one

        Arguments:
                    pLine      - [in] content line of a list
                    LineLength - [in] length of the line in chars
                    Column     - [in] descriptor of the column

        Return Value:
                    Value of the column

    *****************************************************************************/

    TStringView<TChar> GetColumnValue(const TChar *pLine, size_t LineLength, const TColumnInfo &Column)
    {
        const size_t StartIdx = Column.StartIdx - 1;

        if (StartIdx >= LineLength)
        {
            return TStringView<TChar>();
        }

        const size_t AvailableLength = LineLength - StartIdx;
        const size_t Length = Column.Width < AvailableLength ? Column.Width : AvailableLength;

        return TStringView<TChar>(&pLine[StartIdx], Length);
    }

    /*****************************************************************************
        Routine:     SetName
    ------------------------------------------------------------------------------
        Description:
                    Stores the file name from the name column. A name of
                    a directory ends with '\'

        Arguments:
                    Value    - [in] value of the name column
                    FileInfo - [out] structure describing file in the string

        Return Value:
                    None

    *****************************************************************************/

    void SetName(const TStringView<TChar> &Value, TFileInfo<TChar> &FileInfo)
    {
        const TStringView<TChar> Name = _FieldConverter.TrimField(Value);

        _FieldConverter.CopyName(Name, FileInfo.Name);

        if (!Name.empty() && Name[Name.length() - 1] == '\\')
        {
            FileInfo.Attr |= 0x10;
        }
    }

    /*****************************************************************************
        Routine:     AppendExt
    ------------------------------------------------------------------------------
        Description:
                    Appends the file extension from the extension column to the
                    file name if the extension is not empty

        Arguments:
                    Value    - [in] value of the extension column
                    FileInfo - [out] structure describing file in the string

        Return Value:
                    None

    *****************************************************************************/

    void AppendExt(const TStringView<TChar> &Value, TFileInfo<TChar> &FileInfo)
    {
        const TStringView<TChar> Ext = _FieldConverter.TrimField(Value);

        _FieldConverter.AppendExtToName(FileInfo.Name, Ext);
    }
};
