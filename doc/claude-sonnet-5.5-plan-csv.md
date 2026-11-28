Изучил код. Ниже — анализ и конкретный план, как добавить CSV, не ломая существующий текстовый формат и его чтение.

## 1. Что есть сейчас (точки, которые придётся затронуть)

| Место | Роль |
|---|---|
| `FileList.h:174–403` | Генерирует **готовые строки** текстового формата: `GetHeaderLine()`, `GetDividingLine()`, `GetCurrentFileLine()`, `GetFooterLine()`. Внутри — выравнивание пробелами по `_FileNameColWidth / _FileExtColWidth / _SizeColWidth` |
| `CatalogMaker.cpp:171–289` (`PackFiles`) и `:305–430` (`PackFilesW`) | Почти полностью дублируют друг друга; пишут шапку/разделитель/строки/футер через `WriteFile` |
| `CatalogReader.h:354` (`ParseListHeader`) | Обратное чтение фиксированной ширины: ищет подстроки `"File name"`, `"Ext"`, `"Size"` и вычисляет ширины по позиции первого пробела |
| `GlobalVars.h:68–73`, `GlobalVars.cpp:32` | `TFormatParam` — единственный «форматный» блок настроек |
| `SupportFunc.cpp:106` / `UIFunc.cpp:922` | Конфиг — **бинарный дамп структур** в `CatalogMaker.ini` (`fread/fwrite` по `sizeof`) |
| `CatalogMaker.rc:110`, `resource.h` | Диалог `IDD_FORMATDLG` (вкладка Format), следующий свободный ID контрола — `1033` |

Отсюда три важных следствия:

1. **CSV нельзя «вшить» в `GetCurrentFileLine()`** — там жёстко зашито выравнивание пробелами и запятые-разделители тысяч в размере (`ConvertFileSizeToString` даёт `1,234,567`, что в CSV превратится в текстовую строку и сломает числовой столбец в Excel).
2. **Дублирование `PackFiles`/`PackFilesW`** при добавлении второго формата даст 4 копии одинаковой логики — сначала нужно вынести запись в одну шаблонную функцию.
3. **`ParseListHeader` может упасть** на CSV-файле с расширением `.lst`: строка `File name;Ext;Size;...` проходит первую проверку (`"File name"` в позиции 0), а на второй строке `StrChr(..., ' ')` вернёт `nullptr` → вычисление `Width` из нулевого указателя. Нужна защитная валидация.

## 2. Предлагаемая архитектура

Небольшой, «плоский» рефакторинг в стиле проекта (без виртуальных иерархий, как и остальной код):

```
FileList.h            — сбор данных, сортировка, ТЕКСТОВЫЙ формат (без изменений в логике)
                      + один публичный аксессор: GetCurrentItem()
CsvListWriter.h NEW   — новый шаблонный класс: строка шапки и строка записи в CSV
CatalogWriter.h NEW   — шаблонные WriteCatalogLine()/WriteBom() с учётом кодировки
CatalogMaker.cpp      — PackFiles/PackFilesW сводятся к вызову общего шаблона
GlobalVars.h/.cpp     — OutputFormat + поля в TFormatParam
UIFunc.cpp/.rc/.h     — радиокнопки на вкладке Format
CatalogReader.h       — защита от чтения CSV как текстового формата
```

### 2.1. Формат CSV — правила (предлагаемые значения по умолчанию)

