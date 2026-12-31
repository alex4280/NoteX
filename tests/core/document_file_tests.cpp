#include "core/document_file.h"
#include "core/document_state.h"
#include "core/path_identity.h"

#include <QFile>
#include <QTemporaryDir>
#include <QtTest>

using notex::core::DocumentFile;
using notex::core::DocumentState;
using notex::core::LineEnding;
using notex::core::TextEncoding;

namespace {

bool writeBytes(const QString& path, const QByteArray& bytes) {
    QFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size();
}

QByteArray readBytes(const QString& path) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return {};
    }
    return file.readAll();
}

} // namespace

class DocumentFileTests final : public QObject {
    Q_OBJECT

  private slots:
    void newDocumentDefaults();
    void loadsUtf8AndDetectsCrlf();
    void loadsUtf8BomAndDetectsLf();
    void fallsBackToWindows1251();
    void invalidUtf8BomFallsBackWithoutLosingBytes();
    void windows1251PreservesEveryByte();
    void detectsPredominantLineEnding();
    void savesUtf8BomWithCrlf();
    void savesAndLoadsWindows1251();
    void failedWindows1251EncodingDoesNotReplaceFile();
    void renamesFileWithoutReplacingExistingFile();
    void normalizesEquivalentFilePaths();
    void utf16FormatsRoundTrip_data();
    void utf16FormatsRoundTrip();
    void rejectsMalformedUtf16_data();
    void rejectsMalformedUtf16();
    void loadsAndSavesMacintoshCr();
    void fallbackEncodingDoesNotReplaceInvalidText();
    void utf16PreservesLeadingBomCharacterAndRejectsInvalidSave();
    void legacyEncodingsReadAndWriteKnownBytes_data();
    void legacyEncodingsReadAndWriteKnownBytes();
    void legacyEncodingErrorsPreserveFiles_data();
    void legacyEncodingErrorsPreserveFiles();
    void windows1258EncodesVietnameseToneMarks();
    void loadBoundariesAndLateFallback();
    void saveFromBlocksChecksLengthAndEncoding();
    void normalizeMixedEndingsAcrossChunks();
    void largeSavePreservesEncodingBoundaries();
    void largeLegacySaveKeepsStateAndErrorPosition();
};

void DocumentFileTests::loadBoundariesAndLateFallback() {
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const auto path = directory.filePath("read.txt");
    const QByteArray bom = QByteArray::fromHex("efbbbf");
    DocumentFile file;
    for (int delta = 0; delta <= 3; ++delta) {
        const auto text = QString(QChar(0xfeff)) + QString(256 * 1024 - 3 - delta, u'a') +
                          QStringLiteral("🌎\ufeffЖ") + QString(600 * 1024, u'b');
        auto bytes = bom + text.toUtf8();
        QVERIFY(writeBytes(path, bytes));
        const auto result = file.load(path);
        QVERIFY(result.success);
        QCOMPARE(result.document.encoding, TextEncoding::Utf8Bom);
        QCOMPARE(result.document.text, text);
        bytes.append("\xf0\x90", 2);
        QVERIFY(writeBytes(path, bytes));
        QVERIFY(!file.load(path, TextEncoding::Utf8).success);
        const auto fallback = file.load(path);
        QVERIFY(fallback.success);
        QCOMPARE(fallback.document.encoding, TextEncoding::Windows1251);
        QVERIFY(file.save(path, fallback.document.text, TextEncoding::Windows1251, LineEnding::Lf)
                    .success);
        QCOMPARE(readBytes(path), bytes);
    }
}

