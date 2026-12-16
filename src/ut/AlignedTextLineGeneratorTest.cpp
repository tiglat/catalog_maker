#include "LineGeneratorTestSupport.h"

#include <string>

/*****************************************************************************
    Unit tests for AlignedTextLineGenerator.
------------------------------------------------------------------------------
    Runned for both encodings through the typed test suite:
        TypeParam = char  -> ANSI catalog
        TypeParam = WCHAR -> Unicode catalog

    The layout used below: FileNameColWidth = 20, FileExtColWidth = 4,
    SizeColWidth = 10, TotalFiles = 2, TotalSize = 1234.
*****************************************************************************/

template <typename TChar>
class AlignedTextLineGeneratorTypedTest : public LineGeneratorFixture<TChar>
{
};

TYPED_TEST_SUITE(AlignedTextLineGeneratorTypedTest, GeneratorCharTypes);

namespace
{

TListLayout MakeLayout()
{
    TListLayout Layout;
    Layout.FileNameColWidth = 20;
    Layout.FileExtColWidth = 4;
    Layout.SizeColWidth = 10;
    Layout.TotalFiles = 2;
    Layout.TotalSize = 1234;

    return Layout;
}

} // namespace

TYPED_TEST(AlignedTextLineGeneratorTypedTest, HeaderLine)
{
    using String = typename CatalogReaderTraits<TypeParam>::String;

    g_ViewParam.bFileName = TRUE;
    g_ViewParam.bExt = TRUE;
    g_ViewParam.bSize = TRUE;
    g_FormatParam.bExtSeparately = TRUE;

    const String Source = ToStr<TypeParam>("C:\\src\\");
    AlignedTextLineGenerator<TestFileListItem<TypeParam>, TypeParam, String> Gen(this->StringOps(), Source, MakeLayout());

    const String Expected =
        ToStr<TypeParam>("File name") +
        Repeat<TypeParam>(static_cast<TypeParam>(' '), 15) +
        ToStr<TypeParam>("Ext") +
        Repeat<TypeParam>(static_cast<TypeParam>(' '), 4) +
        ToStr<TypeParam>("Size") +
        Repeat<TypeParam>(static_cast<TypeParam>(' '), 9) +
        ToStr<TypeParam>("\r\n");

    EXPECT_EQ(Expected, Gen.GetHeaderLine());
}

TYPED_TEST(AlignedTextLineGeneratorTypedTest, DividingLine)
{
    using String = typename CatalogReaderTraits<TypeParam>::String;

    g_ViewParam.bFileName = TRUE;
    g_ViewParam.bExt = TRUE;
    g_ViewParam.bSize = TRUE;
    g_FormatParam.bExtSeparately = TRUE;

    const String Source = ToStr<TypeParam>("C:\\src\\");
    AlignedTextLineGenerator<TestFileListItem<TypeParam>, TypeParam, String> Gen(this->StringOps(), Source, MakeLayout());

    const String Expected =
        Repeat<TypeParam>(static_cast<TypeParam>('-'), 20) +
        Repeat<TypeParam>(static_cast<TypeParam>(' '), 4) +
        Repeat<TypeParam>(static_cast<TypeParam>('-'), 4) +
        Repeat<TypeParam>(static_cast<TypeParam>(' '), 3) +
        Repeat<TypeParam>(static_cast<TypeParam>('-'), 10) +
        Repeat<TypeParam>(static_cast<TypeParam>(' '), 3) +
        ToStr<TypeParam>("\r\n");

    EXPECT_EQ(Expected, Gen.GetDividingLine());
}

