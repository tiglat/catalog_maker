#include "CatalogTestSupport.h"

#include <cstdio>

/*****************************************************************************
    Unit tests for CatalogReader.
------------------------------------------------------------------------------
    Runned for both encodings through the typed test suite:
        TypeParam = char  -> ANSI catalog file
        TypeParam = WCHAR -> Unicode (UTF-16LE) catalog file

    Test catalogs are written to a temporary file by the fixture, because
    CatalogFileReader cannot be mocked (see CatalogTestSupport.h).
*****************************************************************************/

namespace
{

// Name width of the aligned text layout used by the tests
constexpr size_t NAME_COL_WIDTH = 20;

// Size width of the aligned text layout used by the tests
constexpr size_t SIZE_COL_WIDTH = 10;

// Column names line of the aligned text layout: "File name", "Size", "Attr"
template <typename TChar>
std::basic_string<TChar> AlignedHeaderLine()
{
    // "File name" padded to 24 chars, then "Size" (at index 24), 7 spaces
    // (to index 35), then "Attr"
    return Pad(ToStr<TChar>("File name"), 24) +
        ToStr<TChar>("Size") +
        Repeat<TChar>(static_cast<TChar>(' '), 7) +
        ToStr<TChar>("Attr");
}

// Dividing line matching AlignedHeaderLine:
// 20 dashes, 4 spaces, 10 dashes, 1 space, 4 dashes
template <typename TChar>
std::basic_string<TChar> AlignedDividerLine()
{
    return Repeat<TChar>(static_cast<TChar>('-'), NAME_COL_WIDTH) +
        Repeat<TChar>(static_cast<TChar>(' '), 4) +
        Repeat<TChar>(static_cast<TChar>('-'), SIZE_COL_WIDTH) +
        Repeat<TChar>(static_cast<TChar>(' '), 1) +
        Repeat<TChar>(static_cast<TChar>('-'), 4);
}

// Content line of the aligned text layout
template <typename TChar>
std::basic_string<TChar> AlignedItemLine(
    const std::basic_string<TChar>& Name,
    const std::basic_string<TChar>& Size,
    const std::basic_string<TChar>& Attr)
{
    return Pad(Name, NAME_COL_WIDTH) +
        Repeat<TChar>(static_cast<TChar>(' '), 4) +
        Pad(Size, SIZE_COL_WIDTH) +
        Repeat<TChar>(static_cast<TChar>(' '), 1) +
        Attr;
}

} // namespace

template <typename TChar>
class CatalogReaderTypedTest : public CatalogReaderFixture<TChar>
{
};

using ReaderCharTypes = ::testing::Types<char, WCHAR>;
TYPED_TEST_SUITE(CatalogReaderTypedTest, ReaderCharTypes);

// ----------------------------------------------------------------------------
// Delimiter separated (CSV) format
// ----------------------------------------------------------------------------

TYPED_TEST(CatalogReaderTypedTest, ReadsCsvItem)
{
    using String = typename CatalogReaderTraits<TypeParam>::String;

    this->WriteCatalogFile(
        ToStr<TypeParam>("File name|Ext|Size|Date|Time|Attr\r\n") +
        ToStr<TypeParam>("big|bin|1,234,567|01.02.2020|10:20.30|ra--\r\n"));

    auto Reader = this->OpenReader();
    ASSERT_NE(nullptr, Reader);

    TFileInfo<TypeParam> Info = {0};
    ASSERT_EQ(SUCCESS, Reader->ReadNext(Info));

    EXPECT_EQ(ToStr<TypeParam>("big.bin"), String(Info.Name));
    EXPECT_EQ(static_cast<DWORD64>(1234567), Info.iSize);
    EXPECT_EQ(1u, Info.Day);
    EXPECT_EQ(1u, Info.Month);
    EXPECT_EQ(120u, Info.Year);
    EXPECT_EQ(10u, Info.Hour);
    EXPECT_EQ(20u, Info.Minute);
    EXPECT_EQ(30u, Info.Second);
    EXPECT_EQ(static_cast<DWORD>(FILE_ATTRIBUTE_READONLY | FILE_ATTRIBUTE_ARCHIVE), Info.Attr);

    EXPECT_EQ(E_END_ARCHIVE, Reader->ReadNext(Info));
}