| Аспект | Решение | Почему |
|---|---|---|
| Разделитель | `;` по умолчанию, `,` — опцией | В русской локали `,` — десятичный разделитель, Excel ждёт `;`. RFC 4180 формально `,`, поэтому даём переключатель |
| Кавычки | RFC 4180: поле в кавычках, если содержит разделитель, `"`, `\r` или `\n`; внутренняя `"` удваивается | Файлы с запятыми/кавычками в именах не должны ломать таблицу |
| Перевод строки | `\r\n` | Совместимость с Excel/Notepad++ |
| Кодировка | **UTF-8 с BOM** всегда (и в `PackFiles`, и в `PackFilesW`) | Excel корректно угадывает UTF-8 только с BOM; UTF-16 для CSV поддерживается хуже |
| Размер | **Сырое число** без группировки (`1234567`) | Иначе Excel видит текст |
| Дата/время | ISO 8601: `YYYY-MM-DD`, `HH:MM:SS` | Сортируется и распознаётся как дата в любой локали. Оставить старый `dd.mm.yyyy` можно опцией |
| Шапка | Те же имена столбцов, что в текстовом режиме (`File name;Ext;Size;Date;Time;CrDate;CrTime;Attr`), без выравнивания | Совпадение набора столбцов = одна и та же логика `g_ViewParam` |
| Разделительная линия | Пустая строка (в CSV её нет) | |
| Футер («total files/total size») | **Не пишем** в CSV (опционально — можно вынести в настройку) | Ломает табличный формат и автофильтр |
| Каталоги | Имя с завершающим `\` (как в текстовом формате), остальные поля по `bApplyToDirs` | Сохраняем паритет; альтернатива — колонка `Type` = `dir`/`file` |

### 2.2. Изменения по файлам

**`GlobalVars.h`** — новый enum и поля (строго в конец структуры, т.к. она пишется в конфиг как blob):

```cpp
enum OutputFormat
{
    FORMAT_TEXT = 0,
    FORMAT_CSV  = 1
};

typedef struct _TFormatParam{
    BOOL bIndentFiles;
    BOOL bIndentAll;
    UINT Width;
    BOOL bExtSeparately;

    // New fields must stay at the end: configuration file is a binary dump of this struct
    OutputFormat Format;
    TCHAR        CsvDelimiter;
} TFormatParam;
```

**`GlobalVars.cpp:32`** — значения по умолчанию: `{ TRUE, FALSE, 3, FALSE, FORMAT_TEXT, ';' }`.

**Совместимость конфига** (`SupportFunc.cpp:106`) — старый `CatalogMaker.ini` короче новой структуры, `fread` вернёт 0 и хвост останется мусором. Читаем префиксом:

```cpp
const size_t LegacySize = offsetof(TFormatParam, Format);   // размер старой структуры
if (fread(&g_FormatParam, LegacySize, 1, OptionsFile) != 1)
{
    g_FormatParam = TFormatParam{TRUE, FALSE, 3, FALSE, FORMAT_TEXT, ';'};  // старый файл отсутствует/битый
}
else if (fread(&g_FormatParam.Format, sizeof(g_FormatParam.Format), 1, OptionsFile) != 1)
{
    // старый ini: новых полей нет — берём значения по умолчанию
    g_FormatParam.Format = FORMAT_TEXT;
    g_FormatParam.CsvDelimiter = ';';
}
```

**`FileList.h`** — один публичный аксессор к текущей записи (всё остальное не трогаем):

```cpp
public:
    const TFile* GetCurrentItem()
    {
        return _Cursor == _List->end() ? nullptr : (*_Cursor).get();
    }
```

**`CsvListWriter.h` (новый)** — вся «csv-специфика» изолирована здесь:

```cpp
template <typename TChar, typename TString, typename TFile>
class CsvListWriter
{
    IStringOperations<TChar, TString>* _pStringOperations;
    TChar _Delimiter;

public:
    CsvListWriter(IStringOperations<TChar, TString>* pOps, TChar Delimiter)
        : _pStringOperations(pOps), _Delimiter(Delimiter) {}

    TString GetHeaderLine();                              // "File name;Ext;Size;..."
    TString GetLine(const TFile& Item);                   // одна запись + "\r\n"

private:
    void AppendSeparator(TString& Line) { Line += _Delimiter; }
    void AppendField(TString& Line, const TChar* pValue); // экранирование
    void AppendField(TString& Line, DWORD64 Value);       // сырое число
    bool AppendDateField(TString& Line, const FILETIME& Time); // ISO 8601
};
```

Экранирование без изменения интерфейса `IStringOperations` (у `StrChr` нет const-версии):

```cpp
void AppendField(TString& Line, const TChar* pValue)
{
    if (pValue == nullptr) { return; }

    TString Value(pValue);
    bool NeedQuotes =
        Value.find(_Delimiter) != TString::npos ||
        Value.find('"')        != TString::npos ||
        Value.find('\r')       != TString::npos ||
        Value.find('\n')       != TString::npos;

    if (!NeedQuotes) { Line += Value; return; }

    Line += '"';
    for (const TChar Ch : Value)
    {
        if (Ch == '"') { Line += '"'; }
        Line += Ch;
    }
    Line += '"';
}
```

Дата — через **локальную копию** `FILETIME` (нельзя повторять текущий `InsertDateTime` из `FileList.h:952`, который делает `FileTimeToLocalFileTime(&pFileItem->DateTime, &pFileItem->DateTime)` — конвертацию in-place, повторный вызов даст неверное время):

```cpp
bool AppendDateField(TString& Line, const FILETIME& Time)
{
    FILETIME Local = Time;
    SYSTEMTIME St = {0};
    FileTimeToLocalFileTime(&Time, &Local);
    if (!FileTimeToSystemTime(&Local, &St)) { return false; }
    // "%04d-%02d-%02d %02d:%02d:%02d"
    return true;
}
```

**`CatalogWriter.h` (новый)** — запись строки с учётом целевой кодировки, чтобы не плодить копии:

```cpp
// Encodes and writes one already formatted line into the catalog file
template <typename TString>
bool WriteCatalogLine(HANDLE hFile, const TString& Line, FileEncoding Encoding);