TYPED_TEST(AlignedTextLineGeneratorTypedTest, FileLine)
{
    using String = typename CatalogReaderTraits<TypeParam>::String;

    g_ViewParam.bFileName = TRUE;
    g_ViewParam.bExt = TRUE;
    g_ViewParam.bSize = TRUE;
    g_FormatParam.bExtSeparately = TRUE;

    const String Source = ToStr<TypeParam>("C:\\src\\");
    AlignedTextLineGenerator<TestFileListItem<TypeParam>, TypeParam, String> Gen(this->StringOps(), Source, MakeLayout());

    TestFileItem<TypeParam> File;
    File.SetFile(ToStr<TypeParam>("readme"), ToStr<TypeParam>("txt"), String(), 1024, FILE_ATTRIBUTE_ARCHIVE);

    const String Expected =
        ToStr<TypeParam>("readme") +
        Repeat<TypeParam>(static_cast<TypeParam>(' '), 18) +
        ToStr<TypeParam>("txt") +
        Repeat<TypeParam>(static_cast<TypeParam>(' '), 4) +
        Repeat<TypeParam>(static_cast<TypeParam>(' '), 5) +
        ToStr<TypeParam>("1,024") +
        Repeat<TypeParam>(static_cast<TypeParam>(' '), 3) +
        ToStr<TypeParam>("\r\n");

    EXPECT_EQ(Expected, Gen.GetCurrentFileLine(File.Get()));
}

TYPED_TEST(AlignedTextLineGeneratorTypedTest, FooterLine)
{
    using String = typename CatalogReaderTraits<TypeParam>::String;

    g_ViewParam.bFileName = TRUE;
    g_ViewParam.bSize = TRUE;

    const String Source = ToStr<TypeParam>("C:\\src\\");
    AlignedTextLineGenerator<TestFileListItem<TypeParam>, TypeParam, String> Gen(this->StringOps(), Source, MakeLayout());

    EXPECT_EQ(ToStr<TypeParam>("\r\ntotal files 2    total size 1,234\n"), Gen.GetFooterLine());
}

TYPED_TEST(AlignedTextLineGeneratorTypedTest, DirectoryLine)
{
    using String = typename CatalogReaderTraits<TypeParam>::String;

    g_ViewParam.bDirName = TRUE;
    g_ViewParam.bApplyToDirs = TRUE;
    g_ViewParam.bDirSize = TRUE;

    const String Source = ToStr<TypeParam>("C:\\src\\");
    AlignedTextLineGenerator<TestFileListItem<TypeParam>, TypeParam, String> Gen(this->StringOps(), Source, MakeLayout());

    TestFileItem<TypeParam> Dir;
    Dir.SetDir(ToStr<TypeParam>("subdir\\"), 1234, FILE_ATTRIBUTE_DIRECTORY);

    const String Expected =
        ToStr<TypeParam>("subdir\\") +
        Repeat<TypeParam>(static_cast<TypeParam>(' '), 17) +
        Repeat<TypeParam>(static_cast<TypeParam>(' '), 5) +
        ToStr<TypeParam>("1,234") +
        Repeat<TypeParam>(static_cast<TypeParam>(' '), 3) +
        ToStr<TypeParam>("\r\n");

    EXPECT_EQ(Expected, Gen.GetCurrentFileLine(Dir.Get()));
}

TYPED_TEST(AlignedTextLineGeneratorTypedTest, FileLine_ExtInline)
{
    using String = typename CatalogReaderTraits<TypeParam>::String;

    g_ViewParam.bFileName = TRUE;
    g_ViewParam.bExt = TRUE;
    g_ViewParam.bSize = TRUE;
    g_FormatParam.bExtSeparately = FALSE;

    const String Source = ToStr<TypeParam>("C:\\src\\");
    AlignedTextLineGenerator<TestFileListItem<TypeParam>, TypeParam, String> Gen(this->StringOps(), Source, MakeLayout());

    TestFileItem<TypeParam> File;
    File.SetFile(ToStr<TypeParam>("readme"), ToStr<TypeParam>("txt"), String(), 1024, FILE_ATTRIBUTE_ARCHIVE);

    const String Expected =
        ToStr<TypeParam>("readme.txt") +
        Repeat<TypeParam>(static_cast<TypeParam>(' '), 14) +
        Repeat<TypeParam>(static_cast<TypeParam>(' '), 5) +
        ToStr<TypeParam>("1,024") +
        Repeat<TypeParam>(static_cast<TypeParam>(' '), 3) +
        ToStr<TypeParam>("\r\n");

    EXPECT_EQ(Expected, Gen.GetCurrentFileLine(File.Get()));
}

