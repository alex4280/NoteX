#pragma once

#include "core/document_types.h"

#include <QString>

#include <functional>
#include <optional>

namespace notex::core {

enum class FileErrorKind {
    None,
    Open,
    Read,
    Decode,
    Encode,
    Write,
    Commit,
    Rename,
};

struct FileError final {
    FileErrorKind kind = FileErrorKind::None;
    QString path;
    QString detail;
    qsizetype characterPosition = -1;
    std::optional<TextEncoding> encoding = std::nullopt;
};

struct LoadedDocument final {
    QString text;
    QString filePath;
    TextEncoding encoding = TextEncoding::Utf8;
    LineEnding lineEnding = LineEnding::Crlf;
};

struct LoadResult final {
    bool success = false;
    LoadedDocument document;
    FileError error;
};

struct SaveResult final {
    bool success = false;
    FileError error;
};

struct RenameResult final {
    bool success = false;
    FileError error;
};

// Выполняет всю дисковую работу Core: строгую декодировку и атомарную запись.
class DocumentFile final {
  public:
    [[nodiscard]] LoadResult load(const QString& filePath,
                                  EncodingFallback fallback = EncodingFallback::Automatic) const;
    [[nodiscard]] LoadResult load(const QString& filePath, TextEncoding encoding) const;
    [[nodiscard]] SaveResult save(const QString& filePath, const QString& text,
                                  TextEncoding encoding, LineEnding lineEnding) const;
    // Порции состоят из полных строк с разделителями LF. Пустая порция — конец.
    // Длина в UTF-16 учитывает LF и проверяется до фиксации файла.
    [[nodiscard]] SaveResult saveBlocks(const QString& filePath, qsizetype length,
                                        const std::function<QString()>& next, TextEncoding encoding,
                                        LineEnding lineEnding) const;
    [[nodiscard]] RenameResult renameFile(const QString& sourcePath,
                                          const QString& targetPath) const;
};

} // namespace notex::core
