#pragma once

#include <memory>


/*****************************************************************************
    Class:       ILineGenerator
------------------------------------------------------------------------------
    Description:
                Interface of a generator of text lines which are written
                to the resulting file list.

    Template parameters:
                TFile   - type of file list item (FileListItem<TChar>)
                TChar   - char type (char or WCHAR)
                TString - string type (std::string or std::wstring)

*****************************************************************************/
template <typename TFile, typename TChar, typename TString>
class ILineGenerator
{
public:
    virtual ~ILineGenerator() = default;

    virtual TString GetHeaderLine() = 0;
    virtual TString GetDividingLine() = 0;
    virtual TString GetFooterLine() = 0;
    virtual TString GetCurrentFileLine(const TFile* pFileInfo) = 0;
};
