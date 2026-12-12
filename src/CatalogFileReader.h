#pragma once

#include <memory>

#include "windows.h"

#include "GlobalVars.h"

/*****************************************************************************
    Class:       CatalogFileReader
------------------------------------------------------------------------------
    Description:
                Owns the descriptor of a catalog file opened for reading and
                performs all file operations on it: opening, reading, encoding
                detection and closing. The handle is released in the destructor
                (RAII).

                The class is not templated because the type used to open the
                file (ANSI or Unicode path) does not depend on the encoding of
                the file content: a Unicode path may reference an ANSI file.

*****************************************************************************/
class CatalogFileReader
{
public:

    // Opens an existing file for reading using an ANSI path (CreateFileA).
    // Returns nullptr if the file cannot be opened.
    static std::unique_ptr<CatalogFileReader> OpenAnsi(const char* pFileName)
    {
        return Wrap(CreateFileA(
            pFileName,
            GENERIC_READ,
            0,
            nullptr,
            OPEN_EXISTING,
            FILE_ATTRIBUTE_NORMAL,
            nullptr));
    }

    // Opens an existing file for reading using a Unicode path (CreateFileW).
    // Returns nullptr if the file cannot be opened.
    static std::unique_ptr<CatalogFileReader> OpenUnicode(const WCHAR* pFileName)
    {
        return Wrap(CreateFileW(
            pFileName,
            GENERIC_READ,
            0,
            nullptr,
            OPEN_EXISTING,
            FILE_ATTRIBUTE_NORMAL,
            nullptr));
    }

    ~CatalogFileReader()
    {
        Close();
    }

    CatalogFileReader(const CatalogFileReader&) = delete;
    CatalogFileReader& operator=(const CatalogFileReader&) = delete;
    CatalogFileReader(CatalogFileReader&&) = delete;
    CatalogFileReader& operator=(CatalogFileReader&&) = delete;

    bool IsOpen() const noexcept
    {
        return _hFile != INVALID_HANDLE_VALUE;
    }

    HANDLE GetHandle() const noexcept
    {
        return _hFile;
    }

    /*****************************************************************************
        Routine:     Read
    ------------------------------------------------------------------------------
        Description:
                    Reads a block of bytes from the catalog file.

        Arguments:
                    pBuffer     - [out] buffer to read into
                    BytesToRead - [in] maximum number of bytes to read
                    BytesRead   - [out] number of bytes actually read

        Return Value:
                    true  - the read succeeded (BytesRead may be 0 at end of file)
                    false - the read failed

    *****************************************************************************/
    bool Read(void* pBuffer, DWORD BytesToRead, DWORD& BytesRead)
    {
        BytesRead = 0;

        return ReadFile(_hFile, pBuffer, BytesToRead, &BytesRead, nullptr) != FALSE;
    }

    /*****************************************************************************
        Routine:     DetectEncoding
    ------------------------------------------------------------------------------
        Description:
                    Determines the encoding of the catalog file by its byte
                    order mark. CatalogMaker writes list files in Unicode with
                    a BOM, so the presence of the BOM means the file is
                    Unicode. For an ANSI file the file pointer is rewound to
                    the beginning.

        Arguments:
                    None

        Return Value:
                    Type of the file encoding

    *****************************************************************************/
    FileEncoding DetectEncoding()
    {
        static const USHORT ByteOrderMark = 0xFEFF;
        USHORT ValueFromFile = 0;
        DWORD BytesRead = 0;

        if (!ReadFile(_hFile, &ValueFromFile, sizeof(ValueFromFile), &BytesRead, nullptr) || BytesRead == 0)
        {
            return FileEncoding::FE_WRONG;
        }

        if (ValueFromFile == ByteOrderMark)
        {
            return FileEncoding::FE_UNICODE;
        }

        SetFilePointer(_hFile, 0, nullptr, FILE_BEGIN);
        return FileEncoding::FE_ANSI;
    }

private:

    explicit CatalogFileReader(HANDLE hFile) noexcept
        : _hFile(hFile)
    {
    }

    // Wraps a raw descriptor into an owning instance. Returns nullptr if the
    // descriptor is invalid, so callers can detect open failures.
    static std::unique_ptr<CatalogFileReader> Wrap(HANDLE hFile)
    {
        if (hFile == INVALID_HANDLE_VALUE)
        {
            return nullptr;
        }

        return std::unique_ptr<CatalogFileReader>(new CatalogFileReader(hFile));
    }

    void Close() noexcept
    {
        if (_hFile != INVALID_HANDLE_VALUE)
        {
            CloseHandle(_hFile);
            _hFile = INVALID_HANDLE_VALUE;
        }
    }

    HANDLE _hFile = INVALID_HANDLE_VALUE;
};
