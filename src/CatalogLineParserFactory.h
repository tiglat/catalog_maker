#pragma once

#include <memory>

#include "GlobalVars.h"
#include "IStringOperations.h"
#include "ICatalogLineParser.h"
#include "AlignedTextLineParser.h"
#include "CsvLineParser.h"

/*****************************************************************************
    Class:       CatalogLineParserFactory
------------------------------------------------------------------------------
    Description:
                Factory class. Creates a parser of the detected format of
                a catalog file.

    Template parameters:
                TChar   - char type (char or WCHAR)
                TString - string type (std::string or std::wstring)

*****************************************************************************/
template <typename TChar, typename TString>
class CatalogLineParserFactory
{
public:

    /*****************************************************************************
        Routine:     Create
    ------------------------------------------------------------------------------
        Description:
                    Creates a parser of lines of the given catalog format

        Arguments:
                    Format - [in] detected format of a catalog file
                    pOps   - [in] string operations proxy (ANSI or Unicode)

        Return Value:
                    Parser of the catalog format

    *****************************************************************************/

    static std::unique_ptr<ICatalogLineParser<TChar, TString>> Create(
        CatalogFormat Format,
        IStringOperations<TChar, TString> *pOps)
    {
        if (Format == CatalogFormat::FORMAT_DELIMITED)
        {
            return std::make_unique<CsvLineParser<TChar, TString>>(pOps);
        }

        return std::make_unique<AlignedTextLineParser<TChar, TString>>(pOps);
    }
};
