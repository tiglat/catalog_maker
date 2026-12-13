#include "LineGeneratorTestSupport.h"

#include <string>

/*****************************************************************************
    Unit tests for CsvLineGenerator.
------------------------------------------------------------------------------
    Runned for both encodings through the typed test suite:
        TypeParam = char  -> ANSI catalog
        TypeParam = WCHAR -> Unicode catalog
*****************************************************************************/

template <typename TChar>
class CsvLineGeneratorTypedTest : public LineGeneratorFixture<TChar>
{
};

TYPED_TEST_SUITE(CsvLineGeneratorTypedTest, GeneratorCharTypes);

TYPED_TEST(CsvLineGeneratorTypedTest, HeaderLine_ExtAndSize)
{
    using String = typename CatalogReaderTraits<TypeParam>::String;

    g_ViewParam.bFileName = TRUE;
    g_ViewParam.bExt = TRUE;
    g_ViewParam.bSize = TRUE;
    g_FormatParam.bExtSeparately = TRUE;

    const String Source = ToStr<TypeParam>("C:\\src\\");
    CsvLineGenerator<TestFileListItem<TypeParam>, TypeParam, String> Gen(this->StringOps(), Source);

    EXPECT_EQ(ToStr<TypeParam>("File name|Ext|Size\r\n"), Gen.GetHeaderLine());
}

TYPED_TEST(CsvLineGeneratorTypedTest, FileLine_ExtSeparate)
{
    using String = typename CatalogReaderTraits<TypeParam>::String;

    g_ViewParam.bFileName = TRUE;
    g_ViewParam.bExt = TRUE;
    g_ViewParam.bSize = TRUE;
    g_FormatParam.bExtSeparately = TRUE;

    const String Source = ToStr<TypeParam>("C:\\src\\");
    CsvLineGenerator<TestFileListItem<TypeParam>, TypeParam, String> Gen(this->StringOps(), Source);

    TestFileItem<TypeParam> File;
    File.SetFile(ToStr<TypeParam>("readme"), ToStr<TypeParam>("txt"), String(), 1024, FILE_ATTRIBUTE_ARCHIVE);

    EXPECT_EQ(ToStr<TypeParam>("readme|txt|1,024\r\n"), Gen.GetCurrentFileLine(File.Get()));
}

TYPED_TEST(CsvLineGeneratorTypedTest, FileLine_ExtInline)
{
    using String = typename CatalogReaderTraits<TypeParam>::String;

    g_ViewParam.bFileName = TRUE;
    g_ViewParam.bExt = TRUE;
    g_ViewParam.bSize = TRUE;
    g_FormatParam.bExtSeparately = FALSE;

    const String Source = ToStr<TypeParam>("C:\\src\\");
    CsvLineGenerator<TestFileListItem<TypeParam>, TypeParam, String> Gen(this->StringOps(), Source);

    TestFileItem<TypeParam> File;
    File.SetFile(ToStr<TypeParam>("readme"), ToStr<TypeParam>("txt"), String(), 1024, FILE_ATTRIBUTE_ARCHIVE);

    EXPECT_EQ(ToStr<TypeParam>("File name|Size\r\n"), Gen.GetHeaderLine());
    EXPECT_EQ(ToStr<TypeParam>("readme.txt|1,024\r\n"), Gen.GetCurrentFileLine(File.Get()));
}

TYPED_TEST(CsvLineGeneratorTypedTest, DirectoryLine)
{
    using String = typename CatalogReaderTraits<TypeParam>::String;

    g_ViewParam.bFileName = TRUE;
    g_ViewParam.bExt = TRUE;
    g_ViewParam.bSize = TRUE;
    g_FormatParam.bExtSeparately = TRUE;

    const String Source = ToStr<TypeParam>("C:\\src\\");
    CsvLineGenerator<TestFileListItem<TypeParam>, TypeParam, String> Gen(this->StringOps(), Source);

    TestFileItem<TypeParam> Dir;
    Dir.SetDir(ToStr<TypeParam>("subdir\\"), 0, FILE_ATTRIBUTE_DIRECTORY);

    EXPECT_EQ(ToStr<TypeParam>("subdir\\||\r\n"), Gen.GetCurrentFileLine(Dir.Get()));
}