TYPED_TEST(CatalogReaderTypedTest, ReadsCsvItemsAndSkipsEmptyLines)
{
    using String = typename CatalogReaderTraits<TypeParam>::String;

    this->WriteCatalogFile(
        ToStr<TypeParam>("File name|Ext\r\n") +
        ToStr<TypeParam>("a|txt\r\n") +
        ToStr<TypeParam>("\r\n") +
        ToStr<TypeParam>("b|doc\r\n"));

    auto Reader = this->OpenReader();
    ASSERT_NE(nullptr, Reader);

    std::vector<TFileInfo<TypeParam>> Items;
    ASSERT_EQ(E_END_ARCHIVE, ReadAllItems(*Reader, Items));

    ASSERT_EQ(2u, Items.size());
    EXPECT_EQ(ToStr<TypeParam>("a.txt"), String(Items[0].Name));
    EXPECT_EQ(ToStr<TypeParam>("b.doc"), String(Items[1].Name));
}

TYPED_TEST(CatalogReaderTypedTest, CsvIgnoresUnknownColumns)
{
    using String = typename CatalogReaderTraits<TypeParam>::String;

    this->WriteCatalogFile(
        ToStr<TypeParam>("File name|CrDate|CrTime|Size\r\n") +
        ToStr<TypeParam>("a|01.02.2020|10:20.30|5\r\n"));

    auto Reader = this->OpenReader();
    ASSERT_NE(nullptr, Reader);

    TFileInfo<TypeParam> Info = {0};
    ASSERT_EQ(SUCCESS, Reader->ReadNext(Info));

    EXPECT_EQ(ToStr<TypeParam>("a"), String(Info.Name));
    EXPECT_EQ(static_cast<DWORD64>(5), Info.iSize);
    EXPECT_EQ(E_END_ARCHIVE, Reader->ReadNext(Info));
}

TYPED_TEST(CatalogReaderTypedTest, HeaderOnlyCsvReturnsEndArchive)
{
    this->WriteCatalogFile(ToStr<TypeParam>("File name|Ext\r\n"));

    auto Reader = this->OpenReader();
    ASSERT_NE(nullptr, Reader);

    TFileInfo<TypeParam> Info = {0};
    EXPECT_EQ(E_END_ARCHIVE, Reader->ReadNext(Info));
}

TYPED_TEST(CatalogReaderTypedTest, ReadsAcrossDataBlockBoundary)
{
    using String = typename CatalogReaderTraits<TypeParam>::String;

    const int ItemCount = 60;

    String Content = ToStr<TypeParam>("File name|Ext\r\n");
    std::vector<String> Names;

    for (int i = 0; i < ItemCount; ++i)
    {
        char Buf[32] = {0};
        std::snprintf(Buf, sizeof(Buf), "f%03d", i);

        String Name = ToStr<TypeParam>(Buf) + Repeat<TypeParam>(static_cast<TypeParam>('x'), 8);

        Names.push_back(Name);
        Content += Name + ToStr<TypeParam>("|txt\r\n");
    }

    this->WriteCatalogFile(Content);

    auto Reader = this->OpenReader();
    ASSERT_NE(nullptr, Reader);

    std::vector<TFileInfo<TypeParam>> Items;
    ASSERT_EQ(E_END_ARCHIVE, ReadAllItems(*Reader, Items));

    ASSERT_EQ(static_cast<size_t>(ItemCount), Items.size());

    for (int i = 0; i < ItemCount; ++i)
    {
        EXPECT_EQ(Names[i] + ToStr<TypeParam>(".txt"), String(Items[i].Name));
    }
}

// ----------------------------------------------------------------------------
// Column aligned text format
// ----------------------------------------------------------------------------

