#include "ui/document_settings.h"

#include <QApplication>

namespace notex::ui {

namespace {
const auto kSearchPlaceholder = QLatin1String("{0}");

QVariantMap values(const DocumentSettings& settings) {
    return {
        {QStringLiteral("allowClosingLastTab"), settings.allowClosingLastTab},
        {QStringLiteral("externalFilesInNewWindow"), settings.externalFilesInNewWindow},
        {QStringLiteral("smartCopy"), settings.smartCopy},
        {QStringLiteral("webSearchEngine"), static_cast<int>(settings.webSearchEngine)},
        {QStringLiteral("webSearchTemplate"), settings.webSearchTemplate},
        {QStringLiteral("newDocumentLineEnding"), static_cast<int>(settings.newDocumentLineEnding)},
        {QStringLiteral("newDocumentEncoding"), static_cast<int>(settings.newDocumentEncoding)},
        {QStringLiteral("encodingFallback"), static_cast<int>(settings.encodingFallback)},
        {QStringLiteral("tabSpaces"), settings.tabSpaces},
        {QStringLiteral("findPanelVerticalPosition"),
         static_cast<int>(settings.findPanelPosition.vertical)},
        {QStringLiteral("findPanelHorizontalPosition"),
         static_cast<int>(settings.findPanelPosition.horizontal)},
        {QStringLiteral("goToLinePanelVerticalPosition"),
         static_cast<int>(settings.goToLinePanelPosition.vertical)},
        {QStringLiteral("goToLinePanelHorizontalPosition"),
         static_cast<int>(settings.goToLinePanelPosition.horizontal)}};
}

bool validPosition(DocumentPanelPosition position) {
    return position.vertical >= PanelAlignment::Start && position.vertical <= PanelAlignment::End &&
           position.horizontal >= PanelAlignment::Start &&
           position.horizontal <= PanelAlignment::End;
}

bool valid(const DocumentSettings& settings) {
    const int encoding = static_cast<int>(settings.newDocumentEncoding);
    const int ending = static_cast<int>(settings.newDocumentLineEnding);
    const int fallback = static_cast<int>(settings.encodingFallback);
    const int searchEngine = static_cast<int>(settings.webSearchEngine);
    return encoding >= 0 && encoding <= static_cast<int>(core::TextEncoding::Utf16BeBom) &&
           ending >= 0 && ending <= static_cast<int>(core::LineEnding::Cr) && fallback >= 0 &&
           fallback <= static_cast<int>(core::EncodingFallback::Windows1251) &&
           searchEngine >= static_cast<int>(WebSearchEngine::Bing) &&
           searchEngine <= static_cast<int>(WebSearchEngine::Custom) &&
           validPosition(settings.findPanelPosition) &&
           validPosition(settings.goToLinePanelPosition) &&
           (settings.tabSpaces == 0 || settings.tabSpaces == 2 || settings.tabSpaces == 4 ||
            settings.tabSpaces == 8);
}
} // namespace

std::optional<DocumentSettings> documentSettingsFromValues(const QVariantMap& storedValues) {
    const auto defaults = values(DocumentSettings{});
    for (auto it = defaults.cbegin(); it != defaults.cend(); ++it) {
        const auto stored = storedValues.constFind(it.key());
        if (stored != storedValues.cend() && stored->metaType() != it.value().metaType()) {
            return std::nullopt;
        }
    }
    DocumentSettings result;
    result.allowClosingLastTab = storedValues.value("allowClosingLastTab", true).toBool();
    result.externalFilesInNewWindow =
        storedValues.value("externalFilesInNewWindow", false).toBool();
    result.smartCopy = storedValues.value("smartCopy", false).toBool();
    result.webSearchEngine = static_cast<WebSearchEngine>(
        storedValues.value("webSearchEngine", static_cast<int>(result.webSearchEngine)).toInt());
    result.webSearchTemplate = storedValues.value("webSearchTemplate").toString();
    result.newDocumentLineEnding =
        static_cast<core::LineEnding>(storedValues.value("newDocumentLineEnding", 0).toInt());
    result.newDocumentEncoding =
        static_cast<core::TextEncoding>(storedValues.value("newDocumentEncoding", 0).toInt());
    result.encodingFallback =
        static_cast<core::EncodingFallback>(storedValues.value("encodingFallback", 0).toInt());
    result.tabSpaces = storedValues.value("tabSpaces", 0).toInt();
    const auto panelAlignment = [&](const char* key, PanelAlignment fallback) {
        return static_cast<PanelAlignment>(
            storedValues.value(key, static_cast<int>(fallback)).toInt());
    };
    result.findPanelPosition.vertical =
        panelAlignment("findPanelVerticalPosition", result.findPanelPosition.vertical);
    result.findPanelPosition.horizontal =
        panelAlignment("findPanelHorizontalPosition", result.findPanelPosition.horizontal);
    result.goToLinePanelPosition.vertical =
        panelAlignment("goToLinePanelVerticalPosition", result.goToLinePanelPosition.vertical);
    result.goToLinePanelPosition.horizontal =
        panelAlignment("goToLinePanelHorizontalPosition", result.goToLinePanelPosition.horizontal);
    if (!valid(result)) {
        return std::nullopt;
    }
    return result;
}

DocumentSettings documentSettings(const QApplication& application) {
    return documentSettingsFromValues(application.property(kDocumentSettingsProperty).toMap())
        .value_or(DocumentSettings{});
}

QVariantMap documentSettingsValues(const QApplication& application) {
    return values(documentSettings(application));
}

void setDocumentSettings(QApplication& application, const DocumentSettings& settings) {
    if (!valid(settings)) {
        return;
    }
    const auto updated = values(settings);
    if (application.property(kDocumentSettingsProperty).toMap() != updated) {
        application.setProperty(kDocumentSettingsProperty, updated);
    }
}

bool isValidWebSearchTemplate(const QString& address) {
    if (!address.contains(kSearchPlaceholder)) {
        return false;
    }
    // В закодированном виде подстановка допустима в пути, запросе и фрагменте URL.
    QString encoded = address.trimmed();
    encoded.replace(kSearchPlaceholder, QLatin1String("%7B0%7D"));
    const QUrl url(encoded, QUrl::StrictMode);
    return url.isValid() && !url.host().isEmpty() && !url.authority().contains(QLatin1Char('@')) &&
           (url.scheme() == QStringLiteral("https") || url.scheme() == QStringLiteral("http"));
}

QUrl webSearchUrl(const DocumentSettings& settings, const QString& selection) {
    QString address;
    switch (settings.webSearchEngine) {
    case WebSearchEngine::Bing:
        address = QStringLiteral("https://www.bing.com/search?q={0}");
        break;
    case WebSearchEngine::Google:
        address = QStringLiteral("https://www.google.com/search?q={0}");
        break;
    case WebSearchEngine::DuckDuckGo:
        address = QStringLiteral("https://duckduckgo.com/?q={0}");
        break;
    case WebSearchEngine::Custom:
        address = settings.webSearchTemplate.trimmed();
        if (!isValidWebSearchTemplate(address)) {
            return {};
        }
        break;
    }
    const QString query = selection.simplified();
    if (query.isEmpty()) {
        return {};
    }
    address.replace(kSearchPlaceholder, QString::fromLatin1(QUrl::toPercentEncoding(query)));
    return QUrl(address, QUrl::StrictMode);
}

} // namespace notex::ui