void DocumentFileTests::saveFromBlocksChecksLengthAndEncoding() {
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const auto path = directory.filePath("save.txt");
    const auto original = QByteArray("untouched");
    DocumentFile file;
    const auto save = [&](QStringList pieces, qsizetype length, TextEncoding encoding) {
        return file.saveBlocks(
            path, length, [&] { return pieces.isEmpty() ? QString() : pieces.takeFirst(); },
            encoding, LineEnding::Crlf);
    };
    for (auto encoding :
         {TextEncoding::Utf8, TextEncoding::Utf8Bom, TextEncoding::Utf16LeBom,
          TextEncoding::Utf16BeBom, TextEncoding::Windows1251, TextEncoding::Windows1252}) {
        QVERIFY(writeBytes(path, original));
        for (auto length : {2, 4}) {
            QVERIFY(!save({"a\n", "b"}, length, encoding).success);
            QCOMPARE(readBytes(path), original);
        }
        const auto broken = save({"a\n", QString(QChar(0xd800))}, 3, encoding);
        QVERIFY(!broken.success);
        QCOMPARE(broken.error.kind, notex::core::FileErrorKind::Encode);
        QCOMPARE(readBytes(path), original);
        QVERIFY(save({"a\n", "\n", "b\n"}, 5, encoding).success);
        const auto result = file.load(path, encoding);
        QVERIFY(result.success);
        QCOMPARE(result.document.text, QStringLiteral("a\n\nb\n"));
        QCOMPARE(result.document.lineEnding, LineEnding::Crlf);
    }
    const auto korean = QStringLiteral("한\n글");
    QVERIFY(file.save(path, korean, TextEncoding::Iso2022Kr, LineEnding::Crlf).success);
    const auto expected = readBytes(path);
    QVERIFY(
        save({QStringLiteral("한\n"), QStringLiteral("글")}, korean.size(), TextEncoding::Iso2022Kr)
            .success);
    QCOMPARE(readBytes(path), expected);
}

void DocumentFileTests::normalizeMixedEndingsAcrossChunks() {
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const auto path = directory.filePath("mixed.txt");
    DocumentFile file;
    const QString prefix(256 * 1024 - 1, u'a');
    for (const auto& boundary : {QStringLiteral("\r\n"), QStringLiteral("😀")}) {
        const auto text = prefix + boundary + QStringLiteral("\rX\r\nY\n\n") + prefix;
        for (auto ending : {LineEnding::Lf, LineEnding::Cr, LineEnding::Crlf}) {
            auto expected = QString(text).replace(QStringLiteral("\r\n"), QStringLiteral("\n"));
            if (ending == LineEnding::Cr)
                expected.replace(u'\n', u'\r');
            else if (ending == LineEnding::Crlf)
                expected.replace(u'\n', QStringLiteral("\r\n"));
            QVERIFY(file.save(path, text, TextEncoding::Utf8, ending).success);
            QCOMPARE(readBytes(path), expected.toUtf8());
        }
    }
}

void DocumentFileTests::largeSavePreservesEncodingBoundaries() {
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const auto path = directory.filePath("chunks.txt");
    const QString prefix(65535, u'a');
    for (const auto encoding : {TextEncoding::Utf8, TextEncoding::Utf8Bom, TextEncoding::Utf16LeBom,
                                TextEncoding::Utf16BeBom}) {
        for (const auto ending : {LineEnding::Crlf, LineEnding::Lf, LineEnding::Cr}) {
            for (const auto& boundary : {QStringLiteral("\r\n"), QStringLiteral("😀")}) {
                const auto source = prefix + boundary + prefix + QStringLiteral("\nЖ");
                QVERIFY(DocumentFile().save(path, source, encoding, ending).success);
                const auto loaded = DocumentFile().load(path);
                QVERIFY(loaded.success);
                QCOMPARE(loaded.document.text,
                         QString(source).replace(QStringLiteral("\r\n"), QStringLiteral("\n")));
                QCOMPARE(loaded.document.encoding, encoding);
                QCOMPARE(loaded.document.lineEnding, ending);
            }
        }
    }
}

void DocumentFileTests::largeLegacySaveKeepsStateAndErrorPosition() {
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const auto path = directory.filePath("legacy.txt");
    const QString prefix(65535, u'a');
    const QByteArray ascii(65535, 'a');
    DocumentFile file;
    QVERIFY(
        file.save(path, prefix + QStringLiteral("日本"), TextEncoding::Iso2022Jp, LineEnding::Lf)
            .success);
    QCOMPARE(readBytes(path), ascii + QByteArray::fromHex("1b2442467c4b5c1b2842"));
    QVERIFY(
        file.save(path, prefix + QStringLiteral("한글"), TextEncoding::Iso2022Kr, LineEnding::Lf)
            .success);
    const auto original =
        QByteArray::fromHex("1b242943") + ascii + QByteArray::fromHex("0e4751315b0f");
    QCOMPARE(readBytes(path), original);
    for (const auto encoding : {TextEncoding::Windows1251, TextEncoding::Windows1252,
                                TextEncoding::Iso2022Jp, TextEncoding::Iso2022Kr}) {
        const auto result =
            file.save(path, prefix + QStringLiteral("\n\n😀"), encoding, LineEnding::Crlf);
        QVERIFY(!result.success);
        QCOMPARE(result.error.kind, notex::core::FileErrorKind::Encode);
        QCOMPARE(result.error.characterPosition, prefix.size() + 4);
        QCOMPARE(readBytes(path), original);
    }
}

