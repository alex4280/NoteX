#pragma once

namespace notex::core {

// Поддерживаемые форматы текста на диске.
enum class TextEncoding {
    Utf8,
    Utf8Bom,
    Windows1251,
    Utf16LeBom,
    Utf16BeBom,
    Windows1252,
    Iso8859_1,
    Iso8859_3,
    Iso8859_15,
    Macintosh,
    Ibm437,
    Windows1256,
    Iso8859_6,
    Windows1257,
    Iso8859_4,
    Windows1250,
    MacCentralEurope,
    Iso8859_2,
    Ibm852,
    MacCyrillic,
    Cp866,
    Ibm855,
    Iso8859_5,
    Koi8R,
    Koi8U,
    Iso8859_13,
    Windows1253,
    Iso8859_7,
    Windows1255,
    Iso8859_8,
    ShiftJis,
    EucJp,
    Iso2022Jp,
    EucKr,
    KsC5601,
    Iso2022Kr,
    Ibm865,
    Gb2312,
    Gb18030,
    Windows874,
    Windows1254,
    Iso8859_9,
    Big5,
    Windows1258,
    Ibm850,
};

// Выбор при неудачном распознавании UTF-8; Automatic сохраняет прежний Windows-1251.
enum class EncodingFallback { Automatic, Utf8, Windows1251 };

enum class LineEnding {
    Crlf,
    Lf,
    Cr,
};

} // namespace notex::core
