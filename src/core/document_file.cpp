#include "core/document_file.h"
#include "core/disk_text_p.h"
#include "core/legacy_encoding.h"

#include <QByteArrayView>
#include <QFile>
#include <QSaveFile>
#include <QStringDecoder>
#include <QStringEncoder>
#include <QtEndian>

#include <algorithm>
#include <array>
#include <cstring>
#include <optional>
#include <utility>

namespace notex::core {
namespace {

constexpr char kUtf8Bom[] = {'\xEF', '\xBB', '\xBF'};

constexpr std::array<ushort, 128> kWindows1251CodePoints = {
    0x0402, 0x0403, 0x201A, 0x0453, 0x201E, 0x2026, 0x2020, 0x2021, 0x20AC, 0x2030, 0x0409, 0x2039,
    0x040A, 0x040C, 0x040B, 0x040F, 0x0452, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2013, 0x2014,
    0x0098, 0x2122, 0x0459, 0x203A, 0x045A, 0x045C, 0x045B, 0x045F, 0x00A0, 0x040E, 0x045E, 0x0408,
    0x00A4, 0x0490, 0x00A6, 0x00A7, 0x0401, 0x00A9, 0x0404, 0x00AB, 0x00AC, 0x00AD, 0x00AE, 0x0407,
    0x00B0, 0x00B1, 0x0406, 0x0456, 0x0491, 0x00B5, 0x00B6, 0x00B7, 0x0451, 0x2116, 0x0454, 0x00BB,
    0x0458, 0x0405, 0x0455, 0x0457, 0x0410, 0x0411, 0x0412, 0x0413, 0x0414, 0x0415, 0x0416, 0x0417,
    0x0418, 0x0419, 0x041A, 0x041B, 0x041C, 0x041D, 0x041E, 0x041F, 0x0420, 0x0421, 0x0422, 0x0423,
    0x0424, 0x0425, 0x0426, 0x0427, 0x0428, 0x0429, 0x042A, 0x042B, 0x042C, 0x042D, 0x042E, 0x042F,
    0x0430, 0x0431, 0x0432, 0x0433, 0x0434, 0x0435, 0x0436, 0x0437, 0x0438, 0x0439, 0x043A, 0x043B,
    0x043C, 0x043D, 0x043E, 0x043F, 0x0440, 0x0441, 0x0442, 0x0443, 0x0444, 0x0445, 0x0446, 0x0447,
    0x0448, 0x0449, 0x044A, 0x044B, 0x044C, 0x044D, 0x044E, 0x044F,
};

void decodeWindows1251(QByteArrayView bytes, QChar* out) {
    for (const char value : bytes) {
        const auto byte = static_cast<unsigned char>(value);
        *out++ = byte < 0x80U ? QChar(byte) : QChar(kWindows1251CodePoints[byte - 0x80U]);
    }
}

bool encodeWindows1251(DiskText& input, QByteArray& bytes, qsizetype& invalidPosition) {
    // Ноль в таблице означает отсутствие символа. ASCII записываем напрямую.
    static constexpr auto reverse = [] {
        constexpr auto last =
            *std::max_element(kWindows1251CodePoints.begin(), kWindows1251CodePoints.end());
        std::array<unsigned char, last + 1> table{};
        for (std::size_t i = 0; i < kWindows1251CodePoints.size(); ++i)
            table[kWindows1251CodePoints[i]] = static_cast<unsigned char>(i + 0x80U);
        return table;
    }();
    bytes.reserve(input.sizeHint());
    while (input.hasNext()) {
        const auto part = input.next();
        const auto start = bytes.size();
        bytes.resizeForOverwrite(start + part.size());
        auto* out = bytes.data() + start;
        for (const QChar character : part) {
            const ushort point = character.unicode();
            if (point < 0x80U) {
                *out++ = static_cast<char>(point);
            } else if (point < reverse.size() && reverse[point]) {
                *out++ = static_cast<char>(reverse[point]);
            } else {
                invalidPosition = out - bytes.constData();
                return false;
            }
        }
    }
    return true;
}

constexpr qsizetype kDecodeChunk = 256 * 1024;

// Для больших файлов вход лежит в конце того же выделения, что и результат.
// Один байт даёт не более одного QChar. Пока осталось более двух порций,
// декодер не заденет вход. В конце выносим остаток во временный буфер.
bool decodeBytes(QByteArrayView bytes, TextEncoding encoding, QString& text) {
    const bool sharedBuffer = !text.isNull();
    QStringDecoder decoder(QStringDecoder::Utf8, QStringConverter::Flag::Stateless |
                                                     QStringConverter::Flag::ConvertInitialBom);
    if (!sharedBuffer)
        text = QString(decoder.requiredSpace(bytes.size()), Qt::Uninitialized);
    auto* out = text.data();
    QByteArray tail;
    while (!bytes.empty()) {
        auto n = bytes.size();
        if (n > 2 * kDecodeChunk) {
            n = kDecodeChunk;
            if (encoding != TextEncoding::Windows1251) {
                // На входе уже проверенный UTF-8. Не делим символ между порциями.
                while ((static_cast<unsigned char>(bytes[n]) & 0xc0) == 0x80)
                    --n;
            }
        } else if (sharedBuffer) {
            tail = QByteArray(bytes.data(), bytes.size());
            bytes = tail;
        }
        const auto part = bytes.first(n);
        bytes = bytes.sliced(n);
        if (encoding == TextEncoding::Windows1251) {
            decodeWindows1251(part, out);
            out += n;
        } else {
            out = decoder.appendToBuffer(out, part);
            if (decoder.hasError())
                return false;
        }
    }
    text.truncate(out - text.constData());
    return true;
}

LineEnding normalizeForEditor(QString& text) {
    qsizetype crlfCount = 0;
    qsizetype lfCount = 0;
    qsizetype crCount = 0;
    // Убираем CR из пар на месте. Одиночный CR зависит от формата всего файла.
    const auto firstCr = text.indexOf(u'\r');
    if (firstCr < 0)
        return text.contains(u'\n') ? LineEnding::Lf : LineEnding::Crlf;
    auto* const data = text.data();
    lfCount = QStringView(text).first(firstCr).count(u'\n');
    auto* out = data + firstCr;
    const auto* const end = data + text.size();
    for (auto* it = out; it != end; ++it) {
        if (*it == u'\r') {
            if (it + 1 != end && it[1] == u'\n') {
                ++crlfCount;
                ++it;
            } else {
                ++crCount;
            }
        } else if (*it == u'\n') {
            ++lfCount;
        }
        *out++ = *it;
    }
    text.truncate(out - data);
    if (crCount > crlfCount && crCount > lfCount) {
        text.replace(u'\r', u'\n');
        return LineEnding::Cr;
    }
    return lfCount > crlfCount ? LineEnding::Lf : LineEnding::Crlf;
}

LoadResult loadFailure(const FileErrorKind kind, const QString& path, const QString& detail) {
    LoadResult result;
    result.error = {kind, path, detail, -1};
    return result;
}

SaveResult saveFailure(const FileErrorKind kind, const QString& path, const QString& detail,
                       const qsizetype characterPosition = -1,
                       const std::optional<TextEncoding> encoding = std::nullopt) {
    SaveResult result;
    result.error = {kind, path, detail, characterPosition, encoding};
    return result;
}

RenameResult renameFailure(const QString& path, const QString& detail) {
    RenameResult result;
    result.error = {FileErrorKind::Rename, path, detail, -1};
    return result;
}

LoadResult loadDocument(const QString& filePath, const EncodingFallback fallback,
                        const std::optional<TextEncoding> requestedEncoding) {
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly)) {
        return loadFailure(FileErrorKind::Open, filePath, file.errorString());
    }

