

Границы класса
CatalogFileWriter — это только сток ввода-вывода: открыть файл, отдать преамбулу (BOM), принять готовые блоки символов, закрыть файл, транслировать сбой в код ошибки Total Commander. Он не знает ни о форматах, ни о колонках, ни о прогрессе — иначе получится второй FileList.

Внутри	Снаружи
CreateFileW/CreateFileA, CREATE_ALWAYS	выбор формата (CSV/таблица) — ICatalogWriter
BOM UTF‑16LE	формирование строк
цикл WriteFile до полной записи	g_ProcessDataProc
RAII над HANDLE, E_ECREATE/E_EWRITE	диалог «перезаписать?»
CatalogFileException.h

#pragma once

#include <stdexcept>

// Содержит код ошибки в терминах Total Commander (E_ECREATE / E_EWRITE),
// чтобы вызывающая сторона возвращала его без разбора текста сообщения.
class CatalogFileException : public std::runtime_error
{
public:
    CatalogFileException(int errorCode, const char* pMessage)
        : std::runtime_error(pMessage), _ErrorCode(errorCode) {}

    int GetErrorCode() const noexcept { return _ErrorCode; }

private:
    int _ErrorCode;
};
CatalogFileWriter.h

#pragma once

#include <string>
#include <memory>
#include <type_traits>

#include "windows.h"

#include "GlobalVars.h"
#include "CatalogFileException.h"

// Владелец дескриптора файла: закрывает его на любом пути выхода.
struct TFileHandleCloser
{
    void operator()(void* pHandle) const noexcept
    {
        if (pHandle != nullptr && pHandle != INVALID_HANDLE_VALUE)
        {
            CloseHandle(pHandle);
        }
    }
};

using TFileHandle = std::unique_ptr<void, TFileHandleCloser>;

template <typename TChar, typename TString>
class CatalogFileWriter
{
public:
    // Открывает файл на запись (перезапись) и сразу пишет BOM, если Encoding == UNICODE.
    // Бросает CatalogFileException(E_ECREATE | E_EWRITE).
    CatalogFileWriter(const TChar* pFileName, FileEncoding Encoding);

    // Для тестов: писать в уже открытый дескриптор (например, во временный файл).
    CatalogFileWriter(HANDLE hFile, FileEncoding Encoding);

    ~CatalogFileWriter() = default;

    CatalogFileWriter(const CatalogFileWriter&) = delete;
    CatalogFileWriter& operator=(const CatalogFileWriter&) = delete;

    // Запись готовой строки; TChar определяет разрядность на проводе.
    void Write(const TString& Str);

    // Для будущих кодировок (UTF-8 BOM) — байты без учёта sizeof(TChar).
    void WriteRaw(const void* pData, size_t Length);

    void Flush();

private:
    static TFileHandle OpenHandle(const TChar* pFileName);

    void WritePreamble();
    void WriteBlock(const TChar* pData, size_t Length);

    TFileHandle _Handle;
    FileEncoding _Encoding;
};
CatalogFileWriter.cpp — ключевые фрагменты

#include <algorithm>

#include "CatalogFileWriter.h"