TYPED_TEST(CatalogReaderTypedTest, ReadsAlignedTextItem)
{
    using String = typename CatalogReaderTraits<TypeParam>::String;

    this->WriteCatalogFile(
        AlignedHeaderLine<TypeParam>() + ToStr<TypeParam>("\r\n") +
        AlignedDividerLine<TypeParam>() + ToStr<TypeParam>("\r\n") +
        AlignedItemLine<TypeParam>(ToStr<TypeParam>("readme.txt"), ToStr<TypeParam>("1,234"), ToStr<TypeParam>("ra--")) + ToStr<TypeParam>("\r\n"));

    auto Reader = this->OpenReader();
    ASSERT_NE(nullptr, Reader);

    TFileInfo<TypeParam> Info = {0};
    ASSERT_EQ(SUCCESS, Reader->ReadNext(Info));

    EXPECT_EQ(ToStr<TypeParam>("readme.txt"), String(Info.Name));
    EXPECT_EQ(static_cast<DWORD64>(1234), Info.iSize);
    EXPECT_EQ(static_cast<DWORD>(FILE_ATTRIBUTE_READONLY | FILE_ATTRIBUTE_ARCHIVE), Info.Attr);

    EXPECT_EQ(E_END_ARCHIVE, Reader->ReadNext(Info));
}

TYPED_TEST(CatalogReaderTypedTest, ReadsDirectoryAndBuildsFullNames)
{
    using String = typename CatalogReaderTraits<TypeParam>::String;

    this->WriteCatalogFile(
        AlignedHeaderLine<TypeParam>() + ToStr<TypeParam>("\r\n") +
        AlignedDividerLine<TypeParam>() + ToStr<TypeParam>("\r\n") +
        AlignedItemLine<TypeParam>(ToStr<TypeParam>("C:\\root\\subdir\\"), ToStr<TypeParam>(""), ToStr<TypeParam>("----")) + ToStr<TypeParam>("\r\n") +
        AlignedItemLine<TypeParam>(ToStr<TypeParam>("file.txt"), ToStr<TypeParam>("10"), ToStr<TypeParam>("ra--")) + ToStr<TypeParam>("\r\n"));

    auto Reader = this->OpenReader();
    ASSERT_NE(nullptr, Reader);

    TFileInfo<TypeParam> Dir = {0};
    ASSERT_EQ(SUCCESS, Reader->ReadNext(Dir));
    EXPECT_TRUE((Dir.Attr & 0x10) != 0);
    EXPECT_EQ(ToStr<TypeParam>("C:\\root\\subdir\\"), String(Dir.Name));

    TFileInfo<TypeParam> FileInfo = {0};
    ASSERT_EQ(SUCCESS, Reader->ReadNext(FileInfo));
    EXPECT_TRUE((FileInfo.Attr & 0x10) == 0);
    EXPECT_EQ(ToStr<TypeParam>("file.txt"), String(FileInfo.Name));

    TypeParam DirFullName[MAX_PATH] = {0};
    Reader->GetFullFileName(Dir, DirFullName);
    EXPECT_EQ(ToStr<TypeParam>("subdir\\"), String(DirFullName));

    TypeParam FileFullName[MAX_PATH] = {0};
    Reader->GetFullFileName(FileInfo, FileFullName);
    EXPECT_EQ(ToStr<TypeParam>("subdir\\file.txt"), String(FileFullName));

    EXPECT_EQ(E_END_ARCHIVE, Reader->ReadNext(FileInfo));
}

TYPED_TEST(CatalogReaderTypedTest, GetCurrentFileNameReturnsLastItem)
{
    using String = typename CatalogReaderTraits<TypeParam>::String;

    this->WriteCatalogFile(
        ToStr<TypeParam>("File name|Ext\r\n") +
        ToStr<TypeParam>("first|txt\r\n") +
        ToStr<TypeParam>("second|doc\r\n"));

    auto Reader = this->OpenReader();
    ASSERT_NE(nullptr, Reader);

    TFileInfo<TypeParam> Info = {0};
    ASSERT_EQ(SUCCESS, Reader->ReadNext(Info));
    ASSERT_EQ(SUCCESS, Reader->ReadNext(Info));

    EXPECT_EQ(ToStr<TypeParam>("second.doc"), String(Reader->GetCurrentFileName()));
}

