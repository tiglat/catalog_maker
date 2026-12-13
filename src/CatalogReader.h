#pragma once

#include <cstring>
#include <memory>
#include <optional>
#include <string>
#include <utility>

#include "windows.h"

#include "GlobalVars.h"
#include "FileReader.h"
#include "IStringOperations.h"
#include "ILineParser.h"
#include "CatalogFormatDetector.h"
#include "LineParserFactory.h"

/*****************************************************************************
    Class:       CatalogReader
------------------------------------------------------------------------------
    Description:
                Reads a catalog file created by the plugin and produces file
                descriptors one by one. The format of the file is detected by
                its content (see CatalogFormatDetector) and lines are parsed by
                a parser of the detected format (see ILineParser).

    Template parameters:
                TChar   - char type (char or WCHAR)
                TString - string type (std::string or std::wstring)

*****************************************************************************/
template <typename TChar, typename TString>
class CatalogReader
{
private:

    // Buffer size in characters
    static const USHORT TEXT_LINE_LENGTH = 1024;

    // Shows what line of the catalog is expected by the reader.
    // The format of the file is detected by its first two lines.
    enum class State {
        READ_FIRST_LINE,
        READ_SECOND_LINE,
        READ_CONTENT
    };

    // Reader of the catalog file. Owns the file descriptor and releases it
    // in its destructor.
    std::unique_ptr<FileReader> _pFileReader;

    // Pointer to proxy class with functions for string manipulation.
    // It could be object of AnsiStringOperations or WideStringOperations class.
    IStringOperations<TChar, TString> *_pStringOperations;

    TChar		_pBuf[TEXT_LINE_LENGTH + 1] = { 0 };

    // Directory path without root dir.
    TChar		_DirectoryShortName[TEXT_LINE_LENGTH + 1] = { 0 };
    size_t      _DirectoryShortNameLen = 0;

    // Beginning position of short dir name. Short dir name is a part of path from root of file list.
    // For example, list file was created for files and subdirs of c:\somedir1\somedir2\somedir3.
    // c:\somedir1\somedir2 is a root directory for this list; somedir3 - short dir name
    USHORT		_ShortDirNamePos = 0xFFFF;

    // Position (in chars) in buffer that we have to read from (for parsing)
    USHORT		_iReadPos = 0;

    // Position (in chars) in buffer that we have to write to (from disk)
    USHORT		_iWritePos = 0;

    // Shows if we need to read from file more data
    bool		_bNeedData = true;

    State		_State = State::READ_FIRST_LINE;

    // Number of read chars from catalog file
    DWORD		_ReturnedLength = 0;
    TFileInfo<TChar> _CurrentFileInfo = { 0 };

    // First line of the catalog. It is kept until the format is detected.
    TString		_FirstLine;

    // Parser of the detected format of the catalog
    std::unique_ptr<ILineParser<TChar, TString>> _pLineParser;

    // Detects the format of the catalog by its first lines
    CatalogFormatDetector<TChar, TString> _FormatDetector;

public:

    CatalogReader(std::unique_ptr<FileReader> pFileReader, IStringOperations<TChar, TString> *pOps)
        : _pFileReader(std::move(pFileReader))
        , _pStringOperations(pOps)
        , _FormatDetector(pOps)
    {
    }

    virtual ~CatalogReader()
    {
    }

    int ReadNext(TFileInfo<TChar>& FileInfo)
    {
        memset(&FileInfo, 0, sizeof(FileInfo));

        // Cycle is used to parse header (possibly two lines) and get first line of the content
        while (1)
        {
            TChar* pLine = nullptr;
            int rv = ReadNextLine(pLine);

            if (rv != SUCCESS)
            {
                // the catalog can contain a header only
                if (rv == E_END_ARCHIVE && _State == State::READ_SECOND_LINE)
                {
                    return SelectFormat(nullptr) ? E_END_ARCHIVE : E_BAD_ARCHIVE;
                }

                return rv;
            }

            // the first line is kept until the format of the catalog is detected
            if (_State == State::READ_FIRST_LINE)
            {
                _FirstLine = pLine;
                _State = State::READ_SECOND_LINE;
                continue;
            }

            if (_State == State::READ_SECOND_LINE)
            {
                if (!SelectFormat(pLine))
                {
                    return E_BAD_ARCHIVE;
                }

                if (!_pLineParser->ParseHeaderLine(_FirstLine.data()))
                {
                    return E_BAD_ARCHIVE;
                }

                _State = State::READ_CONTENT;
            }

            // some formats have several header lines
            if (!_pLineParser->IsHeaderComplete())
            {
                if (!_pLineParser->ParseHeaderLine(pLine))
                {
                    return E_BAD_ARCHIVE;
                }

                continue;
            }

            _pLineParser->ParseItemLine(pLine, FileInfo);

            _CurrentFileInfo = FileInfo;

            if (FileInfo.Attr & 0x10)
            {
                GetShortDirName(FileInfo);
            }

            break;
        }

        return SUCCESS;
    }