void DocumentFileTests::legacyEncodingsReadAndWriteKnownBytes_data() {
    QTest::addColumn<TextEncoding>("encoding");
    QTest::addColumn<QString>("character");
    QTest::addColumn<QByteArray>("bytes");
    const auto row = [](const char* name, TextEncoding encoding, const char* text,
                        const char* hex) {
        QTest::newRow(name) << encoding << QString::fromUtf8(text) << QByteArray::fromHex(hex);
    };
    row("windows-1252", TextEncoding::Windows1252, "€", "80");
    row("iso-8859-1", TextEncoding::Iso8859_1, "ÿ", "ff");
    row("iso-8859-3", TextEncoding::Iso8859_3, "Ħ", "a1");
    row("iso-8859-15", TextEncoding::Iso8859_15, "€", "a4");
    row("macintosh", TextEncoding::Macintosh, "é", "8e");
    row("ibm437", TextEncoding::Ibm437, "░", "b0");
    row("windows-1256", TextEncoding::Windows1256, "ش", "d4");
    row("iso-8859-6", TextEncoding::Iso8859_6, "ش", "d4");
    row("windows-1257", TextEncoding::Windows1257, "Ž", "de");
    row("iso-8859-4", TextEncoding::Iso8859_4, "Ŗ", "a3");
    row("windows-1250", TextEncoding::Windows1250, "Ł", "a3");
    row("x-mac-ce", TextEncoding::MacCentralEurope, "Ą", "84");
    row("iso-8859-2", TextEncoding::Iso8859_2, "Ł", "a3");
    row("ibm852", TextEncoding::Ibm852, "Ł", "9d");
    row("windows-1251", TextEncoding::Windows1251, "Я", "df");
    row("x-mac-cyrillic", TextEncoding::MacCyrillic, "Я", "9f");
    row("cp866", TextEncoding::Cp866, "Я", "9f");
    row("ibm855", TextEncoding::Ibm855, "Я", "e0");
    row("iso-8859-5", TextEncoding::Iso8859_5, "Я", "cf");
    row("koi8-r", TextEncoding::Koi8R, "Я", "f1");
    row("koi8-u", TextEncoding::Koi8U, "Ї", "b7");
    row("iso-8859-13", TextEncoding::Iso8859_13, "Õ", "d5");
    row("windows-1253", TextEncoding::Windows1253, "Ω", "d9");
    row("iso-8859-7", TextEncoding::Iso8859_7, "Ω", "d9");
    row("windows-1255", TextEncoding::Windows1255, "ש", "f9");
    row("iso-8859-8", TextEncoding::Iso8859_8, "ש", "f9");
    row("shift-jis", TextEncoding::ShiftJis, "日ｶ", "93fab6");
    row("euc-jp", TextEncoding::EucJp, "日ｶ丂", "c6fc8eb68fb0a1");
    row("iso-2022-jp", TextEncoding::Iso2022Jp, "¥日本", "1b284a5c1b2442467c4b5c1b2842");
    row("euc-kr", TextEncoding::EucKr, "한글", "c7d1b1db");
    row("ks-c-5601", TextEncoding::KsC5601, "갂", "8141");
    row("iso-2022-kr", TextEncoding::Iso2022Kr, "A한글", "1b242943410e4751315b0f");
    row("ibm865", TextEncoding::Ibm865, "ø", "9b");
    row("gb2312", TextEncoding::Gb2312, "汉字", "babad7d6");
    row("gb18030", TextEncoding::Gb18030, "汉𠀀", "baba95328236");
    row("windows-874", TextEncoding::Windows874, "ก", "a1");
    row("windows-1254", TextEncoding::Windows1254, "Ğ", "d0");
    row("iso-8859-9", TextEncoding::Iso8859_9, "Ğ", "d0");
    row("big5", TextEncoding::Big5, "漢字", "ba7ea672");
    row("windows-1258", TextEncoding::Windows1258, "ă", "e3");
    row("ibm850", TextEncoding::Ibm850, "ø", "9b");
}

