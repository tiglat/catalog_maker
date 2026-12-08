#pragma once

#include <string>

#include "windows.h"

#include "GlobalVars.h"
#include "IStringOperations.h"
#include "ILineGenerator.h"

/*****************************************************************************
    Class:       CsvLineGenerator
------------------------------------------------------------------------------
    Description:
                Generates lines of the delimiter-separated format.
                Columns are separated with IStringOperations::CSV_DELIMITER ('|'),
                which cannot appear in Windows file names, so no quoting is needed.
                The first field (file or directory name) is never empty.
                There is no dividing line and no footer in this format.

*****************************************************************************/

template <typename TFile, typename TChar, typename TString>
class CsvLineGenerator : public ILineGenerator<TFile, TChar, TString>
{
private:
    IStringOperations<TChar, TString> *_pOps;
    TString _SourceFolder;

public:
    CsvLineGenerator(IStringOperations<TChar, TString> *pOps, const TString& SourceFolder)
        : _pOps(pOps), _SourceFolder(SourceFolder)
    {
    }

    TString GetHeaderLine() override
    {
        TString result;

        AddField(result, _pOps->FILE_NAME_COLUMN);

        if (HasExtColumn())
        {
            AddField(result, _pOps->EXT_COLUMN);
        }

        if (HasSizeColumn())
        {
            AddField(result, _pOps->SIZE_COLUMN);
        }

        if (g_ViewParam.bDate)
        {
            AddField(result, _pOps->DATE_COLUMN);
        }

        if (g_ViewParam.bTime)
        {
            AddField(result, _pOps->TIME_COLUMN);
        }

        if (g_ViewParam.bCreationDateTime && g_ViewParam.bDate)
        {
            AddField(result, _pOps->CREATION_DATE_COLUMN);
        }

        if (g_ViewParam.bCreationDateTime && g_ViewParam.bTime)
        {
            AddField(result, _pOps->CREATION_TIME_COLUMN);
        }

        if (g_ViewParam.bAttr)
        {
            AddField(result, _pOps->ATTR_COLUMN);
        }

        result += _pOps->GetEndLineChars();
        return result;
    }

    TString GetDividingLine() override
    {
        return TString();
    }

    TString GetFooterLine() override
    {
        return TString();
    }

    TString GetCurrentFileLine(const TFile& FileInfo) override
    {
        TString result;
        const bool IsDir = (FileInfo.iType == FileType::FTYPE_DIRECTORY);

        // dates, attributes and dir size are printed for dirs only if "apply to dirs" is on
        const bool PrintMeta = !IsDir || g_ViewParam.bApplyToDirs;

        AddField(result, GetName(FileInfo, IsDir));

        if (HasExtColumn())
        {
            TString Ext;
            if (!IsDir && FileInfo.pExt != nullptr)
            {
                Ext = FileInfo.pExt;
            }
            AddField(result, Ext);
        }

        if (HasSizeColumn())
        {
            TString Size;
            if (!IsDir || g_ViewParam.bDirSize)
            {
                Size = _pOps->ConvertFileSizeToString(FileInfo.iSize);
            }
            AddField(result, Size);
        }

        if (g_ViewParam.bDate || g_ViewParam.bTime)
        {
            AddDateTime(result, FileInfo.DateTime, PrintMeta);
        }

        if (g_ViewParam.bCreationDateTime && (g_ViewParam.bDate || g_ViewParam.bTime))
        {
            AddDateTime(result, FileInfo.CreationDateTime, PrintMeta);
        }

        if (g_ViewParam.bAttr)
        {
            AddField(result, GetAttrString(FileInfo, PrintMeta));
        }

        result += _pOps->GetEndLineChars();
        return result;
    }

private:

    bool HasExtColumn() const
    {
        return g_ViewParam.bFileName && g_ViewParam.bExt && g_FormatParam.bExtSeparately;
    }

    bool HasSizeColumn() const
    {
        return g_ViewParam.bFileName ? (g_ViewParam.bSize != FALSE) : (g_ViewParam.bDirSize != FALSE);
    }

    // The first field (name) is never empty, so an empty line means "first field"
    // and no delimiter is needed before it.
    void AddField(TString &Line, const TString &Value)
    {
        if (!Line.empty())
        {
            Line += _pOps->CSV_DELIMITER;
        }

        Line += Value;
    }

    TString GetName(const TFile& FileInfo, bool IsDir)
    {
        TString name;

        if (IsDir)
        {
            if (g_ViewParam.bApplyToDirs && g_ViewParam.bFullName)
            {
                name += _SourceFolder;
            }

            if (FileInfo.pPath != nullptr)
            {
                name += FileInfo.pPath;
            }

            return name;
        }

        if (g_ViewParam.bFullName)
        {
            name += _SourceFolder;

            if (FileInfo.pPath != nullptr)
            {
                name += FileInfo.pPath;
                name += '\\';
            }
        }

        if (FileInfo.pName != nullptr)
        {
            name += FileInfo.pName;
        }

        if (g_ViewParam.bExt && FileInfo.pExt != nullptr && !g_FormatParam.bExtSeparately)
        {
            name += '.';
            name += FileInfo.pExt;
        }

        return name;
    }

    TString GetAttrString(const TFile& FileInfo, bool Print)
    {
        TString Attr;

        if (Print)
        {
            Attr += (FileInfo.Attr & FILE_ATTRIBUTE_READONLY) ? 'r' : '-';
            Attr += (FileInfo.Attr & FILE_ATTRIBUTE_ARCHIVE)  ? 'a' : '-';
            Attr += (FileInfo.Attr & FILE_ATTRIBUTE_HIDDEN)   ? 'h' : '-';
            Attr += (FileInfo.Attr & FILE_ATTRIBUTE_SYSTEM)   ? 's' : '-';
        }

        return Attr;
    }

    // Appends date and/or time fields without trailing spaces.
    void AddDateTime(TString &Line, const FILETIME &Source, bool Print)
    {
        SYSTEMTIME LocalTime = {0};

        if (Print)
        {
            FILETIME LocalFileTime = {0};
            FileTimeToLocalFileTime(&Source, &LocalFileTime);
            FileTimeToSystemTime(&LocalFileTime, &LocalTime);
        }

        if (g_ViewParam.bDate)
        {
            AddField(Line, Print ? _pOps->ConvertDateToString(LocalTime) : TString());
        }

        if (g_ViewParam.bTime)
        {
            AddField(Line, Print ? _pOps->ConvertTimeToString(LocalTime) : TString());
        }
    }

};
