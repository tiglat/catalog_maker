/*****************************************************************************
**
**  FILE   :	CatalogMaker.cpp
**
**  PURPOSE:	Plugin for Windows Commander 5.0
**				Creates file and directory lists
**
**	Author:		Konstantin Polyakov
**
*****************************************************************************/

#include "wcxapi.h"
#include "resource.h" 

#include <string>
#include "stdio.h"
#include "locale.h"
#include "commctrl.h"

#include "GlobalVars.h"
#include "SupportFunc.h"
#include "UIFunc.h"
#include "AnsiStringOperations.h"
#include "WideStringOperations.h"
#include "FileList.h"
#include "CatalogReader.h"
#include "CatalogFileWriter.h"
#include "TextLineGenerator.h"
#include "CsvLineGenerator.h"
#include "ListLayout.h"

using namespace std;


typedef struct _TReaderDesc {
    BOOL isUnicode;
    CatalogReader<char, std::string>   *pReaderA;
    CatalogReader<WCHAR, std::wstring> *pReaderW;
} TReaderDesc;

TReaderDesc g_CatalogReaderDesc;


/*****************************************************************************
    Routine:     CreateLineGenerator
------------------------------------------------------------------------------
    Description:
                Factory function. Creates a line generator implementation
                depending on the output format selected in the configuration.

    Arguments:
                pOps         - [in] string operations proxy (ANSI or Unicode)
                SourceFolder - [in] source folder passed by TotalCommander
                Layout       - [in] file list statistics used to layout columns

    Return Value:
                Line generator for the configured output format

*****************************************************************************/

template <typename TChar, typename TString>
std::unique_ptr<ILineGenerator<FileListItem<TChar>, TChar, TString>>
CreateLineGenerator(
    IStringOperations<TChar, TString>* pOps,
    const TString& SourceFolder,
    const TListLayout& Layout,
    bool Delimited )
{
    using TFile = FileListItem<TChar>;

    if (Delimited)
    {
        return std::make_unique<CsvLineGenerator<TFile, TChar, TString>>(
            pOps,
            SourceFolder);
    }

    return std::make_unique<TextLineGenerator<TFile, TChar, TString>>(
        pOps,
        SourceFolder,
        Layout);
}

/*****************************************************************************
    Routine:     WriteCatalog
------------------------------------------------------------------------------
    Description:
                Writes header, items and footer of the file list to the
                catalog file. Common for ANSI and Unicode variants.
                Text lines are produced by a line generator created via
                CreateLineGenerator factory function.
                Throws CatalogFileException on I/O errors.

    Arguments:
                pFileName    - [in] target file name
                List         - [in] file list to write
                SourceFolder - [in] source folder passed by TotalCommander
                pOps         - [in] string operations proxy (ANSI or Unicode)

    Return Value:
                SUCCESS

*****************************************************************************/

template <typename TChar, typename TString>
int WriteCatalog(
    const TChar* pFileName,
    FileList<TChar, TString>& List,
    const TString& SourceFolder,
    IStringOperations<TChar, TString>* pOps)
{
    CatalogFileWriter<TChar, TString> File(pFileName);

    auto pLineGenerator = CreateLineGenerator<TChar, TString>(pOps, SourceFolder, List.GetLayout(), g_FormatParam.OutputFormat == CatalogFormat::FORMAT_DELIMITED);

    File.Write(pLineGenerator->GetHeaderLine());

    // some formats don't have a dividing line
    const TString Divider = pLineGenerator->GetDividingLine();
    if (!Divider.empty())
    {
        File.Write(Divider);
    }

    for (List.First(); !List.IsEnd(); List.Next())
    {
        // tell Total Commander what file we are processing
        if constexpr (std::is_same_v<TChar, WCHAR>)
        {
            g_ProcessDataProcW(List.GetCurrentFileName(), (int)List.GetCurrentFileSize());
        }
        else
        {
            g_ProcessDataProc(List.GetCurrentFileName(), (int)List.GetCurrentFileSize());
        }

        File.Write(pLineGenerator->GetCurrentFileLine(List.GetCurrentRecord()));
    }

    File.Write(pLineGenerator->GetFooterLine());

    return SUCCESS;
}