void DocumentFileTests::legacyEncodingsReadAndWriteKnownBytes() {
    QFETCH(TextEncoding, encoding);
    QFETCH(QString, character);
    QFETCH(QByteArray, bytes);
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString path = directory.filePath(QStringLiteral("legacy.txt"));
    QVERIFY(writeBytes(path, bytes + "\r\nASCII"));

    const DocumentFile file;
    const auto loaded = file.load(path, encoding);
    QVERIFY(loaded.success);
    QCOMPARE(loaded.document.text, character + QStringLiteral("\nASCII"));
    QCOMPARE(loaded.document.encoding, encoding);
    QCOMPARE(loaded.document.lineEnding, LineEnding::Crlf);
    QVERIFY(file.save(path, loaded.document.text, encoding, LineEnding::Lf).success);
    QCOMPARE(readBytes(path), bytes + "\nASCII");
}

void DocumentFileTests::legacyEncodingErrorsPreserveFiles_data() {
    QTest::addColumn<TextEncoding>("encoding");
    QTest::addColumn<QByteArray>("invalid");
    QTest::newRow("shift-jis-truncated") << TextEncoding::ShiftJis << QByteArray::fromHex("93");
    QTest::newRow("iso-2022-jp-truncated")
        << TextEncoding::Iso2022Jp << QByteArray::fromHex("1b244246");
    QTest::newRow("iso-2022-kr-undesignated")
        << TextEncoding::Iso2022Kr << QByteArray::fromHex("0e4751");
    QTest::newRow("gb18030-invalid-range")
        << TextEncoding::Gb18030 << QByteArray::fromHex("8431a530");
    QTest::newRow("iso-8859-3-unassigned") << TextEncoding::Iso8859_3 << QByteArray::fromHex("a5");
}

void DocumentFileTests::legacyEncodingErrorsPreserveFiles() {
    QFETCH(TextEncoding, encoding);
    QFETCH(QByteArray, invalid);
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString path = directory.filePath(QStringLiteral("invalid.txt"));
    QVERIFY(writeBytes(path, invalid));
    const DocumentFile file;
    const auto loaded = file.load(path, encoding);
    QVERIFY(!loaded.success);
    QCOMPARE(loaded.error.kind, notex::core::FileErrorKind::Decode);

    // Одиночный суррогат недопустим даже в GB18030, который охватывает все скалярные значения.
    const QString text = QStringLiteral("A") + QChar(0xd800);
    const auto saved = file.save(path, text, encoding, LineEnding::Lf);
    QVERIFY(!saved.success);
    QCOMPARE(saved.error.kind, notex::core::FileErrorKind::Encode);
    QCOMPARE(saved.error.characterPosition, 1);
    QCOMPARE(saved.error.encoding, std::optional(encoding));
    QCOMPARE(readBytes(path), invalid);
}

void DocumentFileTests::windows1258EncodesVietnameseToneMarks() {
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString path = directory.filePath(QStringLiteral("vietnamese.txt"));
    const QString text = QStringLiteral("Tiếng Việt");
    const DocumentFile file;
    QVERIFY(file.save(path, text, TextEncoding::Windows1258, LineEnding::Lf).success);
    QCOMPARE(readBytes(path), QByteArray::fromHex("5469eaec6e67205669eaf274"));
    const auto reloaded = file.load(path, TextEncoding::Windows1258);
    QVERIFY(reloaded.success);
    QCOMPARE(reloaded.document.text.normalized(QString::NormalizationForm_C), text);
}

void DocumentFileTests::utf16FormatsRoundTrip_data() {
    QTest::addColumn<TextEncoding>("encoding");
    QTest::addColumn<LineEnding>("ending");
    QTest::addColumn<QByteArray>("expected");
    // Независимые байтовые образцы: A, Ж, emoji, перевод строки, Б.
    QTest::newRow("le-crlf") << TextEncoding::Utf16LeBom << LineEnding::Crlf
                             << QByteArray::fromHex("fffe410016043dd800de0d000a001104");
    QTest::newRow("le-lf") << TextEncoding::Utf16LeBom << LineEnding::Lf
                           << QByteArray::fromHex("fffe410016043dd800de0a001104");
    QTest::newRow("le-cr") << TextEncoding::Utf16LeBom << LineEnding::Cr
                           << QByteArray::fromHex("fffe410016043dd800de0d001104");
    QTest::newRow("be-crlf") << TextEncoding::Utf16BeBom << LineEnding::Crlf
                             << QByteArray::fromHex("feff00410416d83dde00000d000a0411");
    QTest::newRow("be-lf") << TextEncoding::Utf16BeBom << LineEnding::Lf
                           << QByteArray::fromHex("feff00410416d83dde00000a0411");
    QTest::newRow("be-cr") << TextEncoding::Utf16BeBom << LineEnding::Cr
                           << QByteArray::fromHex("feff00410416d83dde00000d0411");
}

