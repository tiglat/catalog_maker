Я изучил кодовую базу проекта. Ниже представлен план добавления поддержки формата CSV для записи списка файлов.

## Текущее состояние (что уже есть)

Плагин записывает каталог файлов в фиксированном текстовом формате:
- `PackFiles` / `PackFilesW` в `CatalogMaker.cpp` — открывают выходной файл и по очереди записывают заголовок, разделитель, строки файлов и подвал через `FileList::GetHeaderLine()`, `GetList::GetDividingLine()`, `GetCurrentFileLine()`, `GetFooterLine()`.
- `FileList.h` — шаблонный класс, формирующий отформатированные строки с выравниванием по колонкам (отступы, фиксированная ширина).
- `GlobalVars.h` — `TFormatParam` хранит настройки отображения (`bIndentFiles`, `bIndentAll`, `Width`, `bExtSeparately`).
- Диалог настроек (`IDD_FORMATDLG`) управляется через `UIFunc.cpp` / `resource.h` / `CatalogMaker.rc`.

---

## Предлагаемый вариант реализации

### Подход
Добавить **«режим CSV»** как дополнительный формат вывода, переключаемый флагом `bCsvFormat` в `TFormatParam`. Когда флаг включён, плагин генерирует CSV-строки (заголовок + данные + подвал) вместо фиксированных колонок. Разделительная строка (`GetDividingLine`) в CSV не нужна и пропускается.

CSV значения, содержащие запятую, кавычку, перенос строки, экранируются по RFC 4180: значение оборачивается в двойные кавычки, внутренние кавычки удваиваются.

### Files to modify

| Файл | Изменение |
|------|-----------|
| `GlobalVars.h` | Добавить `BOOL bCsvFormat;` в структуру `TFormatParam` |
| `GlobalVars.cpp` | Инициализировать `bCsvFormat = FALSE` |
| `FileList.h` | Добавить шаблонные методы `GetCsvHeaderLine()`, `GetCsvCurrentFileLine()`, `GetCsvFooterLine()` и приватный хелпер `EscapeCsvValue()` |
| `CatalogMaker.cpp` | В `PackFiles` и `PackFilesW`: проверить `g_FormatParam.bCsvFormat`; если `TRUE` — записывать CSV-строки, пропустить `GetDividingLine` |
| `UIFunc.cpp` | Обрабатывать новую checkbox в диалоге Format (чтение/запись состояния) |
| `resource.h` | Добавить ID для новой checkbox, например `IDC_CHK_FORMAT_CSV` |
| `CatalogMaker.rc` | Добавить checkbox «CSV format» в `IDD_FORMATDLG` |

---

### Подробности по каждому файлу

#### 1. `GlobalVars.h`
В структуру `_TFormatParam` добавить поле:
```cpp
typedef struct _TFormatParam{
    BOOL bIndentFiles;
    BOOL bIndentAll;
    UINT Width;
    BOOL bExtSeparately;
    BOOL bCsvFormat;   // <-- новый флаг
} TFormatParam;
```

#### 2. `GlobalVars.cpp`
В инициализацию `g_FormatParam` добавить `FALSE`:
```cpp
TFormatParam g_FormatParam = { TRUE, FALSE, 3, FALSE, FALSE };
```

#### 3. `FileList.h`
Добавить в открытую часть класса `FileList`:

```cpp
TString GetCsvHeaderLine();
TString GetCsvCurrentFileLine();
TString GetCsvFooterLine();
```

И приватный метод:
```cpp
TString EscapeCsvValue(const TString& value);
```

**Логика методов:**

- `GetCsvHeaderLine()` — формирует строку заголовков, выбранных в настройках (File name, Extension, Size, Date, Time, Creation date, Creation time, Attr), разделённых запятыми. Без отступов и без разделительной строки.
- `GetCsvCurrentFileLine()` — для текущего элемента списка (файл или директория) собирает те же поля, что и в обычном формате, но разделённые запятыми, с экранированием каждого значения через `EscapeCsvValue`.
- `GetCsvFooterLine()` — строка итогов (количество файлов, общий размер) в CSV-виде.
- `EscapeCsvValue()` — если строка содержит `,`, `"`, `\r` или `\n`, оборачивает в `"..."` и удваивает внутренние `"`.

Шаблонные методы должны работать для `char`/`std::string` и `WCHAR`/`std::wstring` аналогично существующим методам `GetHeaderLine` и т.д.

#### 4. `CatalogMaker.cpp`
В `PackFiles` (ANSI) и `PackFilesW` (Unicode) после открытия файла:

```cpp
if (g_FormatParam.bCsvFormat)
{
    // CSV режим
    s = list.GetCsvHeaderLine();
    WriteFile(...);
    
    for (list.First(); !list.IsEnd(); list.Next())
    {
        g_ProcessDataProc(...);
        s = list.GetCsvCurrentFileLine();
        WriteFile(...);
    }
    
    s = list.GetCsvFooterLine();
    WriteFile(...);
}
else
{
    // текущий режим (header, dividing, lines, footer)
    // ... существующий код без изменений ...
}
```

Для Unicode-версии (`PackFilesW`) оставить запись BOM в начале файла, как сейчас.

#### 5. `resource.h`
Добавить:
```cpp
#define IDC_CHK_FORMAT_CSV 1033
```

#### 6. `CatalogMaker.rc`
В диалог `IDD_FORMATDLG` добавить checkbox:
```
CONTROL "CSV format", IDC_CHK_FORMAT_CSV, "Button", BS_AUTOCHECKBOX | BS_FLAT | WS_TABSTOP, 10, 70, 70, 10
```
(координаты подобрать под размер диалога, возможно увеличить высоту диалога)

#### 7. `UIFunc.cpp`
- В `OnInitOptionDialog` — устанавливать состояние checkbox из `g_FormatParam.bCsvFormat`.
- В `GetOptionsFromWindow` — читать состояние checkbox в `g_FormatParam.bCsvFormat`.

---

### Ограничения / допущения

1. **Чтение CSV обратно** (`CatalogReader`) в этой задаче не поддерживается — только запись. Если позже потребуется чтение, нужно будет добавить парсер CSV в `CatalogReader`.
2. **Локаль / разделитель**: используется запятая `,` как разделитель колонок, точка с запятой не поддерживается (можно расширить через настройку, если потребуется).
3. **Кодировка**: ANSI-версия записывает в текущей кодовой странице, Unicode — в UTF-16 LE с BOM, как и сейчас.
4. **UI**: добавляется одна checkbox на вкладке «Format»; существующие настройки отображения (отступы, ширина, раздельное расширение) в CSV-режиме игнорируются, так как CSV не использует фиксированную ширину колонок.

---

Если вариант устраивает, переключитесь в **Act mode** и я реализую все изменения. Нужно ли что-то уточнить (например, состав полей в CSV, поведение чтения, или расположение checkbox на форме)?