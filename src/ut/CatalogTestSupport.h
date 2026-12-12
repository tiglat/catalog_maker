#pragma once

#include <windows.h>

#include <memory>
#include <string>
#include <type_traits>
#include <vector>

#include "gtest/gtest.h"

#include "AnsiStringOperations.h"
#include "CatalogFileReader.h"
#include "CatalogReader.h"
#include "WideStringOperations.h"

/*****************************************************************************
    Test support for CatalogReader unit tests.
------------------------------------------------------------------------------
    CatalogReader owns a CatalogFileReader which cannot be mocked (its Read
    method is non virtual and the descriptor is private). The fixture below
    therefore writes a real temporary catalog file and builds a reader over it,
    mirroring the flow of CatalogMaker::OpenArchive (ANSI) and
    CatalogMaker::OpenArchiveW (Unicode, BOM consumed by DetectEncoding).

    Everything is written once and works for both char and WCHAR through the
    CatalogReaderTraits trait class, so the tests are not duplicated.
*****************************************************************************/

// ----------------------------------------------------------------------------
// String helpers
// ----------------------------------------------------------------------------

inline std::wstring ToWide(const char* pStr)
{
    if (pStr == nullptr)
    {
        return std::wstring();
    }

    const int Length = MultiByteToWideChar(CP_ACP, 0, pStr, -1, nullptr, 0);

    if (Length <= 0)
    {
        return std::wstring();
    }

    std::wstring Result(static_cast<size_t>(Length - 1), L'\0');
    MultiByteToWideChar(CP_ACP, 0, pStr, -1, Result.data(), Length);

    return Result;
}

// Builds a TChar string from a narrow literal.
template <typename TChar>
std::basic_string<TChar> ToStr(const char* pStr);

template <>
inline std::string ToStr<char>(const char* pStr)
{
    return std::string(pStr);
}

template <>
inline std::wstring ToStr<WCHAR>(const char* pStr)
{
    return ToWide(pStr);
}

// A string of Count identical characters.
template <typename TChar>
std::basic_string<TChar> Repeat(TChar Ch, size_t Count)
{
    return std::basic_string<TChar>(Count, Ch);
}

// Appends spaces so that the string reaches Width characters.
template <typename TChar>
std::basic_string<TChar> Pad(const std::basic_string<TChar>& Value, size_t Width)
{
    if (Value.size() >= Width)
    {
        return Value;
    }

    return Value + std::basic_string<TChar>(Width - Value.size(), static_cast<TChar>(' '));
}

// ----------------------------------------------------------------------------
// Trait: maps TChar to string type, string operations and file open function
// ----------------------------------------------------------------------------

template <typename TChar>
struct CatalogReaderTraits;

template <>
struct CatalogReaderTraits<char>
{
    using Char = char;
    using String = std::string;

    static IStringOperations<char, std::string>* Ops()
    {
        static AnsiStringOperations Ops;
        return &Ops;
    }

    static std::unique_ptr<CatalogFileReader> Open(const std::string& Path)
    {
        return CatalogFileReader::OpenAnsi(Path.c_str());
    }
};

template <>
struct CatalogReaderTraits<WCHAR>
{
    using Char = WCHAR;
    using String = std::wstring;

    static IStringOperations<WCHAR, std::wstring>* Ops()
    {
        static WideStringOperations Ops;
        return &Ops;
    }

    static std::unique_ptr<CatalogFileReader> Open(const std::wstring& Path)
    {
        return CatalogFileReader::OpenUnicode(Path.c_str());
    }
};

// ----------------------------------------------------------------------------
// Fixture: creates a temp catalog file and a CatalogReader over it
// ----------------------------------------------------------------------------

template <typename TChar>
class CatalogReaderFixture : public ::testing::Test
{
public:

    using Traits = CatalogReaderTraits<TChar>;
    using String = typename Traits::String;

protected:

    String Path;

    void SetUp() override
    {
        static ULONG Counter = 0;

        char TempDir[MAX_PATH] = {0};
        const DWORD TempLen = GetTempPathA(MAX_PATH, TempDir);

        const std::string FileName =
            "catalogreader_ut_" +
            std::to_string(GetCurrentProcessId()) + "_" +
            std::to_string(++Counter) +
            ".txt";

        const std::string FullPath = std::string(TempDir, TempLen) + FileName;

        if constexpr (std::is_same_v<TChar, WCHAR>)
        {
            Path = ToWide(FullPath.c_str());
        }
        else
        {
            Path = FullPath;
        }
    }

    void TearDown() override
    {
        if constexpr (std::is_same_v<TChar, WCHAR>)
        {
            DeleteFileW(Path.c_str());
        }
        else
        {
            DeleteFileA(Path.c_str());
        }
    }

    // Writes the catalog content. Unicode files get the UTF-16LE BOM like
    // CatalogFileWriter does; ANSI files are written as raw bytes.
    void WriteCatalogFile(const String& Content)
    {
        HANDLE hFile = INVALID_HANDLE_VALUE;

        if constexpr (std::is_same_v<TChar, WCHAR>)
        {
            hFile = CreateFileW(Path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        }
        else
        {
            hFile = CreateFileA(Path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        }

        ASSERT_NE(INVALID_HANDLE_VALUE, hFile);

        DWORD Written = 0;

        if constexpr (std::is_same_v<TChar, WCHAR>)
        {
            static const unsigned char Bom[] = {0xFF, 0xFE};
            ASSERT_TRUE(WriteFile(hFile, Bom, sizeof(Bom), &Written, nullptr));
        }

        if (!Content.empty())
        {
            const DWORD Bytes = static_cast<DWORD>(Content.size() * sizeof(TChar));
            ASSERT_TRUE(WriteFile(hFile, Content.data(), Bytes, &Written, nullptr));
            ASSERT_EQ(Bytes, Written);
        }

        CloseHandle(hFile);
    }

    // Opens the written file and builds a reader over it. For Unicode the BOM
    // is consumed by DetectEncoding exactly like in CatalogMaker::OpenArchiveW.
    std::unique_ptr<CatalogReader<TChar, String>> OpenReader()
    {
        auto FileReader = Traits::Open(Path);

        EXPECT_TRUE(FileReader != nullptr);

        if (!FileReader)
        {
            return nullptr;
        }

        if constexpr (std::is_same_v<TChar, WCHAR>)
        {
            EXPECT_EQ(FileEncoding::FE_UNICODE, FileReader->DetectEncoding());
        }

        return std::make_unique<CatalogReader<TChar, String>>(std::move(FileReader), Traits::Ops());
    }
};

// ----------------------------------------------------------------------------
// Reads all items of a catalog until a non SUCCESS code is returned.
// Returns that code (normally E_END_ARCHIVE).
// ----------------------------------------------------------------------------

template <typename TChar, typename TString>
int ReadAllItems(CatalogReader<TChar, TString>& Reader, std::vector<TFileInfo<TChar>>& Items)
{
    TFileInfo<TChar> Info = {0};

    for (;;)
    {
        const int Result = Reader.ReadNext(Info);

        if (Result != SUCCESS)
        {
            return Result;
        }

        Items.push_back(Info);
    }
}