template <typename TString>
bool WriteCatalogBom(HANDLE hFile, FileEncoding Encoding);
```

- `Encoding == UNICODE` → `WriteFile(..., Line.size() * sizeof(wchar_t))` (как сейчас);
- `Encoding == ANSI` → `WriteFile(..., Line.length())` (как сейчас);
- `Encoding == UTF8` → `WideCharToMultiByte(CP_UTF8, ...)` (для `PackFiles` сначала `MultiByteToWideChar(CP_ACP, ...)`), BOM `EF BB BF`.

**`CatalogMaker.cpp`** — вместо двух копий одна шаблонная функция; `PackFiles`/`PackFilesW` становятся тонкими обёртками:

```cpp
template <typename TChar, typename TString, typename TOps>
int WriteCatalog(
    const TChar* PackedFile,
    const TChar* SrcPath,
    const TChar* AddList,
    std::basic_regex<TChar>& WildCardAsRegex,
    TOps& Ops,
    bool IsUnicodeApi)
{
    bool IsCsv = g_FormatParam.Format == FORMAT_CSV;
    FileEncoding Encoding =
        IsCsv ? FileEncoding::UTF8 :
        (IsUnicodeApi ? FileEncoding::UNICODE : FileEncoding::ANSI);

    // CreateFile / WriteCatalogBom / ...

    FileList<FileListItem<TChar>, TChar, TString> list(AddList, SrcPath, &Ops, WildCardAsRegex);
    CsvListWriter<TChar, TString, FileListItem<TChar>> csv(&Ops, g_FormatParam.CsvDelimiter);

    if (IsCsv)
    {
        WriteCatalogLine(hFile, csv.GetHeaderLine(), Encoding);   // без разделительной линии
    }
    else
    {
        WriteCatalogLine(hFile, list.GetHeaderLine(),    Encoding);
        WriteCatalogLine(hFile, list.GetDividingLine(),  Encoding);
    }

    for (list.First(); !list.IsEnd(); list.Next())
    {
        // g_ProcessDataProc / g_ProcessDataProcW как сейчас
        TString Line = IsCsv
            ? csv.GetLine(*list.GetCurrentItem())
            : list.GetCurrentFileLine();
        if (!WriteCatalogLine(hFile, Line, Encoding)) { /* E_EWRITE */ }
    }

    if (!IsCsv)
    {
        WriteCatalogLine(hFile, list.GetFooterLine(), Encoding);
    }
    // ...
}
```

Побочный плюс: попутно устраняется дублирование ~120 строк.

### 2.3. Защита чтения (`CatalogReader.h`)

Минимально, но обязательно: если файл всё-таки открывают в TC (`.lst`), плагин должен вернуть `E_BAD_ARCHIVE`, а не падать. В `ParseListHeader`, на второй строке заголовка, добавить проверку, что это действительно разделительная линия из `-` и пробелов:

```cpp
if (_IsHeader == 1)
{
    if (_ListInfo[COL_NAME].StartIdx == 0) { return false; }

    // Text format always has a dividing line made of '-' and spaces.
    // Anything else means the file is not a catalog in text format (e.g. CSV).
    for (TChar* p = pStr; *p; ++p)
    {
        if (*p != '-' && *p != ' ') { return false; }
    }
    // ... существующий расчёт ширин ...
}
```

Полноценное чтение CSV — отдельная фаза (см. вопросы ниже).

### 2.4. UI

- `resource.h`: `IDC_GRP_OUTPUT 1033`, `IDC_RB_FORMAT_TEXT 1034`, `IDC_RB_FORMAT_CSV 1035`, `IDC_CHK_CSV_COMMA 1036`.
- `CatalogMaker.rc`, `IDD_FORMATDLG` (`:110`): в свободной нижней области (`y ≈ 65`) группа «Output format» с двумя радиокнопками; размеры дочернего диалога не должны превысить область таба, иначе нужно увеличивать `IDD_OPTIONSDLG` (`:69`).
- `UIFunc.cpp`:
  - `OnInitOptionDialog` (`:372`) — выставить `BST_CHECKED` по `g_FormatParam.Format`;
  - `GetOptionsFromWindow` (`:553`) — считать обратно;
  - `ChildDialogProc` (`:103`) — по `WM_COMMAND` от радиокнопок блокировать неактуальное для CSV: `IDC_CHK_FORMAT_FILES`, `IDC_CHK_FORMAT_ALL`, `IDC_ED_FORMAT_WIDTH` (отступы и выравнивание в CSV не имеют смысла). `IDC_CHK_FORMAT_EXT` оставить активным — в CSV это отдельная колонка.

### 2.5. Версии и документация

- `CMakeLists.txt:2` → `VERSION 4.3.0`; `CatalogMaker.rc:193` `FILEVERSION/PRODUCTVERSION` → `4,3,0,0` и строки `FileVersion/ProductVersion`.
- `README.ENG` / `README.RUS` — запись в «Change history».

## 3. Порядок работ

1. `GlobalVars.h/.cpp` — enum + поля + значения по умолчанию.
2. `SupportFunc.cpp` — корректное чтение конфига с обратной совместимостью.
3. `FileList.h` — `GetCurrentItem()`.
4. `CatalogWriter.h` — `WriteCatalogLine` / `WriteCatalogBom`.
5. `CsvListWriter.h` — шапка, запись, экранирование, ISO-дата, сырой размер.
6. `CatalogMaker.cpp` — вынести общий `WriteCatalog<TChar,TString>` и перевести оба API на него.
7. `CatalogReader.h` — валидация разделительной линии.
8. `resource.h` + `CatalogMaker.rc` + `UIFunc.cpp` — UI.
9. Версии/readme.

## 4. Проверка

- Сборка: `cmake -S . -B build -G "Visual Studio 18 2026" -A x64` затем `cmake --build build --config Release` (проект уже переведён на VS 2026 и CMake — `CMakeLists.txt`).
- Ручные кейсы: имена с `;`, `,`, `"`, пробелами, кириллицей и эмодзи; пустая папка; вложенные каталоги с `bFullName`; опции `Dir size`, `Creation Date&Time`, `Print extensions separately`.
- Открыть результат в Excel (числа — числами, даты — датами) и в Notepad++ (BOM, CRLF).
- Регресс: текстовый формат и открытие ранее созданных `.lst` через Enter в TC; открытие CSV-файла с расширением `.lst` не должно ронять TC.
- Проверить, что старый `CatalogMaker.ini` (без новых полей) читается и даёт `FORMAT_TEXT`.

## 5. Что стоит уточнить до реализации

1. **Разделитель**: по умолчанию `;` (Excel-ru) с переключателем на `,` — или только `,` по RFC 4180?
2. **Дата/время в CSV**: ISO `YYYY-MM-DD HH:MM:SS` или оставить привычный `dd.mm.yyyy` / `hh:mm.ss`?
3. **Футер** («total files / total size») в CSV: не писать совсем (рекомендую), писать отдельной строкой-комментарием или вынести в чекбокс?
4. **Чтение CSV** плагином (Enter в TC по CSV-файлу) — нужна ли поддержка в этой итерации или CSV только на запись?
5. **Колонка `Type`** (`file`/`dir`) в CSV вместо/вместе с завершающим `\` у каталогов?

Скажите, какой из вариантов по этим пяти пунктам вам ближе (или «все рекомендации по умолчанию») — и переключите на Act mode, я реализую по шагам.