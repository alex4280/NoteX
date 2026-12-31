#include "core/legacy_encoding.h"
#include "core/disk_text_p.h"

#include <QResource>
#include <QtEndian>

namespace notex::core {
namespace {

constexpr std::array<EncodingInfo, 41> kEncodings{{
    {TextEncoding::Windows1252, "Windows-1252"},
    {TextEncoding::Iso8859_1, "ISO-8859-1"},
    {TextEncoding::Iso8859_3, "ISO-8859-3"},
    {TextEncoding::Iso8859_15, "ISO-8859-15"},
    {TextEncoding::Macintosh, "Macintosh"},
    {TextEncoding::Ibm437, "IBM437"},
    {TextEncoding::Windows1256, "Windows-1256"},
    {TextEncoding::Iso8859_6, "ISO-8859-6"},
    {TextEncoding::Windows1257, "Windows-1257"},
    {TextEncoding::Iso8859_4, "ISO-8859-4"},
    {TextEncoding::Windows1250, "Windows-1250"},
    {TextEncoding::MacCentralEurope, "x-mac-ce"},
    {TextEncoding::Iso8859_2, "ISO-8859-2"},
    {TextEncoding::Ibm852, "IBM852"},
    {TextEncoding::Windows1251, "Windows-1251"},
    {TextEncoding::MacCyrillic, "x-mac-cyrillic"},
    {TextEncoding::Cp866, "CP866"},
    {TextEncoding::Ibm855, "IBM855"},
    {TextEncoding::Iso8859_5, "ISO-8859-5"},
    {TextEncoding::Koi8R, "KOI8-R"},
    {TextEncoding::Koi8U, "KOI8-U"},
    {TextEncoding::Iso8859_13, "ISO-8859-13"},
    {TextEncoding::Windows1253, "Windows-1253"},
    {TextEncoding::Iso8859_7, "ISO-8859-7"},
    {TextEncoding::Windows1255, "Windows-1255"},
    {TextEncoding::Iso8859_8, "ISO-8859-8"},
    {TextEncoding::ShiftJis, "Shift_JIS"},
    {TextEncoding::EucJp, "EUC-JP"},
    {TextEncoding::Iso2022Jp, "ISO-2022-JP"},
    {TextEncoding::EucKr, "EUC-KR"},
    {TextEncoding::KsC5601, "ks_c_5601-1987"},
    {TextEncoding::Iso2022Kr, "ISO-2022-KR"},
    {TextEncoding::Ibm865, "IBM865"},
    {TextEncoding::Gb2312, "GB2312"},
    {TextEncoding::Gb18030, "GB18030"},
    {TextEncoding::Windows874, "Windows-874"},
    {TextEncoding::Windows1254, "Windows-1254"},
    {TextEncoding::Iso8859_9, "ISO-8859-9"},
    {TextEncoding::Big5, "Big5"},
    {TextEncoding::Windows1258, "Windows-1258"},
    {TextEncoding::Ibm850, "IBM850"},
}};

constexpr quint32 kMissing = 0xffffffffU;
constexpr char kEscape = '\x1b';
constexpr char kShiftIn = '\x0f';
constexpr char kShiftOut = '\x0e';
constexpr QByteArrayView kKoreanDesignation("\x1b$)C");

quint32 readNumber(const char* data) { return qFromBigEndian<quint32>(data); }

const char* encodingName(const TextEncoding encoding) {
    for (const auto& entry : kEncodings) {
        if (entry.encoding == encoding) {
            return entry.name;
        }
    }
    return "";
}

QByteArray loadTable(const TextEncoding encoding) {
    static const QResource resource(QStringLiteral(":/core/legacy_encoding_tables.bin"));
    if (!resource.isValid()) {
        return {};
    }
    const auto* data = reinterpret_cast<const char*>(resource.data());
    const quint32 count = readNumber(data);
    constexpr int entrySize = 32;
    constexpr int nameSize = 24;
    const char* payload = data + 4 + count * entrySize;
    const QByteArrayView name(encodingName(encoding));
    for (const char* entry = data + 4; entry < payload; entry += entrySize) {
        if (QByteArrayView(entry) == name) {
            const quint32 offset = readNumber(entry + nameSize);
            const quint32 size = readNumber(entry + nameSize + 4);
            return qUncompress(reinterpret_cast<const uchar*>(payload + offset), size);
        }
    }
    return {};
}

// Данные ресурса отсортированы по ключу. Диапазоны GB18030 имеют дополнительное поле длины.
struct Mapping final {
    const char* data = nullptr;
    qsizetype count = 0;
    int width = 0;