void DocumentFileTests::utf16FormatsRoundTrip() {
    QFETCH(TextEncoding, encoding);
    QFETCH(LineEnding, ending);
    QFETCH(QByteArray, expected);
    QTemporaryDir directory;
    const QString path = directory.filePath("utf16.txt");
    const QString text = QString::fromUtf8("AЖ😀\nБ");
    QVERIFY(DocumentFile().save(path, text, encoding, ending).success);
    QCOMPARE(readBytes(path), expected);
    const auto loaded = DocumentFile().load(path);
    QVERIFY(loaded.success);
    QCOMPARE(loaded.document.text, text);
    QCOMPARE(loaded.document.encoding, encoding);
    QCOMPARE(loaded.document.lineEnding, ending);
}

void DocumentFileTests::rejectsMalformedUtf16_data() {
    QTest::addColumn<QByteArray>("bytes");
    QTest::newRow("le-odd") << QByteArray::fromHex("fffe41");
    QTest::newRow("be-odd") << QByteArray::fromHex("feff00");
    QTest::newRow("le-high-surrogate") << QByteArray::fromHex("fffe00d8");
    QTest::newRow("be-low-surrogate") << QByteArray::fromHex("feffdc00");
}

void DocumentFileTests::rejectsMalformedUtf16() {
    QFETCH(QByteArray, bytes);
    QTemporaryDir directory;
    const QString path = directory.filePath("invalid.txt");
    QVERIFY(writeBytes(path, bytes));
    const auto result = DocumentFile().load(path);
    QVERIFY(!result.success);
    QCOMPARE(result.error.kind, notex::core::FileErrorKind::Decode);
    QCOMPARE(readBytes(path), bytes);
}

void DocumentFileTests::loadsAndSavesMacintoshCr() {
    QTemporaryDir directory;
    const QString path = directory.filePath("cr.txt");
    const QByteArray bytes("one\rtwo\rthree\r");
    QVERIFY(writeBytes(path, bytes));
    const auto result = DocumentFile().load(path);
    QVERIFY(result.success);
    QCOMPARE(result.document.lineEnding, LineEnding::Cr);
    QCOMPARE(result.document.text, QStringLiteral("one\ntwo\nthree\n"));
    QVERIFY(
        DocumentFile()
            .save(path, result.document.text, result.document.encoding, result.document.lineEnding)
            .success);
    QCOMPARE(readBytes(path), bytes);
}

void DocumentFileTests::fallbackEncodingDoesNotReplaceInvalidText() {
    QTemporaryDir directory;
    const QString path = directory.filePath("fallback.txt");
    const QByteArray bytes = QByteArray::fromHex("cff0e8e2e5f2");
    QVERIFY(writeBytes(path, bytes));
    const auto automatic = DocumentFile().load(path);
    const auto ansi = DocumentFile().load(path, notex::core::EncodingFallback::Windows1251);
    QVERIFY(automatic.success && ansi.success);
    QCOMPARE(ansi.document.text, QStringLiteral("Привет"));
    QCOMPARE(automatic.document.text, ansi.document.text);
    const auto strict = DocumentFile().load(path, notex::core::EncodingFallback::Utf8);
    QVERIFY(!strict.success);
    QCOMPARE(strict.error.kind, notex::core::FileErrorKind::Decode);
    QCOMPARE(readBytes(path), bytes);
    const QByteArray utf8 = QStringLiteral("Привет").toUtf8();
    QVERIFY(writeBytes(path, utf8));
    QCOMPARE(
        DocumentFile().load(path, notex::core::EncodingFallback::Windows1251).document.encoding,
        TextEncoding::Utf8);
}