TYPED_TEST(CsvLineGeneratorTypedTest, AttrColumn)
{
    using String = typename CatalogReaderTraits<TypeParam>::String;

    g_ViewParam.bFileName = TRUE;
    g_ViewParam.bAttr = TRUE;

    const String Source = ToStr<TypeParam>("C:\\src\\");
    CsvLineGenerator<TestFileListItem<TypeParam>, TypeParam, String> Gen(this->StringOps(), Source);

    TestFileItem<TypeParam> File;
    File.SetFile(ToStr<TypeParam>("f"), String(), String(), 0, FILE_ATTRIBUTE_READONLY | FILE_ATTRIBUTE_ARCHIVE);

    EXPECT_EQ(ToStr<TypeParam>("File name|Attr\r\n"), Gen.GetHeaderLine());
    EXPECT_EQ(ToStr<TypeParam>("f|ra--\r\n"), Gen.GetCurrentFileLine(File.Get()));
}

TYPED_TEST(CsvLineGeneratorTypedTest, DateAndTimeColumns)
{
    using String = typename CatalogReaderTraits<TypeParam>::String;

    g_ViewParam.bFileName = TRUE;
    g_ViewParam.bDate = TRUE;
    g_ViewParam.bTime = TRUE;

    const String Source = ToStr<TypeParam>("C:\\src\\");
    CsvLineGenerator<TestFileListItem<TypeParam>, TypeParam, String> Gen(this->StringOps(), Source);

    const FILETIME FileTime = MakeFileTimeUtc(2020, 1, 2, 3, 4, 5);

    TestFileItem<TypeParam> File;
    File.SetFile(ToStr<TypeParam>("f"), String(), String(), 0, 0);
    File.SetDateTime(FileTime, FileTime);

    String Date;
    String Time;
    ExpectedDateTime<TypeParam>(FileTime, this->StringOps(), Date, Time);

    EXPECT_EQ(ToStr<TypeParam>("f|") + Date + ToStr<TypeParam>("|") + Time + ToStr<TypeParam>("\r\n"),
        Gen.GetCurrentFileLine(File.Get()));
}

TYPED_TEST(CsvLineGeneratorTypedTest, DividingAndFooterAreEmpty)
{
    using String = typename CatalogReaderTraits<TypeParam>::String;

    const String Source = ToStr<TypeParam>("C:\\src\\");
    CsvLineGenerator<TestFileListItem<TypeParam>, TypeParam, String> Gen(this->StringOps(), Source);

    EXPECT_EQ(String(), Gen.GetDividingLine());
    EXPECT_EQ(String(), Gen.GetFooterLine());
}

TYPED_TEST(CsvLineGeneratorTypedTest, FullNamePrefixesSourceFolder)
{
    using String = typename CatalogReaderTraits<TypeParam>::String;

    g_ViewParam.bFileName = TRUE;
    g_ViewParam.bExt = TRUE;
    g_ViewParam.bFullName = TRUE;
    g_FormatParam.bExtSeparately = FALSE;

    const String Source = ToStr<TypeParam>("C:\\src\\");
    CsvLineGenerator<TestFileListItem<TypeParam>, TypeParam, String> Gen(this->StringOps(), Source);

    TestFileItem<TypeParam> File;
    File.SetFile(ToStr<TypeParam>("f"), ToStr<TypeParam>("txt"), ToStr<TypeParam>("dir"), 0, 0);

    EXPECT_EQ(ToStr<TypeParam>("C:\\src\\dir\\f.txt\r\n"), Gen.GetCurrentFileLine(File.Get()));
}
