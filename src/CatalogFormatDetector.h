#pragma once

#include <optional>

#include "windows.h"

#include "GlobalVars.h"
#include "IStringOperations.h"

/*****************************************************************************
    Class:       CatalogFormatDetector
------------------------------------------------------------------------------
    Description:
                Detects the format of a catalog file by its first lines.
                A format is stored in the file itself and doesn't depend on the
                current configuration, so it should be detected by the content.

    Template parameters:
                TChar   - char type (char or WCHAR)
                TString - string type (std::string or std::wstring)

*****************************************************************************/
template <typename TChar, typename TString>
class CatalogFormatDetector
{
private:

    // Pointer to proxy class with functions for string manipulation.
    // It could be object of AnsiStringOperations or WideStringOperations class.
    IStringOperations<TChar, TString> *_pStringOperations;

public:

    explicit CatalogFormatDetector(IStringOperations<TChar, TString> *pOps)
        : _pStringOperations(pOps)
    {
    }

    /*****************************************************************************
        Routine:     Detect
    ------------------------------------------------------------------------------
        Description:
                    Detects the format of a catalog file. The first line is the
                    column names line of both formats. The second line is needed
                    only if the list contains the name column alone, because the
                    text format has a dividing line of dashes after the header

        Arguments:
                    pFirstLine  - [in] first line of a catalog file
                    pSecondLine - [in] second line of a catalog file or nullptr
                                       if the file has one line only

        Return Value:
                    Detected format or std::nullopt if it is not a file list

    *****************************************************************************/

    std::optional<CatalogFormat> Detect(const TChar *pFirstLine, const TChar *pSecondLine) const
    {
        if (pFirstLine == nullptr)
        {
            return std::nullopt;
        }

        const TChar *pOffset = _pStringOperations->StrStr(pFirstLine, _pStringOperations->FILE_NAME_COLUMN);

        // the first column of any list is the file name column
        if (pOffset == nullptr || pOffset != pFirstLine)
        {
            return std::nullopt;
        }

        // the delimiter never appears in a file name
        if (_pStringOperations->StrChr(pFirstLine, _pStringOperations->CSV_DELIMITER) != nullptr)
        {
            return CatalogFormat::FORMAT_DELIMITED;
        }

        // other columns of a text list follow the name column
        if (GetTextLength(pFirstLine) > _pStringOperations->StrLen(_pStringOperations->FILE_NAME_COLUMN))
        {
            return CatalogFormat::FORMAT_ALIGNED_TEXT;
        }

        // the list contains the name column alone, so the second line is the
        // only source of information about the format
        if (pSecondLine != nullptr && IsDividingLine(pSecondLine))
        {
            return CatalogFormat::FORMAT_ALIGNED_TEXT;
        }

        return CatalogFormat::FORMAT_DELIMITED;
    }

private:

    /*****************************************************************************
        Routine:     GetTextLength
    ------------------------------------------------------------------------------
        Description:
                    Calculates length of a line without trailing spaces and
                    end of line characters

        Arguments:
                    pLine - [in] line of a catalog file

        Return Value:
                    Line length without trailing spaces

    *****************************************************************************/

    size_t GetTextLength(const TChar *pLine) const
    {
        size_t Length = _pStringOperations->StrLen(pLine);

        while (Length > 0 && IsSpaceOrEndOfLine(pLine[Length - 1]))
        {
            --Length;
        }

        return Length;
    }

    /*****************************************************************************
        Routine:     IsDividingLine
    ------------------------------------------------------------------------------
        Description:
                    Determines if a line is the dividing line of the text
                    format. Such line contains dashes and spaces only and ends
                    with the indent which follows the dashes of the last column
                    (see TextLineGenerator::GetDividingLine)

        Arguments:
                    pLine - [in] line of a catalog file

        Return Value:
                    true if the line is a dividing line

    *****************************************************************************/

    bool IsDividingLine(const TChar *pLine) const
    {
        size_t Length = _pStringOperations->StrLen(pLine);

        while (Length > 0 && (pLine[Length - 1] == 0x0D || pLine[Length - 1] == 0x0A))
        {
            --Length;
        }

        // the dividing line always finishes with the indent after the dashes
        if (Length == 0 || pLine[Length - 1] != ' ')
        {
            return false;
        }

        for (size_t i = 0; i < Length; i++)
        {
            if (pLine[i] != '-' && pLine[i] != ' ')
            {
                return false;
            }
        }

        return true;
    }

    static bool IsSpaceOrEndOfLine(TChar Ch)
    {
        return Ch == ' ' || Ch == 0x0D || Ch == 0x0A;
    }
};