void DocumentFileTests::utf16PreservesLeadingBomCharacterAndRejectsInvalidSave() {
    QTemporaryDir directory;
    const QString path = directory.filePath("unicode.txt");
    const QString original = QString(QChar(0xfeff)) + QStringLiteral("text");
    for (const auto encoding : {TextEncoding::Utf16LeBom, TextEncoding::Utf16BeBom}) {
        QVERIFY(DocumentFile().save(path, original, encoding, LineEnding::Lf).success);
        QCOMPARE(DocumentFile().load(path).document.text, original);
        const QByteArray before = readBytes(path);
        const QString invalid(QChar(0xd800));
        const auto result = DocumentFile().save(path, invalid, encoding, LineEnding::Lf);
        QVERIFY(!result.success);
        QCOMPARE(result.error.kind, notex::core::FileErrorKind::Encode);
        QCOMPARE(readBytes(path), before);
    }
}

void DocumentFileTests::newDocumentDefaults() {
    const DocumentState state;

    QVERIFY(!state.hasFilePath());
    QCOMPARE(state.encoding(), TextEncoding::Utf8);
    QCOMPARE(state.lineEnding(), LineEnding::Crlf);
}

void DocumentFileTests::loadsUtf8AndDetectsCrlf() {
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString path = directory.filePath(QStringLiteral("utf8.txt"));
    QVERIFY(writeBytes(path, QString::fromUtf8("Привет\r\nмир\r\n").toUtf8()));

    const auto result = DocumentFile().load(path);

    QVERIFY(result.success);
    QCOMPARE(result.document.text, QString::fromUtf8("Привет\nмир\n"));
    QCOMPARE(result.document.encoding, TextEncoding::Utf8);
    QCOMPARE(result.document.lineEnding, LineEnding::Crlf);
}

void DocumentFileTests::loadsUtf8BomAndDetectsLf() {
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString path = directory.filePath(QStringLiteral("bom.txt"));
    QByteArray bytes("\xEF\xBB\xBF", 3);
    bytes.append(QString::fromUtf8("Первая\nВторая\n").toUtf8());
    QVERIFY(writeBytes(path, bytes));

    const auto result = DocumentFile().load(path);

    QVERIFY(result.success);
    QCOMPARE(result.document.text, QString::fromUtf8("Первая\nВторая\n"));
    QCOMPARE(result.document.encoding, TextEncoding::Utf8Bom);
    QCOMPARE(result.document.lineEnding, LineEnding::Lf);
}

void DocumentFileTests::fallsBackToWindows1251() {
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString path = directory.filePath(QStringLiteral("cp1251.txt"));
    const QByteArray bytes("\xCF\xF0\xE8\xE2\xE5\xF2\r\n", 8);
    QVERIFY(writeBytes(path, bytes));

    const auto result = DocumentFile().load(path);

    QVERIFY(result.success);
    QCOMPARE(result.document.text, QString::fromUtf8("Привет\n"));
    QCOMPARE(result.document.encoding, TextEncoding::Windows1251);
    QCOMPARE(result.document.lineEnding, LineEnding::Crlf);
}

void DocumentFileTests::invalidUtf8BomFallsBackWithoutLosingBytes() {
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString path = directory.filePath(QStringLiteral("invalid-bom.txt"));
    const QByteArray bytes("\xEF\xBB\xBF\xFF\n", 5);
    QVERIFY(writeBytes(path, bytes));

    const auto loadResult = DocumentFile().load(path);
    QVERIFY(loadResult.success);
    QCOMPARE(loadResult.document.encoding, TextEncoding::Windows1251);

    const auto saveResult =
        DocumentFile().save(path, loadResult.document.text, loadResult.document.encoding,
                            loadResult.document.lineEnding);
    QVERIFY(saveResult.success);
    QCOMPARE(readBytes(path), bytes);
}

void DocumentFileTests::windows1251PreservesEveryByte() {
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString path = directory.filePath(QStringLiteral("all-bytes.txt"));
    QByteArray bytes;
    bytes.reserve(256);
    for (int value = 0; value <= 255; ++value) {
        bytes.append(static_cast<char>(value));
    }
    QVERIFY(writeBytes(path, bytes));

    const auto loadResult = DocumentFile().load(path);
    QVERIFY(loadResult.success);
    QCOMPARE(loadResult.document.encoding, TextEncoding::Windows1251);

    const auto saveResult =
        DocumentFile().save(path, loadResult.document.text, loadResult.document.encoding,
                            loadResult.document.lineEnding);
    QVERIFY(saveResult.success);
    QCOMPARE(readBytes(path), bytes);
}