    quint32 find(const quint32 key) const {
        qsizetype first = 0;
        qsizetype last = count;
        while (first < last) {
            const qsizetype middle = first + (last - first) / 2;
            if (readNumber(data + middle * width) <= key) {
                first = middle + 1;
            } else {
                last = middle;
            }
        }
        if (first == 0) {
            return kMissing;
        }
        const char* row = data + (first - 1) * width;
        const quint32 delta = key - readNumber(row);
        const quint32 length = width == 12 ? readNumber(row + 8) : 1;
        return delta < length ? readNumber(row + 4) + delta : kMissing;
    }
};

Mapping readMapping(const char*& next, const int width) {
    const auto count = static_cast<qsizetype>(readNumber(next));
    const Mapping result{next + 4, count, width};
    next += 4 + count * width;
    return result;
}

struct Codec final {
    explicit Codec(const TextEncoding encoding)
        : storage(loadTable(encoding == TextEncoding::Iso2022Jp   ? TextEncoding::EucJp
                            : encoding == TextEncoding::Iso2022Kr ? TextEncoding::EucKr
                                                                  : encoding)) {
        if (!storage.isEmpty()) {
            const char* next = storage.constData();
            decode = readMapping(next, 8);
            encode = readMapping(next, 8);
            decodeRanges = readMapping(next, 12);
            encodeRanges = readMapping(next, 12);
        }
    }

