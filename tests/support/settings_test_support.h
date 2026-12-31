#pragma once

#include "ui/logical_pixel_font_editor.h"
#include "ui/main_window.h"
#include "ui/settings_controls.h"
#include "ui/settings_page.h"
#include <QApplication>
#include <QLineEdit>
#include <QTest>

namespace notex::test {
// Сценарии отдельных полей явно запрашивают их создание. Проверки отложенной
// загрузки и замеры производительности используют settingsPage() напрямую.
inline ui::SettingsPage* prepareSettingsControls(ui::SettingsPage* page) {
    for (auto* section : page->findChildren<ui::SettingsSection*>())
        if (section->objectName() != QStringLiteral("settingsMenuAppearanceButtonSection"))
            section->ensureContent();
    return page;
}
inline bool openAdvancedSettingsColor(QPushButton* button) {
    button->click();
    auto* popup = button->findChild<QWidget*>(QStringLiteral("settingsBasicColorPopup"));
    auto* advanced =
        popup ? popup->findChild<QPushButton*>(QStringLiteral("basicColorAdvancedButton"))
              : nullptr;
    if (!advanced || !advanced->isVisible())
        return false;
    advanced->click();
    return true;
}
inline void showEmbeddedSettingsPage(ui::SettingsPage* page) {
    auto* window = qobject_cast<ui::MainWindow*>(page->window());
    window->show();
    window->showSettingsPage();
    prepareSettingsControls(page);
}
// Находим именно видимый встроенный редактор, включая вложенный выбор цвета шрифта.
template <class T> T* activeSettingsEditor() {
    for (auto* widget : QApplication::allWidgets()) {
        if (auto* editor = qobject_cast<T*>(widget);
            editor && editor->isVisibleTo(editor->window()))
            return editor;
    }
    return nullptr;
}
// Старые сценарии выбора проверяют итог применения; поведение каждого поля проверяется отдельно.
inline void applySettingsEditor(QWidget* editor, bool stayInSettings = false) {
    if (auto* font = qobject_cast<ui::LogicalPixelFontEditor*>(editor)) {
        emit font->appearanceChanged(font->currentFont(), font->currentColor());
    } else if (auto* color = qobject_cast<ui::SettingsColorEditor*>(editor)) {
        auto* hex = color->findChild<QLineEdit*>(QStringLiteral("colorHexEdit"));
        const QColor selected = color->currentColor();
        color->setCurrentColor(selected == QColor(Qt::black) ? QColor(Qt::white)
                                                             : QColor(Qt::black));
        hex->setText(selected.name(QColor::HexArgb));
        QTest::keyClick(hex, Qt::Key_Return);
    }
    if (qobject_cast<ui::LogicalPixelFontEditor*>(editor) ||
        qobject_cast<ui::SettingsColorEditor*>(editor)) {
        if (stayInSettings)
            for (auto* ancestor = editor->parentWidget(); ancestor;
                 ancestor = ancestor->parentWidget())
                if (auto* page = qobject_cast<ui::SettingsPage*>(ancestor)) {
                    if (auto* section = page->currentSection())
                        page->openSection(section);
                    else
                        page->returnToCategory();
                    return;
                }
        if (auto* window = qobject_cast<ui::MainWindow*>(editor->window())) {
            window->returnToEditor();
            return;
        }
        editor->hide();
    }
}
inline void closeSettingsEditor(QWidget* editor) {
    if (!editor)
        return;
    editor->hide();
}
} // namespace notex::test
