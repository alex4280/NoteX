#pragma once

#include <QtGlobal>

class QApplication;
class QByteArray;
class QString;

namespace notex::ui {

// Каждая роль соответствует одной независимо настраиваемой поверхности NoteX.
enum class CornerRadiusRole {
    CommandBar,
    Editor,
    TabListMenu,
    TabContextMenu,
    EditorContextMenu,
    CommandOverflowMenu,
    FilePathMenu,
    EncodingMenu,
    LineEndingMenu,
    ZoomMenu,
    FindFilterMenu,

    SaveRequiredNotification,

    TabListMenuItem,
    TabContextMenuItem,
    EditorContextMenuItem,
    CommandOverflowMenuItem,
    FilePathMenuItem,
    EncodingMenuItem,
    LineEndingMenuItem,
    ZoomMenuItem,
    FindFilterMenuItem,

    ActiveTabHighlight,
    InactiveTabHighlight,
    ActiveTabCloseHighlight,
    InactiveTabCloseHighlight,
    TabScrollLeftHighlight,
    TabScrollRightHighlight,
    TabMenuButtonHighlight,
    NewTabButtonHighlight,

    NewCommandHighlight,
    NewWindowCommandHighlight,
    OpenCommandHighlight,
    SaveCommandHighlight,
    SaveAsCommandHighlight,
    UndoCommandHighlight,
    CutCommandHighlight,
    CopyCommandHighlight,
    PasteCommandHighlight,
    DeleteCommandHighlight,
    FindCommandHighlight,
    ReplaceCommandHighlight,
    SelectAllCommandHighlight,
    SettingsCommandHighlight,
    CommandOverflowButtonHighlight,

    MinimizeButtonHighlight,
    MaximizeButtonHighlight,
    CloseButtonHighlight,

    FilePathStatusHighlight,
    ZoomStatusHighlight,
    EncodingStatusHighlight,
    LineEndingStatusHighlight,

    FindPanel,
    FindField,
    ReplaceField,
    FindDisclosureHighlight,
    FindAllHighlight,
    FindNextHighlight,
    FindPreviousHighlight,
    FindCloseHighlight,
    ReplaceOneHighlight,
    ReplaceAllHighlight,
    FindFiltersHighlight,
    GoToLineCommandHighlight,
    FullScreenCommandHighlight,
    AlwaysOnTopCommandHighlight,
    SaveAllCommandHighlight,
    PrintCommandHighlight,
    PrintAllCommandHighlight,
    Count,
};

inline constexpr qreal kMinimumCornerRadius = 0.0;
inline constexpr qreal kMaximumCornerRadius = 50.0;
inline constexpr qreal kCornerRadiusStep = 0.5;
inline constexpr int kCornerRadiusDecimals = 1;

[[nodiscard]] bool isValidCornerRadiusRole(int value) noexcept;
// Стабильный ключ настройки для отчёта об изменениях.
[[nodiscard]] QString cornerRadiusSettingId(CornerRadiusRole role);
[[nodiscard]] qreal normalizedCornerRadius(qreal radius) noexcept;
[[nodiscard]] qreal defaultCornerRadius(CornerRadiusRole role) noexcept;

// Значения хранятся у QApplication: все открытые и новые окна используют один источник истины.
void initializeCornerRadiusSettings(QApplication& application);
[[nodiscard]] qreal cornerRadius(const QApplication& application, CornerRadiusRole role);
void setCornerRadius(QApplication& application, CornerRadiusRole role, qreal radius);
[[nodiscard]] bool isCornerRadiusProperty(const QByteArray& propertyName);

} // namespace notex::ui
