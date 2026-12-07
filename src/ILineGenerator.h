#pragma once

#include <memory>

#include "windows.h"

/*****************************************************************************
    Struct:      TListLayout
------------------------------------------------------------------------------
    Description:
                Aggregated statistics of the file list data which are used
                by line generators to layout the resulting catalog.

*****************************************************************************/
struct TListLayout {
    // Maximum length of file name column. Take into account indent length.
    USHORT  FileNameColWidth = 0;

    // Maximum length of file extension column. 
    USHORT  FileExtColWidth = 0;

    // Maximum length of size column. 
    USHORT  SizeColWidth = 0;

    // Total size of all files included in the list
    DWORD64	TotalSize = 0;

    // Number of files included in the list
    DWORD   TotalFiles = 0;
};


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
    virtual TString GetCurrentFileLine(const TFile& FileInfo) = 0;
};
