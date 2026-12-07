#pragma once

#include <memory>
#include <string>

#include "windows.h"

#include "GlobalVars.h"
#include "IStringOperations.h"
#include "ILineGenerator.h"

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
    Class:       TextLineGenerator
------------------------------------------------------------------------------
    Description:
                Generates text lines (header, dividing line, footer, file and
                directory lines) which are written to the resulting file list.

    Template parameters:
                TFile   - type of file list item (FileListItem<TChar>)
                TChar   - char type (char or WCHAR)
                TString - string type (std::string or std::wstring)

*****************************************************************************/
template <typename TFile, typename TChar, typename TString>
class TextLineGenerator : public ILineGenerator<TFile, TChar, TString>
{
private:

    // Proxy class for string operations
    IStringOperations<TChar, TString> *_pStringOperations;
    TString _SourceFolder;
    TListLayout _Layout;
    USHORT _DirIndent = 0;

public:
    TextLineGenerator(
        IStringOperations<TChar, TString> *pOps,
        const TString &SourceFolder,
        TListLayout Layout)
        : _pStringOperations(pOps)
        , _SourceFolder(SourceFolder)
        , _Layout(Layout)
    {
    }

    TString GetCurrentFileLine(const TFile& FileInfo) override
    {
        TString result;

        if (FileInfo.iType == TYPE_DIRECTORY)
        {
            GetDirLine(result, FileInfo);
        }
        else
        {
            GetFileLine(result, FileInfo);
        }

        result += _pStringOperations->GetEndLineChars();

        return result;
    }

    TString GetHeaderLine() override
    {
        TString result;

        result += _pStringOperations->FILE_NAME_COLUMN;

        InsertIndent(result, _Layout.FileNameColWidth + 4 - result.length());

        if (g_ViewParam.bFileName)
        {
            if (g_ViewParam.bExt && g_FormatParam.bExtSeparately)
            {
                result += _pStringOperations->EXT_COLUMN;
                InsertIndent(result, _Layout.FileExtColWidth);
            }

            if (g_ViewParam.bSize)
            {
                result += _pStringOperations->SIZE_COLUMN;
                // Column name has length 4, distance between columns 3 
                InsertIndent(result, _Layout.SizeColWidth - 4 + 3);
            }

            if (g_ViewParam.bDate)
            {
                result += _pStringOperations->DATE_COLUMN;
                InsertIndent(result, 8);
            }

            if (g_ViewParam.bTime)
            {
                result += _pStringOperations->TIME_COLUMN;
                InsertIndent(result, 6);
            }

            if (g_ViewParam.bCreationDateTime && g_ViewParam.bDate)
            {
                result += _pStringOperations->CREATION_DATE_COLUMN;
                InsertIndent(result, 6);
            }

            if (g_ViewParam.bCreationDateTime && g_ViewParam.bTime)
            {
                result += _pStringOperations->CREATION_TIME_COLUMN;
                InsertIndent(result, 4);
            }

            if (g_ViewParam.bAttr)
            {
                result += _pStringOperations->ATTR_COLUMN;
            }
        }
        else if (g_ViewParam.bDirName && g_ViewParam.bApplyToDirs)
        {
            if (g_ViewParam.bDirSize)
            {
                result += _pStringOperations->SIZE_COLUMN;
                InsertIndent(result, _Layout.SizeColWidth - 4 + 3);
            }

            if (g_ViewParam.bDate)
            {
                result += _pStringOperations->DATE_COLUMN;
                InsertIndent(result, 8);
            }

            if (g_ViewParam.bTime)
            {
                result += _pStringOperations->TIME_COLUMN;
                InsertIndent(result, 6);
            }

            if (g_ViewParam.bCreationDateTime && g_ViewParam.bDate)
            {
                result += _pStringOperations->CREATION_DATE_COLUMN;
                InsertIndent(result, 6);
            }

            if (g_ViewParam.bCreationDateTime && g_ViewParam.bTime)
            {
                result += _pStringOperations->CREATION_TIME_COLUMN;
                InsertIndent(result, 4);
            }

            if (g_ViewParam.bAttr)
            {
                result += _pStringOperations->ATTR_COLUMN;
            }
        }

        result += _pStringOperations->GetEndLineChars();
        return result;
    }

