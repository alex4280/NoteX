#include "ui/corner_radius_settings.h"

#include <QApplication>
#include <QByteArray>
#include <QVariant>

#include <algorithm>
#include <array>

namespace notex::ui {

namespace {

struct CornerRadiusDefinition final {
    const char* propertyName;
    qreal defaultRadius;
};

constexpr std::array<CornerRadiusDefinition, static_cast<int>(CornerRadiusRole::Count)>
    kDefinitions{{
        {"notexCommandBarCornerRadius", 7.0},
        {"notexEditorCornerRadius", 9.0},
        {"notexTabListMenuCornerRadius", 12.0},
        {"notexTabContextMenuCornerRadius", 12.0},
        {"notexEditorContextMenuCornerRadius", 12.0},
        {"notexCommandOverflowMenuCornerRadius", 12.0},
        {"notexFilePathMenuCornerRadius", 12.0},
        {"notexEncodingMenuCornerRadius", 12.0},
        {"notexLineEndingMenuCornerRadius", 12.0},
        {"notexZoomMenuCornerRadius", 12.0},
        {"notexFindFilterMenuCornerRadius", 12.0},

        {"notexSaveRequiredNotificationCornerRadius", 12.0},

        {"notexTabListMenuItemCornerRadius", 8.0},
        {"notexTabContextMenuItemCornerRadius", 8.0},
        {"notexEditorContextMenuItemCornerRadius", 8.0},
        {"notexCommandOverflowMenuItemCornerRadius", 8.0},
        {"notexFilePathMenuItemCornerRadius", 8.0},
        {"notexEncodingMenuItemCornerRadius", 8.0},
        {"notexLineEndingMenuItemCornerRadius", 8.0},
        {"notexZoomMenuItemCornerRadius", 8.0},
        {"notexFindFilterMenuItemCornerRadius", 8.0},

        {"notexActiveTabHighlightCornerRadius", 12.0},
        {"notexInactiveTabHighlightCornerRadius", 12.0},
        {"notexActiveTabCloseHighlightCornerRadius", 6.5},
        {"notexInactiveTabCloseHighlightCornerRadius", 6.5},
        {"notexTabScrollLeftHighlightCornerRadius", 10.0},
        {"notexTabScrollRightHighlightCornerRadius", 10.0},
        {"notexTabMenuButtonHighlightCornerRadius", 10.0},
        {"notexNewTabButtonHighlightCornerRadius", 10.0},

        {"notexNewCommandHighlightCornerRadius", 10.0},
        {"notexNewWindowCommandHighlightCornerRadius", 10.0},
        {"notexOpenCommandHighlightCornerRadius", 10.0},
        {"notexSaveCommandHighlightCornerRadius", 10.0},
        {"notexSaveAsCommandHighlightCornerRadius", 10.0},
        {"notexUndoCommandHighlightCornerRadius", 10.0},
        {"notexCutCommandHighlightCornerRadius", 10.0},
        {"notexCopyCommandHighlightCornerRadius", 10.0},
        {"notexPasteCommandHighlightCornerRadius", 10.0},
        {"notexDeleteCommandHighlightCornerRadius", 10.0},
        {"notexFindCommandHighlightCornerRadius", 10.0},
        {"notexReplaceCommandHighlightCornerRadius", 10.0},
        {"notexSelectAllCommandHighlightCornerRadius", 10.0},
        {"notexSettingsCommandHighlightCornerRadius", 10.0},
        {"notexCommandOverflowButtonHighlightCornerRadius", 10.0},

        {"notexMinimizeButtonHighlightCornerRadius", 10.0},
        {"notexMaximizeButtonHighlightCornerRadius", 10.0},
        {"notexCloseButtonHighlightCornerRadius", 10.0},

        {"notexFilePathStatusHighlightCornerRadius", 7.0},
        {"notexZoomStatusHighlightCornerRadius", 7.0},
        {"notexEncodingStatusHighlightCornerRadius", 7.0},
        {"notexLineEndingStatusHighlightCornerRadius", 7.0},

        {"notexFindPanelCornerRadius", 12.0},
        {"notexFindFieldCornerRadius", 9.0},
        {"notexReplaceFieldCornerRadius", 9.0},
        {"notexFindDisclosureHighlightCornerRadius", 9.0},
        {"notexFindAllHighlightCornerRadius", 9.0},
        {"notexFindNextHighlightCornerRadius", 9.0},
        {"notexFindPreviousHighlightCornerRadius", 9.0},
        {"notexFindCloseHighlightCornerRadius", 9.0},
        {"notexReplaceOneHighlightCornerRadius", 9.0},
        {"notexReplaceAllHighlightCornerRadius", 9.0},
        {"notexFindFiltersHighlightCornerRadius", 9.0},
        {"notexGoToLineCommandHighlightCornerRadius", 10.0},
        {"notexFullScreenCommandHighlightCornerRadius", 10.0},
        {"notexAlwaysOnTopCommandHighlightCornerRadius", 10.0},
        {"notexSaveAllCommandHighlightCornerRadius", 10.0},
        {"notexPrintCommandHighlightCornerRadius", 10.0},
        {"notexPrintAllCommandHighlightCornerRadius", 10.0},
    }};

[[nodiscard]] const CornerRadiusDefinition& definition(const CornerRadiusRole role) noexcept {
    const int index = static_cast<int>(role);
    return isValidCornerRadiusRole(index) ? kDefinitions[static_cast<std::size_t>(index)]
                                          : kDefinitions.front();
}

} // namespace

bool isValidCornerRadiusRole(const int value) noexcept {
    return value >= 0 && value < static_cast<int>(CornerRadiusRole::Count);
}

QString cornerRadiusSettingId(const CornerRadiusRole role) {
    return QString::fromLatin1(definition(role).propertyName);
}

qreal normalizedCornerRadius(const qreal radius) noexcept {
    return std::clamp(radius, kMinimumCornerRadius, kMaximumCornerRadius);
}

qreal defaultCornerRadius(const CornerRadiusRole role) noexcept {
    return definition(role).defaultRadius;
}

void initializeCornerRadiusSettings(QApplication& application) {
    for (const CornerRadiusDefinition& item : kDefinitions) {
        if (!application.property(item.propertyName).isValid()) {
            application.setProperty(item.propertyName, item.defaultRadius);
        }
    }
}

qreal cornerRadius(const QApplication& application, const CornerRadiusRole role) {
    const CornerRadiusDefinition& item = definition(role);
    const QVariant value = application.property(item.propertyName);
    return value.isValid() ? normalizedCornerRadius(value.toReal()) : item.defaultRadius;
}

void setCornerRadius(QApplication& application, const CornerRadiusRole role, const qreal radius) {
    const CornerRadiusDefinition& item = definition(role);
    const qreal normalized = normalizedCornerRadius(radius);
    if (!application.property(item.propertyName).isValid() ||
        !qFuzzyCompare(cornerRadius(application, role) + 1.0, normalized + 1.0)) {
        application.setProperty(item.propertyName, normalized);
    }
}

bool isCornerRadiusProperty(const QByteArray& propertyName) {
    return std::any_of(kDefinitions.cbegin(), kDefinitions.cend(),
                       [&propertyName](const CornerRadiusDefinition& item) {
                           return propertyName == item.propertyName;
                       });
}

} // namespace notex::ui