TYPED_TEST(CatalogReaderTypedTest, HeaderOnlyAlignedTextReturnsEndArchive)
{
    this->WriteCatalogFile(
        AlignedHeaderLine<TypeParam>() + ToStr<TypeParam>("\r\n") +
        AlignedDividerLine<TypeParam>() + ToStr<TypeParam>("\r\n"));

    auto Reader = this->OpenReader();
    ASSERT_NE(nullptr, Reader);

    TFileInfo<TypeParam> Info = {0};
    EXPECT_EQ(E_END_ARCHIVE, Reader->ReadNext(Info));
}

TYPED_TEST(CatalogReaderTypedTest, SingleNameColumnAlignedTextDetectedByDivider)
{
    using String = typename CatalogReaderTraits<TypeParam>::String;

    const std::basic_string<TypeParam> Divider =
        Repeat<TypeParam>(static_cast<TypeParam>('-'), 10) +
        Repeat<TypeParam>(static_cast<TypeParam>(' '), 3);

    this->WriteCatalogFile(
        ToStr<TypeParam>("File name\r\n") +
        Divider + ToStr<TypeParam>("\r\n") +
        Pad(ToStr<TypeParam>("a"), 10) + ToStr<TypeParam>("\r\n"));

    auto Reader = this->OpenReader();
    ASSERT_NE(nullptr, Reader);

    TFileInfo<TypeParam> Info = {0};
    ASSERT_EQ(SUCCESS, Reader->ReadNext(Info));
    EXPECT_EQ(ToStr<TypeParam>("a"), String(Info.Name));
    EXPECT_EQ(E_END_ARCHIVE, Reader->ReadNext(Info));
}

TYPED_TEST(CatalogReaderTypedTest, FooterLineEndsArchive)
{
    this->WriteCatalogFile(
        AlignedHeaderLine<TypeParam>() + ToStr<TypeParam>("\r\n") +
        AlignedDividerLine<TypeParam>() + ToStr<TypeParam>("\r\n") +
        AlignedItemLine<TypeParam>(ToStr<TypeParam>("readme.txt"), ToStr<TypeParam>("1,234"), ToStr<TypeParam>("ra--")) + ToStr<TypeParam>("\r\n") +
        ToStr<TypeParam>("total files 1    total size 1,234\n"));

    auto Reader = this->OpenReader();
    ASSERT_NE(nullptr, Reader);

    TFileInfo<TypeParam> Info = {0};
    ASSERT_EQ(SUCCESS, Reader->ReadNext(Info));
    EXPECT_EQ(ToStr<TypeParam>("readme.txt"), std::basic_string<TypeParam>(Info.Name));
    EXPECT_EQ(E_END_ARCHIVE, Reader->ReadNext(Info));
}

// ----------------------------------------------------------------------------
// Invalid catalogs
// ----------------------------------------------------------------------------

TYPED_TEST(CatalogReaderTypedTest, EmptyFileReturnsEndArchive)
{
    this->WriteCatalogFile(typename CatalogReaderTraits<TypeParam>::String());

    auto Reader = this->OpenReader();
    ASSERT_NE(nullptr, Reader);

    TFileInfo<TypeParam> Info = {0};
    EXPECT_EQ(E_END_ARCHIVE, Reader->ReadNext(Info));
}

TYPED_TEST(CatalogReaderTypedTest, NonCatalogSingleLineReturnsBadArchive)
{
    this->WriteCatalogFile(ToStr<TypeParam>("hello\r\n"));

    auto Reader = this->OpenReader();
    ASSERT_NE(nullptr, Reader);

    TFileInfo<TypeParam> Info = {0};
    EXPECT_EQ(E_BAD_ARCHIVE, Reader->ReadNext(Info));
}

TYPED_TEST(CatalogReaderTypedTest, NonCatalogTwoLinesReturnsBadArchive)
{
    this->WriteCatalogFile(ToStr<TypeParam>("hello\r\nworld\r\n"));

    auto Reader = this->OpenReader();
    ASSERT_NE(nullptr, Reader);

    TFileInfo<TypeParam> Info = {0};
    EXPECT_EQ(E_BAD_ARCHIVE, Reader->ReadNext(Info));
}
