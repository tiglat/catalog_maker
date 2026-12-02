#pragma once

#include <string>
#include <type_traits>
#include <algorithm>

#include "windows.h"

#include "GlobalVars.h"
#include "CatalogFileException.h"

/*****************************************************************************
    Class:       CatalogFileWriter
------------------------------------------------------------------------------
    Description:
                Writes text blocks to the resulting catalog file.
                Owns the file handle and closes it in the destructor.

    Template parameters:
                TChar   - char type (char or WCHAR)
                TString - string type (std::string or std::wstring)

*****************************************************************************/

template <typename TChar, typename TString>
class CatalogFileWriter
{

    HANDLE       _hFile = INVALID_HANDLE_VALUE;

public:
    // Creates (or overwrites) the file. For UNICODE writes UTF-16LE BOM.
    // Throws CatalogFileException(E_ECREATE | E_EWRITE).
    CatalogFileWriter(const TChar* pFileName)
    {
        _hFile = Open(pFileName);

        if (_hFile == INVALID_HANDLE_VALUE)
        {
            throw CatalogFileException(E_ECREATE, "Can't create catalog file.");
        }

        // The destructor is not called if the constructor throws,
        // so the handle has to be closed here.
        try
        {
            WritePreamble();
        }
        catch (...)
        {
            Close();
            throw;
        }
    }

    ~CatalogFileWriter()
    {
        Close();
    }

    CatalogFileWriter(const CatalogFileWriter&) = delete;
    CatalogFileWriter& operator=(const CatalogFileWriter&) = delete;
    CatalogFileWriter(CatalogFileWriter&&) = delete;
    CatalogFileWriter& operator=(CatalogFileWriter&&) = delete;

    void Write(const TString& Str)
    {
        WriteBytes(Str.data(), Str.size() * sizeof(TChar));
    }

    // Writes raw bytes regardless of sizeof(TChar): BOM and possible future encodings.
    void WriteBytes(const void* pData, size_t Length)
    {
        const char* pBytes = static_cast<const char*>(pData);
        size_t WrittenTotal = 0;

        // WriteFile may write less than requested, so write in a loop.
        while (WrittenTotal < Length)
        {
            const DWORD ToWrite = static_cast<DWORD>(std::min<size_t>(Length - WrittenTotal, 0x40000000));
            DWORD Written = 0;

            if (!WriteFile(_hFile, pBytes + WrittenTotal, ToWrite, &Written, nullptr) || Written == 0)
            {
                throw CatalogFileException(E_EWRITE, "Can't write catalog file.");
            }

            WrittenTotal += Written;
        }
    }

private:

    static HANDLE Open(const TChar* pFileName)
    {
        if constexpr (std::is_same_v<TChar, WCHAR>)
        {
            return CreateFileW(pFileName, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        }
        else
        {
            return CreateFileA(pFileName, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        }
    }

    void WritePreamble()
    {
        // Byte Order Mark for UTF-16 LE
        static const unsigned char Bom[] = { 0xFF, 0xFE };

        if constexpr (std::is_same_v<TChar, WCHAR>)
        {
            WriteBytes(Bom, sizeof(Bom));
        }
    }

    void Close() noexcept
    {
        if (_hFile != INVALID_HANDLE_VALUE)
        {
            CloseHandle(_hFile);
            _hFile = INVALID_HANDLE_VALUE;
        }
    }

};
