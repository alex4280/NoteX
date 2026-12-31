#pragma once

#include "core/document_types.h"

#include <QUrl>
#include <QVariantMap>

#include <optional>

class QApplication;

namespace notex::ui {

enum class WebSearchEngine { Bing, Google, DuckDuckGo, Custom };
enum class PanelAlignment { Start, Center, End };

struct DocumentPanelPosition {
    PanelAlignment vertical = PanelAlignment::Start;
    PanelAlignment horizontal = PanelAlignment::End;

    bool operator!=(const DocumentPanelPosition& other) const {
        return vertical != other.vertical || horizontal != other.horizontal;
    }
};

// Общие параметры документов и вкладок; живые значения принадлежат QApplication.
struct DocumentSettings final {
    bool allowClosingLastTab = true;
    bool externalFilesInNewWindow = false;
    bool smartCopy = false;
    WebSearchEngine webSearchEngine = WebSearchEngine::Google;
    QString webSearchTemplate;
    core::LineEnding newDocumentLineEnding = core::LineEnding::Crlf;
    core::TextEncoding newDocumentEncoding = core::TextEncoding::Utf8;
    core::EncodingFallback encodingFallback = core::EncodingFallback::Automatic;
    int tabSpaces = 0; // 0 вставляет обычную табуляцию, остальные варианты — 2, 4, 8 пробелов.
    DocumentPanelPosition findPanelPosition;
    DocumentPanelPosition goToLinePanelPosition;
};

inline constexpr char kDocumentSettingsProperty[] = "notexDocumentSettings";
// Пропущенные ключи используют исходные значения; неверные типы и значения отклоняются.
[[nodiscard]] std::optional<DocumentSettings> documentSettingsFromValues(const QVariantMap& values);
[[nodiscard]] DocumentSettings documentSettings(const QApplication& application);
[[nodiscard]] QVariantMap documentSettingsValues(const QApplication& application);
void setDocumentSettings(QApplication& application, const DocumentSettings& settings);
[[nodiscard]] bool isValidWebSearchTemplate(const QString& address);
[[nodiscard]] QUrl webSearchUrl(const DocumentSettings& settings, const QString& selection);

} // namespace notex::ui
