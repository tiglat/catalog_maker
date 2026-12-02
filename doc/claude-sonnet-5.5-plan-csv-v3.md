
## Что изменилось в проекте и как это влияет на план

В `FileList.h` форматирование строк уже вынесено в `ILineGenerator<TFile, TChar, TString>` и `TextLineGenerator`. Сам `FileList` теперь `FileList<TChar, TString>`. Поэтому часть прежнего плана устарела:

| Прежний план | Теперь |
|---|---|
| `ICatalogWriter` | уже есть: `ILineGenerator` (`GetHeaderLine`, `GetDividingLine`, `GetFooterLine`, `GetCurrentFileLine(const TFile*)`) |
| `AlignedTextWriter` | уже есть: `TextLineGenerator` |
| `TCatalogRecord`, `TCatalogLayout` | не нужны: `TextLineGenerator` сам переводит `FILETIME` в `SYSTEMTIME`, хранит `_DirIndent` и получает ширины колонок в конструкторе |
| `CsvTextWriter` | станет `CsvLineGenerator : ILineGenerator`, это следующий шаг |
| `CatalogWriterFactory` | выбирает генератор в конструкторе `FileList` вместо жёсткого `make_unique<TextLineGenerator>` |

Остаются новый `CatalogFileWriter`, общий шаблон записи и изменение `FileList`.

## Правка 1. `FileList::GetCurrentRecord` возвращает сырой указатель

Копирование данных исчезает. Метод отдаёт неконстантный по владению, но `const` по содержимому указатель на `FileListItem` внутри `std::list<std::shared_ptr<TFile>>`.

```cpp
// FileList.h, public-секция
// Non-owning указатель на текущий элемент списка. Владеет элементом _List.
// Валиден, пока жив FileList и пока курсор не передвинут за End.
// nullptr, если IsEnd().
const TFile* GetCurrentRecord() const
{
    return _Cursor == _List->end() ? nullptr : _Cursor->get();
}

TChar* GetCurrentFileName()    { return (*_Cursor)->pName; }
DWORD64 GetCurrentFileSize()   { return (*_Cursor)->iSize; }

TString GetCurrentFileLine()
{
    return _pLineGenerator->GetCurrentFileLine(GetCurrentRecord());
}
```

Что это даёт и что нужно учесть:

- `GetCurrentFileLine()` и новый `GetCurrentRecord()` используют один и тот же указатель. Сигнатура `ILineGenerator::GetCurrentFileLine(const TFile*)` уже принимает его, так что генераторы не меняются.
- `_Cursor` в `FileList` не `const`-итератор, но `_List` это `shared_ptr`, поэтому `const`-метод компилируется.
- Это единственное место, где в проекте появляется сырой указатель. Он осознанно non-owning и `const`. Правило проекта «не использовать сырые указатели» этим сознательно обходится по вашему требованию. Хочу это явно зафиксировать, чтобы не было сюрпризов при ревью.
- Указатели `pPath`, `pName` и `pExt` внутри элемента по-прежнему смотрят в буфер `AddList`, который принадлежит Total Commander. Буфер действителен только внутри `PackFiles*`, поэтому `FileList` и запись нельзя выносить за пределы этих функций.
- `GetCurrentRecord()` не двигает курсор и идемпотентен.
- Состояние `_DirIndent` по-прежнему живёт в `TextLineGenerator`. Его нужно вызывать строго по порядку `First/Next`, ровно один раз на элемент, как сейчас.

## Правка 2. `CatalogFileWriter` без `TFileHandleCloser`

Закрытие дескриптора делает деструктор класса. `CatalogFileException.h` остаётся без изменений.

Есть тонкость. Если конструктор бросает исключение, деструктор не вызывается. Поэтому сбой записи BOM внутри конструктора нужно перехватить, закрыть `HANDLE` вручную и пробросить исключение дальше.

