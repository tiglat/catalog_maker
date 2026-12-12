#pragma once

#include "windows.h"

#include "GlobalVars.h"

/*****************************************************************************
    Class:       ICatalogLineParser
------------------------------------------------------------------------------
    Description:
                Interface of a parser of catalog file lines. A parser detects
                the header of its own format and extracts file information
                from content lines.

    Template parameters:
                TChar   - char type (char or WCHAR)
                TString - string type (std::string or std::wstring)

*****************************************************************************/
template <typename TChar, typename TString>
class ICatalogLineParser
{
public:
    virtual ~ICatalogLineParser() = default;

    // Analyses the next header line of a list.
    // Returns false if the line doesn't match the format.
    virtual bool ParseHeaderLine(TChar* pLine) = 0;

    // Shows if all header lines are parsed and content lines can be read
    virtual bool IsHeaderComplete() const = 0;

    // Extracts information about the next file of a list
    virtual void ParseItemLine(TChar* pLine, TFileInfo<TChar>& FileInfo) = 0;
};