/*****************************************************************************
    Routine:     GetPackerCaps
------------------------------------------------------------------------------
    Description: 
        GetPackerCaps tells WinCmd what features your packer plugin supports
  
    Arguments:  

    Return Value:


*****************************************************************************/

WCX_API int STDCALL
GetPackerCaps ()
{
    int 
        Options =
            PK_CAPS_NEW | 
            PK_CAPS_MODIFY | 
            PK_CAPS_MULTIPLE |
            //PK_CAPS_DELETE |
            PK_CAPS_OPTIONS;

    return Options;
}

/*****************************************************************************
    Routine:     SetupConfigFileNames
------------------------------------------------------------------------------
    Description: 
                This function is used to calculate ini file name 
  
    Arguments:  
                none

    Return Value:
                TRUE - success

*****************************************************************************/
BOOL SetupConfigFileName()
{
    if (strlen(g_pWorkingDir) != 0)
        return TRUE;

    if ( g_hinst == NULL )
    {
        g_hinst = GetModuleHandle(PLUGIN_NAME);
        if ( g_hinst == NULL ) 
            return FALSE;
    }

    DWORD rv = GetModuleFileName( g_hinst, g_pWorkingDir, PATH_LENGTH );
    if ( !rv ) 
        return FALSE;

    if (!RemoveFileName(g_pWorkingDir))
        return FALSE;

    return TRUE;
};

/*****************************************************************************
    Routine:     GetWildCardAsRegexW
------------------------------------------------------------------------------
    Description:
                Converts file mask from config param to wild card as
                regular expression 

    Arguments:
                none

    Return Value:
                regular expression of a wild card

*****************************************************************************/

std::wstring GetWildCardAsRegexW()
{
    WCHAR WildCardPatternWChar[MASK_LIST_LENGTH];
    memset(WildCardPatternWChar, 0, sizeof(WildCardPatternWChar));
    MultiByteToWideChar(CP_ACP, 0, g_ViewParam.sFileTypes, -1, WildCardPatternWChar, MASK_LIST_LENGTH);

    std::wstring WildCardPattern(WildCardPatternWChar);
    ConvertWildCardToRegexW(WildCardPattern);
    return WildCardPattern;
}

/*****************************************************************************
    Routine:     LoadConfigParams
------------------------------------------------------------------------------
    Description:
        load configuration parameters

    Arguments:

    Return Value:

*****************************************************************************/

void LoadConfigParams()
{
    if (g_hinst == NULL)
    {
        SetupConfigFileName();
        if (!ReadConfigData())
        {
            MessageBox(
                NULL,
                "Configuration data read error. Default settings will be used.",
                "Warning",
                MB_OK
            );
        }
    }
}

/*****************************************************************************
    Routine:     ConfirmOverwrite
------------------------------------------------------------------------------
    Description:
                Checks if the target file already exists. If it does, asks
                the user whether to overwrite it. Common for ANSI and Unicode
                variants of PackFiles.

    Arguments:
                pFileName - [in] name of the target file (ANSI or Unicode)

    Return Value:
                TRUE  - the file does not exist or the user agreed to overwrite
                FALSE - the user refused to overwrite the existing file

*****************************************************************************/

template <typename TChar>
BOOL ConfirmOverwrite(const TChar* pFileName)
{
    HANDLE hFindFile;

    if constexpr (std::is_same_v<TChar, WCHAR>)
    {
        WIN32_FIND_DATAW FileInfo = { 0 };
        hFindFile = FindFirstFileW(pFileName, &FileInfo);
    }
    else
    {
        WIN32_FIND_DATA FileInfo = { 0 };
        hFindFile = FindFirstFile(pFileName, &FileInfo);
    }

    // if file is not exist there is nothing to confirm
    if (hFindFile == INVALID_HANDLE_VALUE)
    {
        return TRUE;
    }

    FindClose(hFindFile);

    auto rv = MessageBox(
        NULL,
        "The file is already exist. Overwrite it?",
        "Warning",
        MB_YESNO | MB_ICONWARNING | MB_SYSTEMMODAL
    );

    // the dialog has Yes and No buttons only, so IDCANCEL is never returned
    return rv != IDNO;
}

