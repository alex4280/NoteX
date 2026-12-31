#pragma once

#include "core/document_types.h"

#include <QString>

namespace notex::core {

// Хранит метаданные текущего документа. Сам редактируемый текст принадлежит
// QTextDocument, чтобы не копировать весь файл при каждом нажатии клавиши.
class DocumentState final {
  public:
    DocumentState() = default;

    void reset() noexcept;

    [[nodiscard]] const QString& filePath() const noexcept;
    [[nodiscard]] bool hasFilePath() const noexcept;
    [[nodiscard]] TextEncoding encoding() const noexcept;
    [[nodiscard]] LineEnding lineEnding() const noexcept;

    void setFilePath(QString filePath);
    void setEncoding(TextEncoding encoding) noexcept;
    void setLineEnding(LineEnding lineEnding) noexcept;

  private:
    QString filePath_;
    TextEncoding encoding_ = TextEncoding::Utf8;
    LineEnding lineEnding_ = LineEnding::Crlf;
};

} // namespace notex::core
