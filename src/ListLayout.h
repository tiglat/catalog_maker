#pragma once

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