/*****************************************************************************
    Routine:     PackFiles
------------------------------------------------------------------------------
    Description:
        PackFiles specifies what should happen when a user creates,
        or adds files to the archive.
        This is ANSI API function. It is used by old versions of TotalCommander.

    Arguments:

    Return Value:

*****************************************************************************/

WCX_API int STDCALL
PackFiles(
    char *PackedFile,
    char *SubPath,
    char *SrcPath,
    char *AddList,
    int Flags
)
{
    setlocale(LC_ALL, "");

    LoadConfigParams();

    if (!ConfirmOverwrite(PackedFile))
    {
        return SUCCESS;
    }

    // ------- create file list and write it -----------------------

    SetCurrentDirectory(SrcPath);

    try
    {
        string WildCardPattern(g_ViewParam.sFileTypes);
        ConvertWildCardToRegexA(WildCardPattern);
        basic_regex<char> WildCardAsRegex(WildCardPattern, std::regex_constants::icase);

        AnsiStringOperations ops;

        FileList<char, std::string> list(AddList, SrcPath, &ops, WildCardAsRegex);

        return WriteCatalog(PackedFile, list, std::string(SrcPath), &ops);
    }
    catch (const CatalogFileException& e)
    {
        return e.GetErrorCode();
    }
    catch (...)
    {
        return E_EWRITE;
    }
}

/*****************************************************************************
    Routine:     PackFilesW
------------------------------------------------------------------------------
    Description:
        PackFiles specifies what should happen when a user creates,
        or adds files to the archive.
        This is unicode API function. It is called by TotalCommander by default.

    Arguments:

    Return Value:

*****************************************************************************/

WCX_API int STDCALL
PackFilesW(
    WCHAR *PackedFile,
    WCHAR *SubPath,
    WCHAR *SrcPath,
    WCHAR *AddList,
    int Flags
)
{
    setlocale(LC_ALL, "");

    LoadConfigParams();

    if (!ConfirmOverwrite(PackedFile))
    {
        return SUCCESS;
    }

    // ------- create file list and write it -----------------------

    SetCurrentDirectoryW(SrcPath);

    try
    {
        std::basic_regex<WCHAR> WildCardAsRegex(GetWildCardAsRegexW(), std::regex_constants::icase);
        WideStringOperations ops;

        FileList<WCHAR, std::wstring> list(AddList, SrcPath, &ops, WildCardAsRegex);

        return WriteCatalog(PackedFile, list, std::wstring(SrcPath), &ops);
    }
    catch (const CatalogFileException& e)
    {
        return e.GetErrorCode();
    }
    catch (...)
    {
        return E_EWRITE;
    }
}

/*****************************************************************************
    Routine:     IsUnicodeFile
------------------------------------------------------------------------------
    Description:
        Determines if a file is in unicode format. 
        CatalogMaker creates list files in unicode with byte order mark in the
        beginning. So to find out file format we need to check BOM.

    Arguments:
        CatalogFile - descriptor of file to check

    Return Value:
        Type of file format

*****************************************************************************/

FileEncoding IsUnicodeFile(HANDLE CatalogFile)
{
    BOOL rv;
    DWORD BytesRead = 0;
    USHORT ByteOrderMark = 0xFEFF;
    USHORT ValueFromFile = 0;

    rv = ReadFile(CatalogFile, &ValueFromFile, sizeof(ValueFromFile), &BytesRead, NULL);

    if ( !rv || BytesRead == 0 ) 
    { 
        return FileEncoding::FE_WRONG;
    }


    if (ValueFromFile == ByteOrderMark)
    {
        return FileEncoding::FE_UNICODE;
    }
    else
    {
        SetFilePointer(CatalogFile, 0, NULL, FILE_BEGIN);
        return FileEncoding::FE_ANSI;
    }

}