    const auto size = file.isSequential() ? 0 : file.size();
    // Маленькие и последовательные файлы читаем одним вызовом. Для
    // остальных достаточно взглянуть на BOM, чтобы выбрать размер буфера.
    const bool buffered = size <= 2 * kDecodeChunk;
    QByteArray storage = buffered ? file.readAll() : file.peek(3);
    if (file.error() != QFileDevice::NoError ||
        (size > 0 && storage.size() != (buffered ? size : 3)))
        return loadFailure(FileErrorKind::Read, filePath, file.errorString());
    const QByteArrayView header(storage);
    const bool le = header.startsWith(QByteArrayView("\xff\xfe", 2));
    const bool be = header.startsWith(QByteArrayView("\xfe\xff", 2));
    const bool bom = header.startsWith(QByteArrayView(kUtf8Bom, 3));
    TextEncoding encoding = requestedEncoding.value_or(le    ? TextEncoding::Utf16LeBom
                                                       : be  ? TextEncoding::Utf16BeBom
                                                       : bom ? TextEncoding::Utf8Bom
                                                             : TextEncoding::Utf8);
    const bool utf16 = encoding == TextEncoding::Utf16LeBom || encoding == TextEncoding::Utf16BeBom;
    const bool utf8 = encoding == TextEncoding::Utf8 || encoding == TextEncoding::Utf8Bom;
    QString decodedText;
    QByteArrayView bytes;
    if (buffered) {
        bytes = storage;
    } else if (size < QString::maxSize() - 1 && (utf8 || encoding == TextEncoding::Windows1251)) {
        // Один резерв под результат и исходные байты, включая возможный
        // откат всего файла (вместе с BOM) к Windows-1251 без повторного чтения.
        decodedText = QString(qsizetype(size) + 1, Qt::Uninitialized);
        auto* raw = reinterpret_cast<char*>(decodedText.data() + decodedText.size()) - size;
        if (file.read(raw, size) != size)
            return loadFailure(FileErrorKind::Read, filePath, file.errorString());
        bytes = QByteArrayView(raw, size);
    } else if (utf16 && size % 2 == 0 && size / 2 < QString::maxSize()) {
        decodedText = QString(qsizetype(size / 2 - 1), Qt::Uninitialized);
        if (file.skip(2) != 2 ||
            file.read(reinterpret_cast<char*>(decodedText.data()), size - 2) != size - 2)
            return loadFailure(FileErrorKind::Read, filePath, file.errorString());
    } else {
        storage = file.read(size);
        if (storage.size() != size)
            return loadFailure(FileErrorKind::Read, filePath, file.errorString());
        bytes = storage;
    }
    if (file.error() != QFileDevice::NoError)
        return loadFailure(FileErrorKind::Read, filePath, file.errorString());