```cpp
// CatalogFileWriter.h
#pragma once

#include <string>
#include <type_traits>
#include <algorithm>

#include "windows.h"

#include "GlobalVars.h"
#include "CatalogFileException.h"

template <typename TChar, typename TString>
class CatalogFileWriter
{
public:
    // Создаёт/перезаписывает файл. Для UNICODE сразу пишет BOM UTF-16LE.
    // Бросает CatalogFileException(E_ECREATE | E_EWRITE).
    CatalogFileWriter(const TChar* pFileName, FileEncoding Encoding)
        : _Encoding(Encoding)
    {
        _hFile = Open(pFileName);

        if (_hFile == INVALID_HANDLE_VALUE)
        {
            throw CatalogFileException(E_ECREATE, "Can't create catalog file.");
        }

        // Деструктор при исключении из конструктора не вызывается,
        // поэтому закрываем дескриптор здесь.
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

    // Байты без учёта sizeof(TChar): BOM и возможные будущие кодировки.
    void WriteBytes(const void* pData, size_t Length)
    {
        const char* pBytes = static_cast<const char*>(pData);
        size_t Written = 0;

        // WriteFile может записать меньше запрошенного, поэтому пишем в цикле.
        while (Written < Length)
        {
            const DWORD ToWrite = static_cast<DWORD>(
                std::min<size_t>(Length - Written, 0x40000000));
            DWORD Chunk = 0;

            if (!WriteFile(_hFile, pBytes + Written, ToWrite, &Chunk, nullptr) || Chunk == 0)
            {
                throw CatalogFileException(E_EWRITE, "Can't write catalog file.");
            }

            Written += Chunk;
        }
    }

private:
    static HANDLE Open(const TChar* pFileName)
    {
        if constexpr (std::is_same_v<TChar, WCHAR>)
        {
            return CreateFileW(pFileName, GENERIC_WRITE, 0, nullptr,
                               CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        }
        else
        {
            return CreateFileA(pFileName, GENERIC_WRITE, 0, nullptr,
                               CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        }
    }

    void WritePreamble()
    {
        static const unsigned char Bom[] = { 0xFF, 0xFE };   // UTF-16LE

        if (_Encoding == FileEncoding::UNICODE)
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

    HANDLE       _hFile = INVALID_HANDLE_VALUE;
    FileEncoding _Encoding;
};
```

Решения:

- Класс шаблонный и полностью в заголовке. Это упрощает сборку: не нужны явные инстанцирования и отдельный `CatalogFileWriter.cpp`.
- `HANDLE` остаётся единственным полем, а закрытие идёт через `Close()` с защитой от двойного закрытия.
- Копирование и перемещение запрещены, чтобы нельзя было закрыть один дескриптор дважды.
- `Flush()` и перегрузку «писать в уже открытый HANDLE» убрал, так как они не нужны в текущем сценарии. Если понадобятся тесты, вернём.

## Как это стыкуется с `PackFilesW`

Общий шаблон записи оставляю свободной функцией. Состояние в нём не нужно.

```cpp
// CatalogWriter.h
template <typename TChar, typename TString>
int WriteCatalog(CatalogFileWriter<TChar, TString>& File, FileList<TChar, TString>& List)
{
    File.Write(List.GetHeaderLine());

    const TString Divider = List.GetDividingLine();
    if (!Divider.empty())                       // CSV разделителя не имеет
    {
        File.Write(Divider);
    }

    for (List.First(); !List.IsEnd(); List.Next())
    {
        if constexpr (std::is_same_v<TChar, WCHAR>)
            g_ProcessDataProcW(List.GetCurrentFileName(), (int)List.GetCurrentFileSize());
        else
            g_ProcessDataProc(List.GetCurrentFileName(), (int)List.GetCurrentFileSize());

        File.Write(List.GetCurrentFileLine());
    }

    File.Write(List.GetFooterLine());
    return SUCCESS;
}
```

```cpp
// PackFilesW: после проверки существования файла
try
{
    std::basic_regex<WCHAR> WildCardAsRegex(GetWildCardAsRegexW(), std::regex_constants::icase);
    WideStringOperations ops;

    SetCurrentDirectoryW(SrcPath);
    FileList<WCHAR, std::wstring> list(AddList, SrcPath, &ops, WildCardAsRegex);

    CatalogFileWriter<WCHAR, std::wstring> File(PackedFile, FileEncoding::UNICODE);
    return WriteCatalog(File, list);
}
catch (const CatalogFileException& e) { return e.GetErrorCode(); }
catch (...)                           { return E_EWRITE; }
```