TYPED_TEST(AlignedTextLineGeneratorTypedTest, FileLine_FullName)
{
    using String = typename CatalogReaderTraits<TypeParam>::String;

    g_ViewParam.bFileName = TRUE;
    g_ViewParam.bExt = TRUE;
    g_ViewParam.bFullName = TRUE;
    g_FormatParam.bExtSeparately = FALSE;

    const String Source = ToStr<TypeParam>("C:\\src\\");
    AlignedTextLineGenerator<TestFileListItem<TypeParam>, TypeParam, String> Gen(this->StringOps(), Source, MakeLayout());

    TestFileItem<TypeParam> File;
    File.SetFile(ToStr<TypeParam>("f"), ToStr<TypeParam>("txt"), ToStr<TypeParam>("dir"), 0, 0);

    const String Expected =
        ToStr<TypeParam>("C:\\src\\dir\\f.txt") +
        Repeat<TypeParam>(static_cast<TypeParam>(' '), 8) +
        ToStr<TypeParam>("\r\n");

    EXPECT_EQ(Expected, Gen.GetCurrentFileLine(File.Get()));
}

TYPED_TEST(AlignedTextLineGeneratorTypedTest, DateAndTime)
{
    using String = typename CatalogReaderTraits<TypeParam>::String;

    g_ViewParam.bFileName = TRUE;
    g_ViewParam.bDate = TRUE;
    g_ViewParam.bTime = TRUE;

    const String Source = ToStr<TypeParam>("C:\\src\\");
    AlignedTextLineGenerator<TestFileListItem<TypeParam>, TypeParam, String> Gen(this->StringOps(), Source, MakeLayout());

    const FILETIME FileTime = MakeFileTimeUtc(2020, 1, 2, 3, 4, 5);

    TestFileItem<TypeParam> File;
    File.SetFile(ToStr<TypeParam>("f"), String(), String(), 0, 0);
    File.SetDateTime(FileTime, FileTime);

    String Date;
    String Time;
    ExpectedDateTime<TypeParam>(FileTime, this->StringOps(), Date, Time);

    const String Expected =
        ToStr<TypeParam>("f") +
        Repeat<TypeParam>(static_cast<TypeParam>(' '), 23) +
        Date +
        Repeat<TypeParam>(static_cast<TypeParam>(' '), 2) +
        Time +
        Repeat<TypeParam>(static_cast<TypeParam>(' '), 2) +
        ToStr<TypeParam>("\r\n");

    EXPECT_EQ(Expected, Gen.GetCurrentFileLine(File.Get()));
}

TYPED_TEST(AlignedTextLineGeneratorTypedTest, DateAndTimeAndAttr)
{
    using String = typename CatalogReaderTraits<TypeParam>::String;

    g_ViewParam.bFileName = TRUE;
    g_ViewParam.bDate = TRUE;
    g_ViewParam.bTime = TRUE;
    g_ViewParam.bAttr = TRUE;

    const String Source = ToStr<TypeParam>("C:\\src\\");
    AlignedTextLineGenerator<TestFileListItem<TypeParam>, TypeParam, String> Gen(this->StringOps(), Source, MakeLayout());

    const FILETIME FileTime = MakeFileTimeUtc(2020, 1, 2, 3, 4, 5);

    TestFileItem<TypeParam> File;
    File.SetFile(ToStr<TypeParam>("f"), String(), String(), 0, 0x20);
    File.SetDateTime(FileTime, FileTime);

    String Date;
    String Time;
    ExpectedDateTime<TypeParam>(FileTime, this->StringOps(), Date, Time);
    String Attr;
    ExpectedAttribute<TypeParam>(this->StringOps(), 0x20, Attr);

    const String Expected =
        ToStr<TypeParam>("f") +
        Repeat<TypeParam>(static_cast<TypeParam>(' '), 23) +
        Date +
        Repeat<TypeParam>(static_cast<TypeParam>(' '), 2) +
        Time +
        Repeat<TypeParam>(static_cast<TypeParam>(' '), 2) +
        Attr +
        ToStr<TypeParam>("\r\n");

    EXPECT_EQ(Expected, Gen.GetCurrentFileLine(File.Get()));
}