    TString GetDividingLine() override
    {
        TString result;

        InsertChar(result, '-', _Layout.FileNameColWidth);
        InsertIndent(result, 4);

        if ( g_ViewParam.bFileName )
        {
            if ( g_ViewParam.bExt && g_FormatParam.bExtSeparately )
            {
                InsertChar(result, '-', _Layout.FileExtColWidth);
                InsertIndent(result, 3);
            }

            if (g_ViewParam.bSize)
            {
                InsertChar(result, '-', _Layout.SizeColWidth);
                InsertIndent(result, 3);
            }

            if (g_ViewParam.bDate)
            {
                InsertChar(result, '-', 10);
                InsertIndent(result, 2);
            }

            if ( g_ViewParam.bTime )
            {
                InsertChar(result, '-', 8);
                InsertIndent(result, 2);
            }

            if ( g_ViewParam.bCreationDateTime && g_ViewParam.bDate )
            {
                InsertChar(result, '-', 10);
                InsertIndent(result, 2);
            }

            if ( g_ViewParam.bCreationDateTime && g_ViewParam.bTime )
            {
                InsertChar(result, '-', 8);
                InsertIndent(result, 2);
            }

            if ( g_ViewParam.bAttr )
            {
                InsertChar(result, '-', 4);
            }
            
        }
        else if ( g_ViewParam.bDirName && g_ViewParam.bApplyToDirs )
        {
            if (g_ViewParam.bDirSize)
            {
                InsertChar(result, '-', _Layout.SizeColWidth);
                InsertIndent(result, 3);
            }

            if (g_ViewParam.bDate)
            {
                InsertChar(result, '-', 10);
                InsertIndent(result, 2);
            }

            if (g_ViewParam.bTime)
            {
                InsertChar(result, '-', 8);
                InsertIndent(result, 2);
            }

            if ( g_ViewParam.bCreationDateTime && g_ViewParam.bDate )
            {
                InsertChar(result, '-', 10);
                InsertIndent(result, 2);
            }

            if ( g_ViewParam.bCreationDateTime && g_ViewParam.bTime )
            {
                InsertChar(result, '-', 8);
                InsertIndent(result, 2);
            }

            if (g_ViewParam.bAttr)
            {
                InsertChar(result, '-', 4);
            }
        }

        result += _pStringOperations->GetEndLineChars();
        return result;
    }

    TString GetFooterLine() override
    {
        TString result;

        // print total size and number of the files
        if (g_ViewParam.bFileName)
        {
            result += _pStringOperations->FOOTER_TOTAL_FILES;
            result += _pStringOperations->ConvertIntToString(_Layout.TotalFiles);

            if (g_ViewParam.bSize)
            {
                result += _pStringOperations->FOOTER_TOTAL_SIZE;
                result += _pStringOperations->ConvertFileSizeToString(_Layout.TotalSize);
            }

            // don't include symbol '\r' in order to read 
            // the list file easier
            result += '\n';
        }

        return result;
    }

private:


    void GetDirLine(TString &str, const TFile& FileInfo)
    {
        if (g_ViewParam.bDirName)
        {
            if (g_FormatParam.bIndentAll)
            {
                _DirIndent = _pStringOperations->StrNChr(FileInfo.pPath, '\\') - 1;
                _DirIndent = (_DirIndent) * g_FormatParam.Width;
            }

            InsertIndent(str, _DirIndent);

            if (g_ViewParam.bApplyToDirs && g_ViewParam.bFullName)
            {
                // print full name including path
                str += _SourceFolder;
            }

            str += FileInfo.pPath;

            if (g_ViewParam.bApplyToDirs)
            {
                // make indent to get next column
                InsertIndent(str, _Layout.FileNameColWidth + 4 - str.length());

                if (g_ViewParam.bFileName && g_ViewParam.bExt && g_FormatParam.bExtSeparately)
                {
                    InsertIndent(str, _Layout.FileExtColWidth + 3);
                }

                // make empty indent, don't print size
                if (g_ViewParam.bFileName && g_ViewParam.bSize && !g_ViewParam.bDirSize)
                {
                    InsertIndent(str, _Layout.SizeColWidth + 3);
                }

                // print dir size
                if (g_ViewParam.bDirSize)
                {
                    auto intStr = _pStringOperations->ConvertFileSizeToString(FileInfo.iSize);
                    size_t len = intStr.length();
                    InsertIndent(str, _Layout.SizeColWidth - len);
                    str += intStr;
                    InsertIndent(str, 3);
                }

                // print file date and time
                if (g_ViewParam.bDate || g_ViewParam.bTime)
                {
                    InsertDateTime(str, FileInfo);
                }

                // print file creation date
                if (g_ViewParam.bCreationDateTime && (g_ViewParam.bDate || g_ViewParam.bTime))
                {
                    InsertCreationDateTime(str, FileInfo);
                }

                // print file attributes
                if (g_ViewParam.bAttr)
                {
                    InsertAttributeChars(str, FileInfo);
                }
            }
        }
    }