/*****************************************************************************
    Routine:     OpenArchive
------------------------------------------------------------------------------
    Description:
        ANSI API function. It is used by old versions of TotalCommander.
        OpenArchive should perform all necessary operations
        when an archive is to be opened

    Arguments:

    Return Value:


*****************************************************************************/

WCX_API HANDLE STDCALL
OpenArchive(
    tOpenArchiveData *ArchiveData
)
{
    HANDLE CatalogFile;

    CatalogFile = CreateFile(
        ArchiveData->ArcName,
        GENERIC_READ,
        0,
        NULL,
        OPEN_EXISTING,
        FILE_ATTRIBUTE_NORMAL,
        NULL
    );

    if (CatalogFile == INVALID_HANDLE_VALUE)
    {
        ArchiveData->OpenResult = E_BAD_ARCHIVE;
        return 0;
    }

    static AnsiStringOperations ops;
    g_CatalogReaderDesc.isUnicode = false;
    g_CatalogReaderDesc.pReaderW = nullptr;
    g_CatalogReaderDesc.pReaderA = new CatalogReader<char, string>(CatalogFile, &ops);

    return CatalogFile;
}

/*****************************************************************************
    Routine:     OpenArchiveW
------------------------------------------------------------------------------
    Description:
        Unicode API function. It is used by TotalCommander by default.
        OpenArchive should perform all necessary operations
        when an archive is to be opened

    Arguments:

    Return Value:


*****************************************************************************/

WCX_API HANDLE STDCALL
OpenArchiveW(
    tOpenArchiveDataW *ArchiveData
)
{
    HANDLE CatalogFile;

    CatalogFile = CreateFileW(
        ArchiveData->ArcName,
        GENERIC_READ,
        0,
        NULL,
        OPEN_EXISTING,
        FILE_ATTRIBUTE_NORMAL,
        NULL
    );

    if (CatalogFile == INVALID_HANDLE_VALUE)
    {
        ArchiveData->OpenResult = E_BAD_ARCHIVE;
        return 0;
    }

    static WideStringOperations opsW;
    static AnsiStringOperations opsA;

    auto FileType = IsUnicodeFile(CatalogFile);

    if (FileType == FileEncoding::FE_UNICODE)
    {
        g_CatalogReaderDesc.isUnicode = true;
        g_CatalogReaderDesc.pReaderA = nullptr;
        g_CatalogReaderDesc.pReaderW = new CatalogReader<WCHAR, wstring>(CatalogFile, &opsW);
    }
    else if (FileType == FileEncoding::FE_ANSI)
    {
        g_CatalogReaderDesc.isUnicode = false;
        g_CatalogReaderDesc.pReaderW = nullptr;
        g_CatalogReaderDesc.pReaderA = new CatalogReader<char, string>(CatalogFile, &opsA);
    }
    else
    {
        ArchiveData->OpenResult = E_BAD_ARCHIVE;
        return 0;
    }

    return CatalogFile;
}

/*****************************************************************************
    Routine:     ReadHeader
------------------------------------------------------------------------------
    Description:
                Totalcmd calls ReadHeader to find out what files are in the archive.
                This function is called as long as the plugin returns no error - 
                the plugin must return one filename inside the archive per call

    Arguments:

    Return Value:


*****************************************************************************/