template <typename TChar, typename TString>
TFileHandle CatalogFileWriter<TChar, TString>::OpenHandle(const TChar* pFileName)
{
    HANDLE hFile;

    if constexpr (std::is_same_v<TChar, WCHAR>)
    {
        hFile = CreateFileW(
            pFileName, GENERIC_WRITE, 0, nullptr,
            CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    }
    else
    {
        hFile = CreateFileA(
            pFileName, GENERIC_WRITE, 0, nullptr,
            CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    }

    if (hFile == INVALID_HANDLE_VALUE)
    {
        throw CatalogFileException(E_ECREATE, "Can't create catalog file.");
    }

    return TFileHandle(hFile);
}

template <typename TChar, typename TString>
CatalogFileWriter<TChar, TString>::CatalogFileWriter(const TChar* pFileName, FileEncoding Encoding)
    : _Handle(OpenHandle(pFileName)), _Encoding(Encoding)
{
    WritePreamble();
}

template <typename TChar, typename TString>
CatalogFileWriter<TChar, TString>::CatalogFileWriter(HANDLE hFile, FileEncoding Encoding)
    : _Handle(hFile), _Encoding(Encoding)
{
    WritePreamble();
}

template <typename TChar, typename TString>
void CatalogFileWriter<TChar, TString>::WritePreamble()
{
    // UTF-16LE BOM — ровно как писал PackFilesW, но теперь в одном месте.
    static const unsigned char ByteOrderMark[] = {0xFF, 0xFE};

    if (_Encoding == FileEncoding::UNICODE)
    {
        WriteRaw(ByteOrderMark, sizeof(ByteOrderMark));
    }
}

template <typename TChar, typename TString>
void CatalogFileWriter<TChar, TString>::Write(const TString& Str)
{
    WriteBlock(Str.data(), Str.size());
}

template <typename TChar, typename TString>
void CatalogFileWriter<TChar, TString>::WriteBlock(const TChar* pData, size_t Length)
{
    const size_t TotalBytes = Length * sizeof(TChar);
    const char*  pBytes     = reinterpret_cast<const char*>(pData);
    size_t       Written    = 0;

    // WriteFile может записать меньше запрошенного (сетевой/сжатый том),
    // поэтому доводим запись до конца, а не проверяем один вызов.
    while (Written < TotalBytes)
    {
        const DWORD ToWrite = static_cast<DWORD>(
            std::min<size_t>(TotalBytes - Written, 0x40000000));

        DWORD Chunk = 0;

        if (!WriteFile(_Handle.get(), pBytes + Written, ToWrite, &Chunk, nullptr) || Chunk == 0)
        {
            throw CatalogFileException(E_EWRITE, "Can't write catalog file.");
        }

        Written += Chunk;
    }
}

template <typename TChar, typename TString>
void CatalogFileWriter<TChar, TString>::WriteRaw(const void* pData, size_t Length)
{
    const char* pBytes  = static_cast<const char*>(pData);
    size_t      Written = 0;

    while (Written < Length)
    {
        const DWORD ToWrite = static_cast<DWORD>(
            std::min<size_t>(Length - Written, 0x40000000));

        DWORD Chunk = 0;

        if (!WriteFile(_Handle.get(), pBytes + Written, ToWrite, &Chunk, nullptr) || Chunk == 0)
        {
            throw CatalogFileException(E_EWRITE, "Can't write catalog file.");
        }

        Written += Chunk;
    }
}

template <typename TChar, typename TString>
void CatalogFileWriter<TChar, TString>::Flush()
{
    if (!FlushFileBuffers(_Handle.get()))
    {
        throw CatalogFileException(E_EWRITE, "Can't flush catalog file.");
    }
}

// Явные инстанцирования: плагин собирается без внешних потребителей шаблона.
template class CatalogFileWriter<char, std::string>;
template class CatalogFileWriter<WCHAR, std::wstring>;
Как это выглядит у вызывающей стороны
Оркестратор (свободная функция в CatalogWriter.h, чтобы не плодить класс ради цикла):


template <typename TFile, typename TChar, typename TString>
int WriteCatalog(CatalogFileWriter<TChar, TString>& File, FileList<TFile, TChar, TString>& List)
{
    auto Writer = CatalogWriterFactory<TChar, TString>::Create(g_FormatParam.OutputFormat);
    const auto& Layout = List.GetLayout();

    File.Write(Writer->GetHeaderLine(Layout));

    auto Divider = Writer->GetDividerLine(Layout);
    if (!Divider.empty())                      // CSV его не имеет
    {
        File.Write(Divider);
    }

    for (List.First(); !List.IsEnd(); List.Next())
    {
        TCatalogRecord<TChar, TString> Record;
        List.GetCurrentRecord(Record);

        if constexpr (std::is_same_v<TChar, WCHAR>)
        {
            g_ProcessDataProcW(List.GetCurrentFileName(), (int)List.GetCurrentFileSize());
        }
        else
        {
            g_ProcessDataProc(List.GetCurrentFileName(), (int)List.GetCurrentFileSize());
        }

        File.Write(Writer->GetItemLine(Record, Layout));
    }

    File.Write(Writer->GetFooterLine(List.GetTotalFiles(), List.GetTotalSize()));

    return SUCCESS;
}
И PackFilesW сжимается до:


WCX_API int STDCALL
PackFilesW(WCHAR* PackedFile, WCHAR* SubPath, WCHAR* SrcPath, WCHAR* AddList, int Flags)
{
    setlocale(LC_ALL, "[lang]");
    LoadConfigParams();

    // каталог, в котором TC запускает упаковку — из него файлы и читаем
    const wstring SourceFileName = PackedFile;   // путь назначения
    (void)SourceFileName;
    // ...проверка существования + запрос перезаписи (см. ниже)

    SetCurrentDirectoryW(SrcPath);

    try
    {
        std::basic_regex<WCHAR> WildCardAsRegex(GetWildCardAsRegexW(), std::regex_constants::icase);
        WideStringOperations ops;

        FileList<FileListItem<WCHAR>, WCHAR, std::wstring> list(AddList, SrcPath, &ops, WildCardAsRegex);

        CatalogFileWriter<WCHAR, std::wstring> File(PackedFile, FileEncoding::UNICODE);

        return WriteCatalog(File, list);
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
PackFiles (ANSI) — тот же текст с FileEncoding::ANSI. После этапа 1 оба становятся обёртками над одним шаблоном PackFilesT<TChar,TString>(); различие сводится к одной константе кодировки.

Обоснования решений
RAII над HANDLE (std::unique_ptr<void, TFileHandleCloser>), а не сырой HANDLE: из библиотеки исчезают все шесть CloseHandle() внутри ветвей ошибок, и путь с исключением больше не течёт дескриптором.
Шаблон вместо двух классов: сейчас PackFiles и PackFilesW различаются только A/W-суффиксами и множителем sizeof(wchar_t). if constexpr в OpenHandle/WriteBlock убирает эту копипасту и оставляет один код для обоих API.
Исключение с кодом ошибки вместо bool-результата: у вызывающего уже есть try/catch, а последовательность if (rv == NULL) { CloseHandle(...); return E_EWRITE; } повторялась четыре раза.
Win32 API, а не std::ofstream: по правилам проекта работа с ФС идёт через Win32; кроме того, CreateFileW позволяет добавить префикс \\?\ (перегрузка с bUseLongNamePrefix) для путей > MAX_PATH — у PackFilesW цель сейчас пишется без префикса, хотя ProcessFileW его уже использует.
WriteRaw отдельно от Write: домножать на sizeof(TChar) можно только для текста; BOM и будущий UTF‑8 понадобятся в байтах, иначе получится FF FE в wchar_t-масштабе.
Что стоит поправить попутно
В PackFiles/PackFilesW диалог вызывается с MB_YESNO, а отмена проверяется как rv == IDCANCEL — при MB_YESNO это значение никогда не возвращается, поэтому ответ «No» не предотвращает перезапись. Логику запроса стоит вынести в ConfirmOverwriteFile(const TChar*) в SupportFunc.cpp (там уже лежат общие помощники) и сравнивать с IDNO. Тогда дублирование между ANSI- и Unicode-функциями уйдёт вместе с багом.

Файлы сборки
Новые: CatalogFileException.h, CatalogFileWriter.h, CatalogFileWriter.cpp. Добавить CatalogFileWriter.cpp в CATALOGMAKER_SRCS (CMakeLists.txt) и в <ClCompile> (CatalogMaker.vcxproj), заголовки — в CATALOGMAKER_HDRS / <ClInclude>.

Дальше по плану — ICatalogWriter.h + AlignedTextWriter (перенос форматирования, побайтовая сверка со старой версией) либо сразу CsvTextWriter; скажи, какой шаг детализировать.