    QByteArray storage;
    Mapping decode;
    Mapping encode;
    Mapping decodeRanges;
    Mapping encodeRanges;
};

quint32 byteAt(const QByteArrayView bytes, const qsizetype index) {
    return static_cast<unsigned char>(bytes.at(index));
}

quint32 gb18030Index(const QByteArrayView bytes) {
    const quint32 a = byteAt(bytes, 0) - 0x81U;
    const quint32 b = byteAt(bytes, 1) - 0x30U;
    const quint32 c = byteAt(bytes, 2) - 0x81U;
    const quint32 d = byteAt(bytes, 3) - 0x30U;
    return a < 126 && b < 10 && c < 126 && d < 10 ? ((a * 10 + b) * 126 + c) * 10 + d : kMissing;
}

void appendGb18030(QByteArray& bytes, const quint32 index) {
    bytes.append(static_cast<char>(index / 12600 + 0x81U));
    bytes.append(static_cast<char>(index / 1260 % 10 + 0x30U));
    bytes.append(static_cast<char>(index / 10 % 126 + 0x81U));
    bytes.append(static_cast<char>(index % 10 + 0x30U));
}

void appendBytes(QByteArray& bytes, const quint32 code) {
    if (code > 0xffff) {
        bytes.append(static_cast<char>(code >> 16));
    }
    if (code > 0xff) {
        bytes.append(static_cast<char>(code >> 8));
    }
    bytes.append(static_cast<char>(code));
}

void appendCodePoint(QString& text, const quint32 point) {
    if (point <= 0xffff) {
        text.append(QChar(static_cast<char16_t>(point)));
    } else {
        text.append(QChar(QChar::highSurrogate(point)));
        text.append(QChar(QChar::lowSurrogate(point)));
    }
}

quint32 nextCodePoint(QStringView text, qsizetype& index) {
    const QChar first = text.at(index);
    if (first.isHighSurrogate() && index + 1 < text.size() && text.at(index + 1).isLowSurrogate()) {
        ++index;
        return QChar::surrogateToUcs4(first, text.at(index));
    }
    return first.unicode();
}

bool appendWindows1258(const Mapping& mapping, const QChar character, QByteArray& bytes) {
    const QString decomposed = QString(character).normalized(QString::NormalizationForm_D);
    for (qsizetype index = 1; index < decomposed.size(); ++index) {
        const quint32 tone = mapping.find(decomposed.at(index).unicode());
        if (tone == kMissing || decomposed.at(index).combiningClass() == 0) {
            continue;
        }
        QString base = decomposed;
        base.remove(index, 1);
        base = base.normalized(QString::NormalizationForm_C);
        if (base.size() == 1) {
            const quint32 point = base.at(0).unicode();
            const quint32 code = point < 0x80 ? point : mapping.find(point);
            if (code != kMissing) {
                appendBytes(bytes, code);
                appendBytes(bytes, tone);
                return true;
            }
        }
    }
    return false;
}

bool decodeStateless(const Codec& codec, const QByteArrayView bytes, const TextEncoding encoding,
                     QString& text) {
    for (qsizetype index = 0; index < bytes.size(); ++index) {
        quint32 code = byteAt(bytes, index);
        if (code < 0x80) {
            appendCodePoint(text, code);
            continue;
        }
        quint32 point = codec.decode.find(code);
        if (point == kMissing && index + 1 < bytes.size()) {
            code = (code << 8) | byteAt(bytes, ++index);
            point = codec.decode.find(code);
        }
        if (point == kMissing && encoding == TextEncoding::EucJp && code >> 8 == 0x8f &&
            index + 1 < bytes.size()) {
            point = codec.decode.find((code << 8) | byteAt(bytes, ++index));
        }
        if (point == kMissing && encoding == TextEncoding::Gb18030 && index >= 1 &&
            index + 2 < bytes.size()) {
            point = codec.decodeRanges.find(gb18030Index(bytes.sliced(index - 1, 4)));
            index += 2;
        }
        if (point == kMissing) {
            return false;
        }
        appendCodePoint(text, point);
    }
    return true;
}

enum class IsoMode { Ascii, Roman, DoubleByte };

bool decodeIso2022(const Codec& codec, QByteArrayView bytes, const bool korean, QString& text) {
    IsoMode mode = IsoMode::Ascii;
    bool designated = false;
    while (!bytes.empty()) {
        const quint32 first = byteAt(bytes, 0);
        if (first == static_cast<quint32>(kEscape)) {
            if (korean && bytes.startsWith(kKoreanDesignation)) {
                designated = true;
                bytes = bytes.sliced(4);
                continue;
            }
            if (korean || bytes.size() < 3) {
                return false;
            }
            const QByteArrayView escape = bytes.sliced(1, 2);
            if (escape == "(B") {
                mode = IsoMode::Ascii;
            } else if (escape == "(J") {
                mode = IsoMode::Roman;
            } else if (escape == "$B" || escape == "$@") {
                mode = IsoMode::DoubleByte;
            } else {
                return false;
            }
            bytes = bytes.sliced(3);
            continue;
        }
        bytes = bytes.sliced(1);
        if (!korean &&
            (first == static_cast<quint32>(kShiftIn) || first == static_cast<quint32>(kShiftOut))) {
            return false;
        }
        if (korean && first == static_cast<quint32>(kShiftIn)) {
            mode = IsoMode::Ascii;
        } else if (korean && first == static_cast<quint32>(kShiftOut)) {
            if (!designated) {
                return false;
            }
            mode = IsoMode::DoubleByte;
        } else if (first >= 0x80) {
            return false;
        } else if (mode == IsoMode::DoubleByte && first >= 0x21) {
            if (bytes.empty() || first > 0x7e || byteAt(bytes, 0) < 0x21 ||
                byteAt(bytes, 0) > 0x7e) {
                return false;
            }
            const quint32 point = codec.decode.find((first << 8) | byteAt(bytes, 0) | 0x8080U);
            if (point == kMissing) {
                return false;
            }
            appendCodePoint(text, point);
            bytes = bytes.sliced(1);
        } else if (mode == IsoMode::Roman && (first == 0x5c || first == 0x7e)) {
            appendCodePoint(text, first == 0x5c ? 0x00a5 : 0x203e);
        } else {
            appendCodePoint(text, first);
        }
    }
    return true;
}

void appendIsoShift(QByteArray& bytes, const IsoMode next, const bool korean, IsoMode& mode,
                    bool& designated) {
    if (next == mode) {
        return;
    }
    if (korean) {
        if (next == IsoMode::DoubleByte && !designated) {
            // RFC 1557: объявление набора перед первым корейским фрагментом, в начале строки.
            bytes.prepend(kKoreanDesignation);
            designated = true;
        }
        bytes.append(next == IsoMode::DoubleByte ? kShiftOut : kShiftIn);
    } else {
        bytes.append(kEscape);
        switch (next) {
        case IsoMode::Ascii:
            bytes.append("(B");
            break;
        case IsoMode::Roman:
            bytes.append("(J");
            break;
        case IsoMode::DoubleByte:
            bytes.append("$B");
            break;
        }
    }
    mode = next;
}

bool encodeIso2022(const Codec& codec, QStringView text, const bool korean, QByteArray& bytes,
                   qsizetype& invalidPosition, IsoMode& mode, bool& designated) {
    for (qsizetype index = 0; index < text.size(); ++index) {
        const quint32 point = text.at(index).unicode();
        if (point == static_cast<quint32>(kEscape) || point == static_cast<quint32>(kShiftIn) ||
            point == static_cast<quint32>(kShiftOut)) {
            invalidPosition = index;
            return false;
        }
        IsoMode next = IsoMode::Ascii;
        quint32 code = point;
        if (!korean && (point == 0x00a5 || point == 0x203e)) {
            next = IsoMode::Roman;
            code = point == 0x00a5 ? 0x5c : 0x7e;
        } else if (point >= 0x80) {
            code = codec.encode.find(point);
            if (code < 0xa1a1 || code > 0xfefe) {
                invalidPosition = index;
                return false;
            }
            next = IsoMode::DoubleByte;
            code &= 0x7f7fU;
        }
        appendIsoShift(bytes, next, korean, mode, designated);
        appendBytes(bytes, code);
    }
    return true;
}

bool encodeStateless(const Codec& codec, QStringView text, TextEncoding encoding, QByteArray& bytes,
                     qsizetype& invalidPosition) {
    for (qsizetype index = 0; index < text.size(); ++index) {
        const qsizetype position = index;
        const quint32 point = nextCodePoint(text, index);
        const quint32 code = point < 0x80 ? point : codec.encode.find(point);
        if (code != kMissing) {
            appendBytes(bytes, code);
            continue;
        }
        if (encoding == TextEncoding::Windows1258 &&
            appendWindows1258(codec.encode, text.at(position), bytes)) {
            continue;
        }
        const quint32 gbIndex = codec.encodeRanges.find(point);
        if (gbIndex == kMissing) {
            invalidPosition = position;
            return false;
        }
        appendGb18030(bytes, gbIndex);
    }
    return true;
}

} // namespace

const std::array<EncodingInfo, 41>& legacyEncodings() { return kEncodings; }

QString legacyEncodingName(const TextEncoding encoding) {
    return QString::fromLatin1(encodingName(encoding));
}

bool decodeLegacy(const QByteArrayView bytes, const TextEncoding encoding, QString& text) {
    const Codec codec(encoding);
    if (codec.storage.isEmpty()) {
        return false;
    }
    text.clear();
    text.reserve(bytes.size());
    if (encoding == TextEncoding::Iso2022Jp || encoding == TextEncoding::Iso2022Kr) {
        return decodeIso2022(codec, bytes, encoding == TextEncoding::Iso2022Kr, text);
    }
    return decodeStateless(codec, bytes, encoding, text);
}

bool encodeLegacy(const QString& text, const TextEncoding encoding, QByteArray& bytes,
                  qsizetype& invalidPosition, std::optional<LineEnding> ending) {
    DiskText input(text, ending);
    return encodeLegacy(input, encoding, bytes, invalidPosition);
}

bool encodeLegacy(DiskText& input, const TextEncoding encoding, QByteArray& bytes,
                  qsizetype& invalidPosition) {
    const Codec codec(encoding);
    if (codec.storage.isEmpty())
        return false;
    bytes.clear();
    bytes.reserve(input.sizeHint());
    const bool korean = encoding == TextEncoding::Iso2022Kr;
    const bool iso = korean || encoding == TextEncoding::Iso2022Jp;
    IsoMode mode = IsoMode::Ascii;
    bool designated = false;
    qsizetype offset = 0;
    while (input.hasNext()) {
        const auto part = input.next();
        const bool ok =
            iso ? encodeIso2022(codec, part, korean, bytes, invalidPosition, mode, designated)
                : encodeStateless(codec, part, encoding, bytes, invalidPosition);
        if (!ok) {
            invalidPosition += offset;
            return false;
        }
        offset += part.size();
    }
    if (iso)
        appendIsoShift(bytes, IsoMode::Ascii, korean, mode, designated);
    return true;
}

} // namespace notex::core
