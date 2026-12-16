#pragma once

#include <windows.h>

#include <string>
#include <type_traits>

#include "gtest/gtest.h"

#include "CatalogTestSupport.h"
#include "CsvLineGenerator.h"
#include "GlobalVars.h"
#include "ListLayout.h"
#include "AlignedTextLineGenerator.h"

/*****************************************************************************
    Test support for TextLineGenerator / CsvLineGenerator unit tests.
------------------------------------------------------------------------------
    Both generators are pure functions of (g_ViewParam, g_FormatParam, layout,
    FileListItem, string operations). The fixture below saves and restores the
    global settings so tests stay independent, and provides an owning builder
    for the file item whose pointer fields are raw and non-owning.

    FileListItem from FileList.h is not used on purpose: FileList.h defines the
    GetFileAttr explicit specializations in the header (not inline), so
    including it from several translation units would cause duplicate symbols.
    This mirror keeps the fields the generators rely on.
*****************************************************************************/

template <typename TChar>
struct TestFileListItem
{
    FileType    iType{};
    DWORD64     iSize{};
    FILETIME    DateTime{};
    FILETIME    CreationDateTime{};
    DWORD       Attr{};
    USHORT      Indent{};
    TChar*      pPath{ nullptr };
    TChar*      pName{ nullptr };
    TChar*      pExt{ nullptr };
};

// Char types covered by the generator typed tests (ANSI and Unicode).
using GeneratorCharTypes = ::testing::Types<char, WCHAR>;

// Maps TChar to the generator types, reusing the string operations trait.
template <typename TChar>
struct GeneratorTypes
{
    using File = TestFileListItem<TChar>;
    using String = typename CatalogReaderTraits<TChar>::String;
    using Ops = IStringOperations<TChar, String>;
};

// ----------------------------------------------------------------------------
// Owning FileListItem builder
// ----------------------------------------------------------------------------

template <typename TChar>
class TestFileItem
{
public:

    using String = typename GeneratorTypes<TChar>::String;
    using File = typename GeneratorTypes<TChar>::File;

    void SetFile(const String& Name, const String& Ext, const String& Path, DWORD64 Size, DWORD Attr)
    {
        _Name = Name;
        _Ext = Ext;
        _Path = Path;

        _Item = File{};
        _Item.iType = FileType::FTYPE_FILE;
        _Item.iSize = Size;
        _Item.Attr = Attr;
        _Item.pName = _Name.empty() ? nullptr : _Name.data();
        _Item.pExt = _Ext.empty() ? nullptr : _Ext.data();
        _Item.pPath = _Path.empty() ? nullptr : _Path.data();
    }

    void SetDir(const String& Path, DWORD64 Size, DWORD Attr)
    {
        _Name.clear();
        _Ext.clear();
        _Path = Path;

        _Item = File{};
        _Item.iType = FileType::FTYPE_DIRECTORY;
        _Item.iSize = Size;
        _Item.Attr = Attr;
        _Item.pName = nullptr;
        _Item.pExt = nullptr;
        _Item.pPath = _Path.empty() ? nullptr : _Path.data();
    }

    void SetDateTime(FILETIME LastWrite, FILETIME Creation)
    {
        _Item.DateTime = LastWrite;
        _Item.CreationDateTime = Creation;
    }

    File& Get()
    {
        return _Item;
    }

private:

    String _Name;
    String _Ext;
    String _Path;
    File _Item{};
};

// ----------------------------------------------------------------------------
// Date / time helpers
// ----------------------------------------------------------------------------

// Builds a FILETIME from a fixed UTC instant.
inline FILETIME MakeFileTimeUtc(WORD Year, WORD Month, WORD Day, WORD Hour, WORD Minute, WORD Second)
{
    SYSTEMTIME St = {0};
    St.wYear = Year;
    St.wMonth = Month;
    St.wDay = Day;
    St.wHour = Hour;
    St.wMinute = Minute;
    St.wSecond = Second;

    FILETIME Ft = {0};
    SystemTimeToFileTime(&St, &Ft);

    return Ft;
}

// Computes the date and time strings the same way the generators do.
template <typename TChar>
void ExpectedDateTime(
    FILETIME Value,
    IStringOperations<TChar, typename GeneratorTypes<TChar>::String>* pOps,
    typename GeneratorTypes<TChar>::String& Date,
    typename GeneratorTypes<TChar>::String& Time)
{
    FILETIME LocalFileTime = {0};
    SYSTEMTIME LocalTime = {0};

    FileTimeToLocalFileTime(&Value, &LocalFileTime);
    FileTimeToSystemTime(&LocalFileTime, &LocalTime);

    Date = pOps->ConvertDateToString(LocalTime);
    Time = pOps->ConvertTimeToString(LocalTime);
}

template <typename TChar>
void ExpectedAttribute(
    IStringOperations<TChar, typename GeneratorTypes<TChar>::String>* pOps,
    DWORD Attr,
    typename GeneratorTypes<TChar>::String& AttrInText)
{
    AttrInText += (Attr & FILE_ATTRIBUTE_READONLY) ? 'r' : '-';
    AttrInText += (Attr & FILE_ATTRIBUTE_ARCHIVE) ? 'a' : '-';
    AttrInText += (Attr & FILE_ATTRIBUTE_HIDDEN) ? 'h' : '-';
    AttrInText += (Attr & FILE_ATTRIBUTE_SYSTEM) ? 's' : '-';
}

// ----------------------------------------------------------------------------
// Fixture: saves/restores the global settings and provides the ops pointer
// ----------------------------------------------------------------------------

template <typename TChar>
class LineGeneratorFixture : public ::testing::Test
{
public:

    using String = typename GeneratorTypes<TChar>::String;
    using Ops = typename GeneratorTypes<TChar>::Ops;

protected:

    TViewParam SavedView{};
    TFormatParam SavedFormat{};

    void SetUp() override
    {
        SavedView = g_ViewParam;
        SavedFormat = g_FormatParam;

        ResetGlobals();
    }

    void TearDown() override
    {
        g_ViewParam = SavedView;
        g_FormatParam = SavedFormat;
    }

    static Ops* StringOps()
    {
        return CatalogReaderTraits<TChar>::Ops();
    }

    static void ResetGlobals()
    {
        g_ViewParam = TViewParam{};
        g_FormatParam = TFormatParam{};
        g_FormatParam.Width = 3;
        g_FormatParam.OutputFormat = CatalogFormat::FORMAT_ALIGNED_TEXT;
    }
};