WCX_API	int STDCALL
ReadHeader(
    HANDLE hArcData,
    tHeaderData *HeaderData
)
{
    TFileInfo<char> FileInfo;

    if (!g_CatalogReaderDesc.isUnicode && g_CatalogReaderDesc.pReaderA != nullptr)
    {
        int rc = g_CatalogReaderDesc.pReaderA->ReadNext(FileInfo);
        if (rc != SUCCESS)
        {
            return rc;
        }
    }
    else
    {
        return E_UNKNOWN_FORMAT;
    }

    // tell WinCom what file we are processing now
    g_ProcessDataProc(FileInfo.Name, (int)FileInfo.iSize);

    // fill structure for WinComander
    HeaderData->FileAttr = FileInfo.Attr;
    HeaderData->PackSize = (int)FileInfo.iSize;
    HeaderData->UnpSize = (int)FileInfo.iSize;

    g_CatalogReaderDesc.pReaderA->GetFullFileName(FileInfo, HeaderData->FileName);

    // make date and time for Win Com
    if (FileInfo.Year)
    {
        DWORD time =
            FileInfo.Hour << 11 |
            FileInfo.Minute << 5 | FileInfo.Second / 2;

        DWORD date =
            (FileInfo.Year - 80) << 9 |
            (FileInfo.Month + 1) << 5 |
            FileInfo.Day;

        HeaderData->FileTime = date << 16 | time;
    }
    else
    {
        HeaderData->FileTime = 0;
    }

    return SUCCESS;
}

/*****************************************************************************
    Routine:     ReadHeaderEx
------------------------------------------------------------------------------
    Description: 
                WinCmd calls ReadHeaderEx 
                to find out what files are in the archive
                It is used with new version of TotalCmd to support files >2Gb
    Arguments:  

    Return Value:


*****************************************************************************/

WCX_API	int STDCALL 
    ReadHeaderEx (
        HANDLE hArcData, 
        tHeaderDataEx *HeaderDataEx
        )
{
    TFileInfo<char> FileInfo;

    if (!g_CatalogReaderDesc.isUnicode && g_CatalogReaderDesc.pReaderA != nullptr)
    {
        int rc = g_CatalogReaderDesc.pReaderA->ReadNext(FileInfo);
        if (rc != SUCCESS)
        {
            return rc;
        }
    }
    else
    {
        return E_UNKNOWN_FORMAT;
    }

    // tell WinCom what file we are processing now
    g_ProcessDataProc(FileInfo.Name, (int)FileInfo.iSize);

    // fill stucture for WinComander
    HeaderDataEx->FileAttr     = FileInfo.Attr;
    HeaderDataEx->PackSize     = (int)(FileInfo.iSize & 0x00000000FFFFFFFF);
    HeaderDataEx->PackSizeHigh = (int)(FileInfo.iSize >> 32);
    HeaderDataEx->UnpSize      = (int)(FileInfo.iSize & 0x00000000FFFFFFFF);
    HeaderDataEx->UnpSizeHigh  = (int)(FileInfo.iSize >> 32);

    g_CatalogReaderDesc.pReaderA->GetFullFileName(FileInfo, HeaderDataEx->FileName, PATH_LENGTH);

    // make date and time for Win Com
    if ( FileInfo.Year )
    {
        DWORD time = 
            FileInfo.Hour << 11 | 
            FileInfo.Minute << 5 | FileInfo.Second / 2;

        DWORD date = 
            (FileInfo.Year - 80) << 9 | 
            (FileInfo.Month + 1) << 5 | 
            FileInfo.Day;

        HeaderDataEx->FileTime = date << 16 | time;
    }
    else
    {
        HeaderDataEx->FileTime = 0;
    }

    return SUCCESS;
}

/*****************************************************************************
    Routine:     ReadHeaderExW
------------------------------------------------------------------------------
    Description:
                WinCmd always calls ReadHeaderExW to find out 
                what files are in the archive. It is called for both ANSI and Unicode files.
                That is why in the beginnig we should decide what kind of file we are processing.
                Other functions ReadHeader and ReadHeaderEx are used by old TotalCmd versions

    Arguments:

    Return Value:


*****************************************************************************/

