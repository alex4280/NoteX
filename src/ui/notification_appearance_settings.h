#pragma once

#include "ui/application_palette.h"
#include <QVariantMap>

class QApplication;
class QByteArray;

namespace notex::ui {

// Общие цвета, рамки и тени уведомлений в пределах запуска. Шрифт и цвет текста
// остаются настройками окна; скругления используют существующие CornerRadiusRole.
struct NotificationSurfaceAppearance final {
    QColor background{QStringLiteral("#f5f5f5")};
    bool borderEnabled = false;
    QColor borderColor{QStringLiteral("#b8b8b8")};
    int borderWidth = 1;
    qreal radius = 12.0;
    bool shadowEnabled = true;
    QColor shadowColor{Qt::black};
    int shadowWidth = 6;
    int shadowIntensity = 15;
};

struct NotificationAppearance final {
    NotificationSurfaceAppearance panel;
};

[[nodiscard]] NotificationAppearance
defaultNotificationAppearance(ApplicationTheme theme = applicationTheme());
[[nodiscard]] NotificationAppearance
notificationAppearance(const QApplication& application,
                       ApplicationTheme theme = applicationTheme());
void setNotificationAppearance(QApplication& application, const NotificationAppearance& appearance);
[[nodiscard]] bool isNotificationAppearanceProperty(const QByteArray& name);
// Скругления уже представлены в общей секции cornerRadii списка изменений.
[[nodiscard]] QVariantMap notificationAppearanceValues(const NotificationAppearance& appearance);

// Подсказки используют те же параметры поверхности, но имеют независимые настройки.
[[nodiscard]] NotificationAppearance
defaultToolTipAppearance(ApplicationTheme theme = applicationTheme());
[[nodiscard]] NotificationAppearance toolTipAppearance(const QApplication& application,
                                                       ApplicationTheme theme = applicationTheme());
void setToolTipAppearance(QApplication& application, const NotificationAppearance& appearance);
[[nodiscard]] bool isToolTipAppearanceProperty(const QByteArray& name);
[[nodiscard]] QVariantMap toolTipAppearanceValues(const NotificationAppearance& appearance);

} // namespace notex::ui