    void GetFileLine(TString &str, const TFile& FileInfo)
    {
        size_t len = 0;

        if (g_ViewParam.bFileName)
        {
            if (g_FormatParam.bIndentAll || g_FormatParam.bIndentFiles)
            {
                if (FileInfo.pPath != nullptr)
                {
                    InsertIndent(str, _DirIndent + g_FormatParam.Width);
                }
            }

            // print file path
            if (g_ViewParam.bFullName)
            {
                str += _SourceFolder;
                if (FileInfo.pPath != nullptr)
                {
                    str += FileInfo.pPath;
                    str += '\\';
                }
            }

            // print file name
            if (FileInfo.pName != nullptr)
            {
                str += FileInfo.pName;
            }

            // print file extension with file name
            if (g_ViewParam.bExt && FileInfo.pExt && !g_FormatParam.bExtSeparately)
            {
                str += '.';
                str += FileInfo.pExt;
            }

            InsertIndent(str, _Layout.FileNameColWidth + 4 - str.length());

            // print file extension separately
            if (g_ViewParam.bExt && FileInfo.pExt && g_FormatParam.bExtSeparately)
            {
                str += FileInfo.pExt;
                len = _pStringOperations->StrLen(FileInfo.pExt);
            }

            if (g_ViewParam.bExt && g_FormatParam.bExtSeparately)
            {
                InsertIndent(str, _Layout.FileExtColWidth + 3 - len);
            }

            // print file size
            if (g_ViewParam.bSize)
            {
                auto intStr = _pStringOperations->ConvertFileSizeToString(FileInfo.iSize);
                len = intStr.length();
                InsertIndent(str, _Layout.SizeColWidth - len);
                str += intStr;
                InsertIndent(str, 3);
            }

            // print file date and time
            if (g_ViewParam.bDate || g_ViewParam.bTime)
            {
                InsertDateTime(str, FileInfo);
            }

            // print file creation date and time
            if (g_ViewParam.bCreationDateTime && (g_ViewParam.bDate || g_ViewParam.bTime))
            {
                InsertCreationDateTime(str, FileInfo);
            }

            // print file attributes
            if (g_ViewParam.bAttr)
            {
                InsertAttributeChars(str, FileInfo);
            }
        }
    }


    void InsertIndent(TString& str, size_t num)
    {
        for (size_t i = 0; i < num; i++)
        {
            str += ' ';
        }
    }

    void InsertChar(TString& str, TChar ch, USHORT num)
    {
        for (USHORT i = 0; i < num; i++)
        {
            str += ch;
        }
    }

    void InsertAttributeChars(TString& str, const TFile& FileInfo)
    {
        str += (FileInfo.Attr & FILE_ATTRIBUTE_READONLY) ? 'r' : '-';
        str += (FileInfo.Attr & FILE_ATTRIBUTE_ARCHIVE)  ? 'a' : '-';
        str += (FileInfo.Attr & FILE_ATTRIBUTE_HIDDEN)   ? 'h' : '-';
        str += (FileInfo.Attr & FILE_ATTRIBUTE_SYSTEM)   ? 's' : '-';
    }

    void InsertDateTime(TString& str, const TFile& FileInfo)
    {
        SYSTEMTIME FileTime;
        FILETIME LocalFileTime;

        FileTimeToLocalFileTime(&FileInfo.DateTime, &LocalFileTime);
        FileTimeToSystemTime(&LocalFileTime, &FileTime);

        if (g_ViewParam.bDate)
        {
            str += _pStringOperations->ConvertDateToString(FileTime);
            InsertIndent(str, 2);
        }

        if (g_ViewParam.bTime)
        {
            str += _pStringOperations->ConvertTimeToString(FileTime);
            InsertIndent(str, 2);
        }
    }

    void InsertCreationDateTime(TString& str, const TFile& FileInfo)
    {
        SYSTEMTIME FileTime;
        FILETIME LocalFileTime;

        FileTimeToLocalFileTime(&FileInfo.CreationDateTime, &LocalFileTime);
        FileTimeToSystemTime(&LocalFileTime, &FileTime);

        if (g_ViewParam.bDate)
        {
            str += _pStringOperations->ConvertDateToString(FileTime);
            InsertIndent(str, 2);
        }

        if (g_ViewParam.bTime)
        {
            str += _pStringOperations->ConvertTimeToString(FileTime);
            InsertIndent(str, 2);
        }
    }
};