WCX_API	int STDCALL
ReadHeaderExW(
    HANDLE hArcData,
    tHeaderDataExW *HeaderDataEx
)
{
    TFileInfo<WCHAR> FileInfo;

    if (g_CatalogReaderDesc.isUnicode && g_CatalogReaderDesc.pReaderW != nullptr)
    {
        int rc = g_CatalogReaderDesc.pReaderW->ReadNext(FileInfo);
        
        if (rc == SUCCESS)
        {
            // tell WinCom what file we are processing now
            g_ProcessDataProcW(FileInfo.Name, (int)FileInfo.iSize);

            // fill stucture for WinComander
            HeaderDataEx->FileAttr = FileInfo.Attr;
            HeaderDataEx->PackSize = (int)(FileInfo.iSize & 0x00000000FFFFFFFF);
            HeaderDataEx->PackSizeHigh = (int)(FileInfo.iSize >> 32);
            HeaderDataEx->UnpSize = (int)(FileInfo.iSize & 0x00000000FFFFFFFF);
            HeaderDataEx->UnpSizeHigh = (int)(FileInfo.iSize >> 32);

            g_CatalogReaderDesc.pReaderW->GetFullFileName(FileInfo, HeaderDataEx->FileName, PATH_LENGTH);

            // make date and time for Win Com
            if (FileInfo.Year)
            {
                DWORD time =
                    FileInfo.Hour << 11 |
                    FileInfo.Minute << 5 | FileInfo.Second / 2;

                DWORD date =
                    (FileInfo.Year - 80) << 9 |
                    (FileInfo.Month + 1) << 5 |
                    FileInfo.Day;

                HeaderDataEx->FileTime = date << 16 | time;
            }
            else
            {
                HeaderDataEx->FileTime = 0;
            }
        }

        return rc;
    }
    else if (!g_CatalogReaderDesc.isUnicode && g_CatalogReaderDesc.pReaderA != nullptr)
    {
        tHeaderDataEx HeaderData;
        auto rc = ReadHeaderEx(hArcData, &HeaderData);

        if (rc == SUCCESS)
        {
            // tell WinCom what file we are processing now
            g_ProcessDataProc(HeaderData.FileName, -100);

            HeaderDataEx->FileAttr = HeaderData.FileAttr;
            HeaderDataEx->PackSize = HeaderData.PackSize;
            HeaderDataEx->PackSizeHigh = HeaderData.PackSizeHigh;
            HeaderDataEx->UnpSize = HeaderData.UnpSize;
            HeaderDataEx->UnpSizeHigh = HeaderData.UnpSizeHigh;
            HeaderDataEx->FileTime = HeaderData.FileTime;
            MultiByteToWideChar(CP_ACP, 0, HeaderData.FileName, -1, HeaderDataEx->FileName, (int)wcslen(HeaderDataEx->FileName));
        }

        return rc;
    }
    else
    {
        return E_UNKNOWN_FORMAT;
    }
}

DWORD UpdateProgress(
    LARGE_INTEGER TotalFileSize,
    LARGE_INTEGER TotalBytesTransferred,
    LARGE_INTEGER StreamSize,
    LARGE_INTEGER StreamBytesTransferred,
    DWORD dwStreamNumber,
    DWORD dwCallbackReason,
    HANDLE hSourceFile,
    HANDLE hDestinationFile,
    LPVOID lpData
)
{
    int Percentage = TotalBytesTransferred.QuadPart > 0 ? (int)((TotalBytesTransferred.QuadPart * 100) / TotalFileSize.QuadPart) : 100;
    g_ProcessDataProc((char*)lpData, -Percentage);
    return PROGRESS_CONTINUE;
}


DWORD UpdateProgressW(
    LARGE_INTEGER TotalFileSize,
    LARGE_INTEGER TotalBytesTransferred,
    LARGE_INTEGER StreamSize,
    LARGE_INTEGER StreamBytesTransferred,
    DWORD dwStreamNumber,
    DWORD dwCallbackReason,
    HANDLE hSourceFile,
    HANDLE hDestinationFile,
    LPVOID lpData
)
{
    int Percentage = TotalBytesTransferred.QuadPart > 0 ? (int)((TotalBytesTransferred.QuadPart * 100) / TotalFileSize.QuadPart) : 100;
    g_ProcessDataProcW((WCHAR*)lpData, -Percentage);
    return PROGRESS_CONTINUE;
}


/*****************************************************************************
    Routine:     ProcessFile
------------------------------------------------------------------------------
    Description: 
        TotalCmd API function. 
        ProcessFile should unpack the specified file or 
        test the integrity of the archive.
  
    Arguments:  

    Return Value:


*****************************************************************************/