    /*****************************************************************************
        Routine:     GetFullFileName
    ------------------------------------------------------------------------------
        Description: Make full (beginning from file list root) file name 

        Arguments:
                FileInfo	 - [in] pointer to structure describing file in the string
                FullFileName - [out] pointer to string with full file name

        Return Value:
                None

    *****************************************************************************/

    void GetFullFileName(TFileInfo<TChar>& FileInfo, TChar* FullFileName, USHORT MaxFileNameLen = MAX_PATH)
    {
        // if file is directory copy its name 
        if (FileInfo.Attr & 0x10)
        {
            _pStringOperations->StrNCpy(FullFileName, MaxFileNameLen, _DirectoryShortName, _DirectoryShortNameLen);
        }
        else
        {
            // if file is file :)  build full name for that file
            _pStringOperations->StrNCpy(FullFileName, MaxFileNameLen, _DirectoryShortName, _DirectoryShortNameLen);
            USHORT len = static_cast<USHORT>(_pStringOperations->StrLen(FullFileName));

            // get short file name
            TChar* pstr = const_cast<TChar*>(_pStringOperations->StrRChr(FileInfo.Name, '\\'));
            if (pstr)
            {
                _pStringOperations->StrNCat(FullFileName, ++pstr, MaxFileNameLen-len);
            }
            else
            {
                _pStringOperations->StrNCat(FullFileName, FileInfo.Name, MaxFileNameLen-len);
            }
        }
    }

    /*****************************************************************************
        Routine:     GetCurrentFileName
    ------------------------------------------------------------------------------
        Description: 
            Returns full file name which was read from list last time.

        Arguments:

        Return Value:
                Full file name of the last read item.

    *****************************************************************************/

    TChar* GetCurrentFileName()
    {
        return _CurrentFileInfo.Name;
    }

private:

    /*****************************************************************************
        Routine:     ReadNextLine
    ------------------------------------------------------------------------------
        Description:
                    Reads the next complete line of a catalog file. Lines are
                    separated with '\n' and end with '\r'. A line which has no
                    '\r' at the end is incomplete: it can be the last line of
                    the catalog file (see TextLineGenerator::GetFooterLine) or
                    it can be read partly, so it is stored to be continued.

        Arguments:
                    pLine - [out] pointer to the line inside the read buffer.
                                  The line is valid until the next call.

        Return Value:
                    SUCCESS or an error code (E_END_ARCHIVE or E_EREAD)

    *****************************************************************************/

    int ReadNextLine(TChar*& pLine)
    {
        TString delimiters;

        // each line is terminated with \r\n symbols
        // \n is used as a delimiter
        delimiters += '\n'; 

        while (1)
        {
            // if we don't have data for analyse
            // we should read next block
            if (_bNeedData)
            {
                int rv = ReadDataBlock();

                if (rv != SUCCESS)
                {
                    return rv;
                }

                _bNeedData = false;
            }

            // get next string from read buffer
            // strtok will replace delimiter char with zero, 
            // so token is null-terminated string with \r as a last char except the last line in the file
            TChar* token = _pStringOperations->StrTok(&_pBuf[_iReadPos], delimiters.c_str());

            // if there is no data for analyse 
            // then we should read next block
            if (token == nullptr)
            {
                _bNeedData = true;
                _iReadPos = 0;
                _iWritePos = 0;
                continue;
            }

            // change read position in the buffer for next read line operation
            USHORT len = (USHORT)_pStringOperations->StrLen(token);
            _iReadPos += len + 1;

            // is it the end of read data block?
            // first condition to find the end of file - every token must have 0x0D ('\r') at the end
            // except last one It is needed to skip "total files and size" string
            // second condition to find end of current block of data
            if (token[len - 1] != '\r' || _iReadPos > _ReturnedLength + _iWritePos)
            {
                // if token is not complete string
                // we should store this token and read next block
                memcpy(_pBuf, token, len * sizeof(TChar));
                _iWritePos = len;
                _iReadPos = 0;
                _bNeedData = true;
                continue;
            }

            // skip empty strings
            if (len == 1 && token[0] == '\r')
            {
                continue;
            }

            pLine = token;

            return SUCCESS;
        }
    }