void DocumentFileTests::detectsPredominantLineEnding() {
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString path = directory.filePath(QStringLiteral("mixed.txt"));
    QVERIFY(writeBytes(path, QByteArray("one\r\ntwo\nthree\n")));

    const auto result = DocumentFile().load(path);

    QVERIFY(result.success);
    QCOMPARE(result.document.text, QStringLiteral("one\ntwo\nthree\n"));
    QCOMPARE(result.document.lineEnding, LineEnding::Lf);
}

void DocumentFileTests::savesUtf8BomWithCrlf() {
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString path = directory.filePath(QStringLiteral("saved.txt"));

    const auto result = DocumentFile().save(path, QString::fromUtf8("Раз\nДва\n"),
                                            TextEncoding::Utf8Bom, LineEnding::Crlf);

    QVERIFY(result.success);
    QByteArray expected("\xEF\xBB\xBF", 3);
    expected.append(QString::fromUtf8("Раз\r\nДва\r\n").toUtf8());
    QCOMPARE(readBytes(path), expected);
}

void DocumentFileTests::savesAndLoadsWindows1251() {
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString path = directory.filePath(QStringLiteral("saved-cp1251.txt"));
    const QString text = QString::fromUtf8("Ёж — №1™\n");

    const auto saveResult =
        DocumentFile().save(path, text, TextEncoding::Windows1251, LineEnding::Lf);
    QVERIFY(saveResult.success);

    const auto loadResult = DocumentFile().load(path);
    QVERIFY(loadResult.success);
    QCOMPARE(loadResult.document.text, text);
    QCOMPARE(loadResult.document.encoding, TextEncoding::Windows1251);
    QCOMPARE(loadResult.document.lineEnding, LineEnding::Lf);
    const auto original = readBytes(path);
    QVERIFY(original.endsWith("\x99\n"));
    const auto outside = DocumentFile().save(path, QStringLiteral("\u2123"),
                                             TextEncoding::Windows1251, LineEnding::Lf);
    QVERIFY(!outside.success);
    QCOMPARE(outside.error.kind, notex::core::FileErrorKind::Encode);
    QCOMPARE(readBytes(path), original);
}

void DocumentFileTests::failedWindows1251EncodingDoesNotReplaceFile() {
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString path = directory.filePath(QStringLiteral("protected.txt"));
    const QByteArray original("original");
    QVERIFY(writeBytes(path, original));

    const auto result = DocumentFile().save(path, QString::fromUtf8("Текст 😀"),
                                            TextEncoding::Windows1251, LineEnding::Crlf);

    QVERIFY(!result.success);
    QCOMPARE(result.error.kind, notex::core::FileErrorKind::Encode);
    QCOMPARE(readBytes(path), original);
}

void DocumentFileTests::renamesFileWithoutReplacingExistingFile() {
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString sourcePath = directory.filePath(QStringLiteral("source.txt"));
    const QString renamedPath = directory.filePath(QStringLiteral("renamed.txt"));
    const QByteArray original("original");
    QVERIFY(writeBytes(sourcePath, original));

    const auto renameResult = DocumentFile().renameFile(sourcePath, renamedPath);

    QVERIFY(renameResult.success);
    QVERIFY(!QFile::exists(sourcePath));
    QCOMPARE(readBytes(renamedPath), original);

    const QString secondSourcePath = directory.filePath(QStringLiteral("second.txt"));
    const QByteArray secondOriginal("second");
    QVERIFY(writeBytes(secondSourcePath, secondOriginal));

    const auto conflictResult = DocumentFile().renameFile(secondSourcePath, renamedPath);

    QVERIFY(!conflictResult.success);
    QCOMPARE(conflictResult.error.kind, notex::core::FileErrorKind::Rename);
    QCOMPARE(readBytes(secondSourcePath), secondOriginal);
    QCOMPARE(readBytes(renamedPath), original);
}

void DocumentFileTests::normalizesEquivalentFilePaths() {
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString path = directory.filePath(QStringLiteral("document.txt"));
    QVERIFY(writeBytes(path, QByteArray("text")));
    const QString equivalentPath = directory.path() + QStringLiteral("/folder/../document.txt");

    QCOMPARE(notex::core::normalizedFileIdentity(path),
             notex::core::normalizedFileIdentity(equivalentPath));
}

QTEST_GUILESS_MAIN(DocumentFileTests)

#include "document_file_tests.moc"