WCX_API int STDCALL 
    ProcessFile (
        HANDLE hArcData, 
        int Operation, 
        char *DestPath, 
        char *DestName
        )
{
    string DestinationFileName;
    char* SourceFileName;
    
    if ( Operation == PK_EXTRACT )
    {
        if (DestPath)
        {
            DestinationFileName += DestPath;
        }
        
        if (DestName)
        {
            DestinationFileName += DestName;
        }

        if (!g_CatalogReaderDesc.isUnicode && g_CatalogReaderDesc.pReaderA != nullptr)
        {
            SourceFileName = g_CatalogReaderDesc.pReaderA->GetCurrentFileName();
        }
        else
        {
            return E_UNKNOWN_FORMAT;
        }

        BOOL rc = CopyFileEx(SourceFileName, DestinationFileName.c_str(), (LPPROGRESS_ROUTINE)UpdateProgress, SourceFileName, NULL, 0);

        if (rc == FALSE)
        {
            return E_EWRITE;
        }

    }

    return SUCCESS;
}

/*****************************************************************************
    Routine:     ProcessFileW
------------------------------------------------------------------------------
    Description:
        TotalCmd API function. Unicode version.
        ProcessFile should unpack the specified file or
        test the integrity of the archive.

    Arguments:

    Return Value:


*****************************************************************************/

WCX_API int STDCALL
ProcessFileW(
    HANDLE  hArcData,
    int     Operation,
    WCHAR*  DestPath,
    WCHAR*  DestName
)
{
    static const wstring LongNamePrefix = L"\\\\?\\";
    wstring DestinationFileName;

    if (Operation == PK_EXTRACT)
    {
        size_t len = 0;

        if (DestPath) { len = wcslen(DestPath); }
        if (DestName) { len += wcslen(DestName); }
        if (len > MAX_PATH) { DestinationFileName += LongNamePrefix; }
        if (DestPath) { DestinationFileName += DestPath; }
        if (DestName) { DestinationFileName += DestName; }

        BOOL rc;

        if (g_CatalogReaderDesc.isUnicode && g_CatalogReaderDesc.pReaderW != nullptr)
        {
            WCHAR* SourceFileName;
            SourceFileName = g_CatalogReaderDesc.pReaderW->GetCurrentFileName();

            if (wcslen(SourceFileName) > MAX_PATH)
            {
                wstring FixedSourceFileName = LongNamePrefix + SourceFileName;
                rc = CopyFileExW(FixedSourceFileName.data(), DestinationFileName.c_str(), (LPPROGRESS_ROUTINE)UpdateProgressW, SourceFileName, NULL, 0);
            }
            else
            {
                rc = CopyFileExW(SourceFileName, DestinationFileName.c_str(), (LPPROGRESS_ROUTINE)UpdateProgressW, SourceFileName, NULL, 0);
            }
        }
        else if (!g_CatalogReaderDesc.isUnicode && g_CatalogReaderDesc.pReaderA != nullptr)
        {
            char* SourceFileName;
            WCHAR SourceFileNameW[PATH_LENGTH * 2] = {0};
            SourceFileName = g_CatalogReaderDesc.pReaderA->GetCurrentFileName();
            mbstowcs(SourceFileNameW, SourceFileName, strlen(SourceFileName) + 1);

            if (wcslen(SourceFileNameW) > MAX_PATH)
            {
                wstring FixedSourceFileName = LongNamePrefix + SourceFileNameW;
                rc = CopyFileExW(FixedSourceFileName.data(), DestinationFileName.c_str(), (LPPROGRESS_ROUTINE)UpdateProgressW, SourceFileNameW, NULL, 0);
            }
            else
            {
                rc = CopyFileExW(SourceFileNameW, DestinationFileName.c_str(), (LPPROGRESS_ROUTINE)UpdateProgressW, SourceFileNameW, NULL, 0);
            }
        }
        else
        {
            return E_UNKNOWN_FORMAT;
        }


        if (rc == FALSE)
        {
            return E_EWRITE;
        }

    }

    return SUCCESS;
}