`PackFiles` (ANSI) выглядит так же, с `char`, `std::string`, `AnsiStringOperations` и `FileEncoding::ANSI`.

Здесь есть изменение порядка действий. Сейчас файл создаётся до построения `FileList`. В новой схеме он создаётся после. Это даже лучше: при ошибке построения списка не остаётся пустого перезаписанного файла.

## Заодно в `PackFiles*`

`MessageBox` вызывается с `MB_YESNO`, а отмена проверяется как `rv == IDCANCEL`. Эта ветка никогда не сработает, поэтому ответ «Нет» не предотвращает перезапись. Предлагаю вынести проверку в `ConfirmOverwrite()` в `SupportFunc.cpp` и сравнивать с `IDNO`. Это отдельная правка, которую можно сделать независимо.

## Оставшиеся шаги по CSV

1. **`CsvLineGenerator<TFile, TChar, TString> : ILineGenerator`.**
   - `GetDividingLine()` возвращает пустую строку.
   - `GetFooterLine()` возвращает пустую строку: итог в CSV не нужен, иначе строка `total files …` испортит данные.
   - Дату и время формировать через `SYSTEMTIME` в виде `dd.mm.yyyy` и `hh:mm:ss`, без хвостовых пробелов, которые добавляют `ConvertDateToString` и `ConvertTimeToString`.
   - Размер в CSV нужен без разделителя тысяч.
2. **В `IStringOperations` и обеих реализациях** добавить `ConvertSizeToPlainString(DWORD64)` и `EscapeCsvField(const TChar*)`. Экранировать надо разделитель, кавычки `"` и пробелы по краям.
3. **Выбор генератора в конструкторе `FileList`:**
   ```cpp
   if (g_FormatParam.OutputFormat == CatalogFormat::Csv)
       _pLineGenerator = std::make_unique<CsvLineGenerator<TFile, TChar, TString>>(/* ops, SourceFolder, TotalSize, TotalFiles */);
   else
       _pLineGenerator = std::make_unique<TextLineGenerator<TFile, TChar, TString>>(/* как сейчас */);
   ```
   Для двух вариантов хватит `if`. Отдельную фабрику стоит заводить, только если форматов станет больше.
4. **Настройки.** Добавить `int OutputFormat` и `int CsvDelimiter` строго в конец `TFormatParam`, потому что ini пишется сырыми структурами. Обновить инициализатор в `GlobalVars.cpp`, добавить в `resource.h` ID 1033 и выше, в `CatalogMaker.rc` радиокнопки и комбобокс, и в `UIFunc.cpp` чтение и запись. Параметры отступов при выборе CSV отключать.
5. **Чтение CSV.** `CatalogReader` по-прежнему разбирает только табличный формат. Без отдельного CSV-ридера созданный CSV-каталог плагин как «архив» не откроет. Это нужно либо реализовать, либо явно указать в README.

## Файлы сборки

- Новые: `CatalogFileException.h`, `CatalogFileWriter.h`, `CatalogWriter.h`. Позже `CatalogFormat.h` и `CsvLineGenerator.h`.
- `.cpp`-файлов новых нет, поэтому `CATALOGMAKER_SRCS` и `<ClCompile>` не меняются.
- Добавить заголовки в `CATALOGMAKER_HDRS` в `CMakeLists.txt` и в `<ClInclude>` в `CatalogMaker.vcxproj` (сейчас там перечислены `ILineGenerator.h` и `TextLineGenerator.h`).
- Изменяемые: `FileList.h` (3 метода), `CatalogMaker.cpp` (`PackFiles` и `PackFilesW`).

Я в режиме Plan и ничего не изменял. Для реализации переключитесь в Act mode и скажите, с чего начать: с `CatalogFileWriter` и `WriteCatalog` (поведение вывода не меняется, можно сравнить побайтово) или сразу с `CsvLineGenerator`.
