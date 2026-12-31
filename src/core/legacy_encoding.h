#pragma once

#include "core/document_types.h"

#include <QByteArrayView>
#include <QString>

#include <array>
#include <optional>

namespace notex::core {

class DiskText;

struct EncodingInfo final {
    TextEncoding encoding;
    const char* name;
};

[[nodiscard]] const std::array<EncodingInfo, 41>& legacyEncodings();
[[nodiscard]] QString legacyEncodingName(TextEncoding encoding);
[[nodiscard]] bool decodeLegacy(QByteArrayView bytes, TextEncoding encoding, QString& text);
[[nodiscard]] bool encodeLegacy(DiskText& input, TextEncoding encoding, QByteArray& bytes,
                                qsizetype& invalidPosition);
[[nodiscard]] bool encodeLegacy(const QString& text, TextEncoding encoding, QByteArray& bytes,
                                qsizetype& invalidPosition,
                                std::optional<LineEnding> ending = std::nullopt);

} // namespace notex::core