/*****************************************************************************
    Routine:     CloseArchive
------------------------------------------------------------------------------
    Description: 
        TotalCmd API function.
        It should perform all necessary operations when an archive is about to be closed.
          
    Arguments:  

    Return Value:


*****************************************************************************/

WCX_API int STDCALL 
    CloseArchive (
        HANDLE hArcData
        )
{
    BOOL rv = CloseHandle( hArcData );

    if (g_CatalogReaderDesc.pReaderW != nullptr)
    {
        delete g_CatalogReaderDesc.pReaderW;
        g_CatalogReaderDesc.pReaderW = nullptr;
    }
    
    if (g_CatalogReaderDesc.pReaderA != nullptr)
    {
        delete g_CatalogReaderDesc.pReaderA;
        g_CatalogReaderDesc.pReaderA = nullptr;
    }

    return rv != FALSE ? SUCCESS : E_ECLOSE;
}

/*****************************************************************************
    Routine:     SetChangeVolProc
------------------------------------------------------------------------------
    Description: 
  
    Arguments:  

    Return Value:


*****************************************************************************/

WCX_API void STDCALL
    SetChangeVolProc (
        HANDLE hArcData, 
        tChangeVolProc pChangeVolProc1
        )
{
    return;
}

/*****************************************************************************
    Routine:     SetProcessDataProc
------------------------------------------------------------------------------
    Description: 
  
    Arguments:  

    Return Value:


*****************************************************************************/

WCX_API void STDCALL
    SetProcessDataProc (
        HANDLE hArcData, 
        tProcessDataProc pProcessDataProc
        )
{
    g_ProcessDataProc = pProcessDataProc;
    return;
}

/*****************************************************************************
    Routine:     SetProcessDataProcW
------------------------------------------------------------------------------
    Description:

    Arguments:

    Return Value:


*****************************************************************************/

WCX_API void STDCALL
SetProcessDataProcW(
    HANDLE hArcData,
    tProcessDataProcW pProcessDataProc
)
{
    g_ProcessDataProcW = pProcessDataProc;
    return;
}

/*****************************************************************************
    Routine:     ConfigurePacker
------------------------------------------------------------------------------
    Description: 
            ConfigurePacker gets called when the user clicks the Configure 
            button from within "Pack files..." dialog box in WinCmd
  
    Arguments:  

    Return Value:


*****************************************************************************/

WCX_API void STDCALL
    ConfigurePacker (
        HWND Parent, 
        HINSTANCE DllInstance
        )
{
    g_hinst = DllInstance;
    
    // SetupConfigFileName() is called to support old versions of TotalCmd < 5.51
    // when it was needed to define config path name ourself.
    // Now config path is provided by TotalCmd via PackSetDefaultParams API function call (see below).
    if ( !SetupConfigFileName() )
        MessageBox(	NULL, "Impossible to write options on your hard disk. Wrong path to configuration file.", "Warning", MB_OK );
    else
        DialogBox(
                DllInstance, 
                MAKEINTRESOURCE( IDD_OPTIONSDLG ), 
                Parent, 
                (DLGPROC) OptionsDialogProc
                );
}


/*****************************************************************************
    Routine:     PackSetDefaultParams
------------------------------------------------------------------------------
    Description: 
            PackSetDefaultParams is called immediately after loading the DLL,
            before any other function. This function is new in version 2.1.
            It requires Total Commander >=5.51, but is ignored by older versions.
  
    Arguments:  

    Return Value:


*****************************************************************************/

WCX_API void STDCALL
    PackSetDefaultParams (
    PackDefaultParamStruct* dps
    )
{
    strncpy(g_pWorkingDir, dps->DefaultIniName, MAX_PATH-1);

    if (!RemoveFileName(g_pWorkingDir))
    {
        // we need to reset working directory path to produce a new path in ConfigurePacker()
        strcpy(g_pWorkingDir, "");
    }
}
