#pragma once

#include "core/document_types.h"

#include <QString>
#include <QStringView>
#include <algorithm>
#include <functional>
#include <optional>

namespace notex::core {

// Порции для независимого преобразования окончаний строк и кодирования.
// Ни CRLF, ни пара UTF-16 не должны попадать в две разные порции.
class DiskText final {
  public:
    DiskText(QStringView text, std::optional<LineEnding> ending)
        : remaining_(text), ending_(ending) {}

    DiskText(qsizetype length, const std::function<QString()>& next, LineEnding ending)
        : ending_(ending), read_(&next), length_(length) {}

    // Резерв для однобайтовых кодировок. У источника порций число LF заранее неизвестно.
    qsizetype sizeHint() const {
        if (read_)
            return length_;
        return remaining_.size() + (ending_ == LineEnding::Crlf ? remaining_.count(u'\n') : 0);
    }

    bool hasNext() {
        if (remaining_.isEmpty() && read_) {
            source_ = (*read_)();
            remaining_ = source_;
            length_ -= source_.size();
        }
        return !remaining_.isEmpty();
    }

    bool complete() const { return length_ == 0; }

    // Представление действительно до следующей порции. Прямое кодирование
    // исходных данных, если преобразовывать разделители не требуется.
    QStringView next() {
        constexpr qsizetype chunkSize = 256 * 1024;
        auto size = qMin(remaining_.size(), chunkSize);
        if (size < remaining_.size() &&
            ((remaining_[size - 1] == u'\r' && remaining_[size] == u'\n') ||
             (remaining_[size - 1].isHighSurrogate() && remaining_[size].isLowSurrogate())))
            --size;

        const auto part = remaining_.first(size);
        remaining_ = remaining_.sliced(size);
        if (!ending_ || (ending_ == LineEnding::Lf && !part.contains(u'\r')))
            return part;
        qsizetype lf = part.indexOf(u'\n');
        if (lf < 0)
            return part;
        // Копируем промежутки между LF сразу в итоговую порцию. CR, не
        // входящий в пару, остаётся частью текста, как и при чтении.
        buffer_.resizeForOverwrite(part.size() * (ending_ == LineEnding::Crlf ? 2 : 1));
        auto* out = buffer_.data();
        qsizetype start = 0;
        do {
            const auto end = lf > start && part[lf - 1] == u'\r' ? lf - 1 : lf;
            out = std::copy(part.begin() + start, part.begin() + end, out);
            if (ending_ != LineEnding::Lf)
                *out++ = u'\r';
            if (ending_ != LineEnding::Cr)
                *out++ = u'\n';
            start = lf + 1;
            lf = part.indexOf(u'\n', start);
        } while (lf >= 0);
        out = std::copy(part.begin() + start, part.end(), out);
        buffer_.truncate(out - buffer_.constData());
        return buffer_;
    }

  private:
    QStringView remaining_;
    QString buffer_;
    std::optional<LineEnding> ending_;
    const std::function<QString()>* read_ = nullptr;
    QString source_;
    qsizetype length_ = 0;
};

} // namespace notex::core