    /*****************************************************************************
        Routine:     ReadDataBlock
    ------------------------------------------------------------------------------
        Description:
                    Reads the next block of a catalog file to the buffer

        Arguments:

        Return Value:
                    SUCCESS or an error code (E_END_ARCHIVE or E_EREAD)

    *****************************************************************************/

    int ReadDataBlock()
    {
        BOOL rv;

        rv = _pFileReader->Read(
            &_pBuf[_iWritePos],
            (TEXT_LINE_LENGTH - _iWritePos) * sizeof(TChar),
            _ReturnedLength
        );

        if (rv &&  _ReturnedLength == 0)
        {
            return E_END_ARCHIVE;
        }

        if (rv == FALSE)
        {
            return E_EREAD;
        }

        if (sizeof(TChar) == sizeof(WCHAR))
        {
            _ReturnedLength = _ReturnedLength >> 1;
        }

        return SUCCESS;
    }

    /*****************************************************************************
        Routine:     SelectFormat
    ------------------------------------------------------------------------------
        Description:
                    Detects the format of a catalog file by its first lines and
                    creates a parser of this format. The first line is passed to
                    the parser as the first header line

        Arguments:
                    pSecondLine - [in] second line of the file or nullptr if the
                                       file contains a header only

        Return Value:
                    true  - the format is recognized and the parser is created
                    false - the file is not a file list

    *****************************************************************************/

    bool SelectFormat(const TChar* pSecondLine)
    {
        const std::optional<CatalogFormat> Format = _FormatDetector.Detect(_FirstLine.c_str(), pSecondLine);

        if (!Format.has_value())
        {
            return false;
        }

        _pLineParser = LineParserFactory<TChar, TString>::Create(Format.value(), _pStringOperations);

        return _pLineParser != nullptr;
    }

    /*****************************************************************************
    Routine:     GetShortDirName
    ------------------------------------------------------------------------------
    Description:
        Extract short directory name from a full directory name. 
        Remember position of beginning of short dir name.

    Arguments:
        FileInfo   - structure contained the name to parse

    Return Value:

    *****************************************************************************/

    void GetShortDirName(TFileInfo<TChar>& FileInfo)
    {
        if (_ShortDirNamePos == 0xFFFF)
        {
            _ShortDirNamePos = (USHORT) GetShortDirNameStartPos(FileInfo);
        }

        _pStringOperations->StrCpy(_DirectoryShortName, &FileInfo.Name[_ShortDirNamePos]);

        if constexpr (std::is_same_v<TChar, WCHAR>)
        {
            _DirectoryShortNameLen = wcslen(_DirectoryShortName);
        } 
        else
        {
            _DirectoryShortNameLen = strlen(_DirectoryShortName);
        }
    }

    /*****************************************************************************
    Routine:     GetShortDirNameStartPos
    ------------------------------------------------------------------------------
    Description:
        Calculates start position of short dir name (see explanation above)

    Arguments:
        FileInfo   - structure contained the name to parse

    Return Value:

    *****************************************************************************/

    size_t GetShortDirNameStartPos(TFileInfo<TChar>& FileInfo)
    {
        TChar* pstr;

        // Check if dir name is full
        pstr = const_cast<TChar*>(_pStringOperations->StrChr(FileInfo.Name, ':'));

        // If it is full, then extract the short dir name
        if (pstr)
        {
            // if file name is full then we need to cut root dir
            USHORT len = (USHORT)_pStringOperations->StrLen(FileInfo.Name);
            FileInfo.Name[len - 1] = 0;
            pstr = const_cast<TChar*>(_pStringOperations->StrRChr(FileInfo.Name, '\\'));
            FileInfo.Name[len - 1] = '\\';

            if (pstr)
            {
                return _pStringOperations->StrLen(FileInfo.Name) - _pStringOperations->StrLen(++pstr);

            }
        }
        
        return 0;
    }
};
