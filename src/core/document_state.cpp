#include "core/document_state.h"

#include <utility>

namespace notex::core {

void DocumentState::reset() noexcept {
    filePath_.clear();
    encoding_ = TextEncoding::Utf8;
    lineEnding_ = LineEnding::Crlf;
}

const QString& DocumentState::filePath() const noexcept { return filePath_; }

bool DocumentState::hasFilePath() const noexcept { return !filePath_.isEmpty(); }

TextEncoding DocumentState::encoding() const noexcept { return encoding_; }

LineEnding DocumentState::lineEnding() const noexcept { return lineEnding_; }

void DocumentState::setFilePath(QString filePath) { filePath_ = std::move(filePath); }

void DocumentState::setEncoding(const TextEncoding encoding) noexcept { encoding_ = encoding; }

void DocumentState::setLineEnding(const LineEnding lineEnding) noexcept {
    lineEnding_ = lineEnding;
}

} // namespace notex::core