    if (utf16) {
        const bool little = encoding == TextEncoding::Utf16LeBom;
        if (!(little ? le : be) || bytes.size() % 2 != 0)
            return loadFailure(FileErrorKind::Decode, filePath, QStringLiteral("UTF-16"));
        if (!bytes.empty()) {
            decodedText = QString(bytes.size() / 2 - 1, Qt::Uninitialized);
            std::memcpy(decodedText.data(), bytes.data() + 2, size_t(bytes.size() - 2));
        }
        auto* data = decodedText.data();
        if (little)
            qFromLittleEndian<quint16>(data, decodedText.size(), data);
        else
            qFromBigEndian<quint16>(data, decodedText.size(), data);
        if (!decodedText.isValidUtf16())
            return loadFailure(FileErrorKind::Decode, filePath, QStringLiteral("UTF-16"));
    } else if (utf8 || encoding == TextEncoding::Windows1251) {
        if (utf8) {
            const auto payload = bom ? bytes.sliced(3) : bytes;
            if (payload.isValidUtf8()) {
                bytes = payload;
            } else if (requestedEncoding || fallback == EncodingFallback::Utf8) {
                return loadFailure(FileErrorKind::Decode, filePath, QStringLiteral("UTF-8"));
            } else {
                encoding = TextEncoding::Windows1251;
            }
        }
        if (!decodeBytes(bytes, encoding, decodedText))
            return loadFailure(FileErrorKind::Decode, filePath, QStringLiteral("UTF-8"));
    } else if (!decodeLegacy(bytes, encoding, decodedText)) {
        return loadFailure(FileErrorKind::Decode, filePath, legacyEncodingName(encoding));
    }

    LoadResult result;
    result.success = true;
    const LineEnding lineEnding = normalizeForEditor(decodedText);
    result.document.text = std::move(decodedText);
    result.document.filePath = filePath;
    result.document.encoding = encoding;
    result.document.lineEnding = lineEnding;
    return result;
}

} // namespace

LoadResult DocumentFile::load(const QString& filePath, const EncodingFallback fallback) const {
    return loadDocument(filePath, fallback, std::nullopt);
}

LoadResult DocumentFile::load(const QString& filePath, const TextEncoding encoding) const {
    return loadDocument(filePath, EncodingFallback::Automatic, encoding);
}

namespace {
SaveResult saveDocument(const QString& filePath, DiskText& input, const TextEncoding encoding,
                        bool validatedUtf16) {
    const bool utf8 = encoding == TextEncoding::Utf8 || encoding == TextEncoding::Utf8Bom;
    const bool utf16 = encoding == TextEncoding::Utf16LeBom || encoding == TextEncoding::Utf16BeBom;
    // Проверяем представимость до открытия файла, сохраняя порядок ошибок.
    QByteArray initialBytes;
    if (!utf8 && !utf16) {
        qsizetype invalidPosition = -1;
        const bool ok = encoding == TextEncoding::Windows1251
                            ? encodeWindows1251(input, initialBytes, invalidPosition)
                            : encodeLegacy(input, encoding, initialBytes, invalidPosition);
        if (!ok)
            return saveFailure(FileErrorKind::Encode, filePath, {}, invalidPosition, encoding);
    } else if (utf16) {
        initialBytes = QByteArray::fromHex(encoding == TextEncoding::Utf16LeBom ? "fffe" : "feff");
    } else if (encoding == TextEncoding::Utf8Bom) {
        initialBytes = QByteArray(kUtf8Bom, 3);
    }

    QSaveFile file(filePath);
    if (!file.open(QIODevice::WriteOnly))
        return saveFailure(FileErrorKind::Open, filePath, file.errorString());
    if (file.write(initialBytes) != initialBytes.size())
        return saveFailure(FileErrorKind::Write, filePath, file.errorString());

    if (utf8 || utf16) {
        QStringEncoder encoder(QStringEncoder::Utf8, QStringConverter::Flag::Stateless);
#if Q_BYTE_ORDER == Q_LITTLE_ENDIAN
        const bool swap = encoding == TextEncoding::Utf16BeBom;
#else
        const bool swap = encoding == TextEncoding::Utf16LeBom;
#endif
        QByteArray buffer;
        while (input.hasNext()) {
            const auto part = input.next();
            QByteArrayView bytes;
            if (utf8) {
                buffer.resizeForOverwrite(encoder.requiredSpace(part.size()));
                char* const data = buffer.data();
                const auto size = encoder.appendToBuffer(data, part) - data;
                if (encoder.hasError())
                    return saveFailure(FileErrorKind::Encode, filePath, QStringLiteral("UTF-8"));
                bytes = QByteArrayView(data, size);
            } else {
                if (!validatedUtf16 && !part.isValidUtf16())
                    return saveFailure(FileErrorKind::Encode, filePath, QStringLiteral("UTF-16"));
                const auto size = part.size() * qsizetype(sizeof(QChar));
                if (swap) {
                    buffer.resizeForOverwrite(size);
                    qbswap<sizeof(QChar)>(part.data(), part.size(), buffer.data());
                    bytes = buffer;
                } else {
                    bytes = QByteArrayView(reinterpret_cast<const char*>(part.data()), size);
                }
            }
            if (file.write(bytes.data(), bytes.size()) != bytes.size())
                return saveFailure(FileErrorKind::Write, filePath, file.errorString());
        }
    }
    if (!input.complete())
        return saveFailure(FileErrorKind::Write, filePath, {});
    if (!file.commit()) {
        return saveFailure(FileErrorKind::Commit, filePath, file.errorString());
    }

    SaveResult result;
    result.success = true;
    return result;
}

} // namespace

SaveResult DocumentFile::save(const QString& filePath, const QString& text,
                              const TextEncoding encoding, const LineEnding lineEnding) const {
    const bool utf16 = encoding == TextEncoding::Utf16LeBom || encoding == TextEncoding::Utf16BeBom;
    if (utf16 && !text.isValidUtf16())
        return saveFailure(FileErrorKind::Encode, filePath, QStringLiteral("UTF-16"));

    DiskText input(text, lineEnding);
    return saveDocument(filePath, input, encoding, utf16);
}

SaveResult DocumentFile::saveBlocks(const QString& filePath, qsizetype length,
                                    const std::function<QString()>& next, TextEncoding encoding,
                                    LineEnding lineEnding) const {
    DiskText input(length, next, lineEnding);
    return saveDocument(filePath, input, encoding, false);
}

RenameResult DocumentFile::renameFile(const QString& sourcePath, const QString& targetPath) const {
    QFile file(sourcePath);
    if (!file.rename(targetPath)) {
        return renameFailure(sourcePath, file.errorString());
    }

    RenameResult result;
    result.success = true;
    return result;
}

} // namespace notex::core
