#include "support/settings_test_support.h"
#include "support/test_artifacts.h"
#include "support/ui_test_support.h"

#include "ui/application_palette.h"
#include "ui/document_view.h"
#include "ui/in_app_message_dialog.h"
#include "ui/logical_pixel_font.h"
#include "ui/logical_pixel_font_editor.h"
#include "ui/main_window.h"
#include "ui/message_appearance_page.h"
#include "ui/message_appearance_settings.h"
#include "ui/settings_changes.h"
#include "ui/text_editor.h"

#include <QAbstractButton>
#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QClipboard>
#include <QColorDialog>
#include <QComboBox>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGraphicsOpacityEffect>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLabel>
#include <QLineEdit>
#include <QMimeData>
#include <QMouseEvent>
#include <QPainter>
#include <QPushButton>
#include <QScopeGuard>
#include <QScrollArea>
#include <QScrollBar>
#include <QSignalSpy>
#include <QSpinBox>
#include <QStyleFactory>
#include <QTabWidget>
#include <QTemporaryDir>
#include <QTest>
#include <QTextEdit>
#include <QTextLayout>
#include <QTimer>
#include <QVariantAnimation>
#include <QtMath>

#include <algorithm>
#include <cmath>
#include <memory>

using namespace notex::ui;

namespace {

// Частые контрастные полосы позволяют проверить настоящее размытие фона.
class PatternWindow final : public QWidget {
  protected:
    void paintEvent(QPaintEvent*) override {
        QPainter painter(this);
        for (int x = 0; x < width(); x += 8) {
            painter.fillRect(QRect(x, 0, 8, height()),
                             x % 16 == 0 ? QColor(250, 250, 250) : QColor(30, 30, 30));
        }
    }
};

QString outputPath(const QString& name) {
    return QDir(notex::test::testArtifactDirectory()).filePath(name);
}

int contrast(const QImage& image) {
    return std::abs(image.pixelColor(20, 80).red() - image.pixelColor(28, 80).red());
}

QList<QPair<int, int>> textRows(const QImage& image, const QColor& background,
                                const int maximumInternalGap = 0) {
    QList<QPair<int, int>> result;
    int first = -1;
    for (int y = 0; y < image.height(); ++y) {
        bool ink = false;
        for (int x = 0; x < image.width(); ++x) {
            if (image.pixelColor(x, y) != background) {
                ink = true;
                break;
            }
        }
        if (ink && first < 0) {
            first = y;
        } else if (!ink && first >= 0) {
            result.append({first, y - 1});
            first = -1;
        }
    }
    if (first >= 0) {
        result.append({first, image.height() - 1});
    }
    QList<QPair<int, int>> lines;
    for (const auto& row : result) {
        // Точка, диакритический знак или подчёркивание могут отделяться внутри одной строки.
        if (!lines.isEmpty() && row.first - lines.last().second - 1 <= maximumInternalGap) {
            lines.last().second = row.second;
        } else {
            lines.append(row);
        }
    }
    return lines;
}

QPair<int, int> fontInkRows(const QFont& font, const QString& text, const qreal dpr) {
    const QFontMetricsF metrics(font);
    QImage image(QSize(qCeil((metrics.horizontalAdvance(text) + 16) * dpr),
                       qCeil((metrics.height() + 16) * dpr)),
                 QImage::Format_ARGB32_Premultiplied);
    image.setDevicePixelRatio(dpr);
    image.fill(Qt::white);
    QTextLayout layout(text, font);
    QTextOption option;
    option.setWrapMode(QTextOption::NoWrap);
    layout.setTextOption(option);
    layout.beginLayout();
    QTextLine line = layout.createLine();
    line.setLineWidth(image.width() / dpr - 16);
    line.setLeadingIncluded(false);
    // Контур зависит от фазы базовой линии; сравниваем строки на физической пиксельной сетке.
    line.setPosition(QPointF(8, qRound((8 + line.ascent()) * dpr) / dpr - line.ascent()));
    layout.endLayout();
    QPainter painter(&image);
    painter.setPen(Qt::black);
    layout.draw(&painter, QPointF());
    painter.end();
    const auto rows = textRows(image, Qt::white, image.height());
    return rows.isEmpty() ? QPair<int, int>{-1, -1}
                          : QPair<int, int>{rows.first().first, rows.last().second};
}

QList<QString> wrappedLines(QString text, const QFont& font, const int width) {
    text.replace(QChar::LineFeed, QChar::LineSeparator);
    QTextLayout layout(text, font);
    QTextOption option(Qt::AlignLeft);
    option.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
    layout.setTextOption(option);
    QList<QString> result;
    layout.beginLayout();
    while (true) {
        QTextLine line = layout.createLine();
        if (!line.isValid()) {
            break;
        }
        line.setLineWidth(width);
        QString part = text.mid(line.textStart(), line.textLength());
        part.remove(QChar::LineSeparator);
        part.remove(QChar::CarriageReturn);
        if (!part.trimmed().isEmpty()) {
            result.append(part);
        }
    }
    layout.endLayout();
    return result;
}

void finishAppearance(InAppMessageDialog& dialog) {
    auto* animation =
        dialog.findChild<QVariantAnimation*>(QStringLiteral("inAppMessageAppearanceAnimation"));
    QVERIFY(animation);
    // Статические снимки проверяют окончательный вид, а переход проверяется отдельно.
    animation->setCurrentTime(animation->duration());
}

} // namespace

class MessageAppearanceTests final : public QObject {
    Q_OBJECT
  public:
    static void initMain() { configureApplicationTextRasterization(); }

  private slots:
    void initTestCase();
    void init();
    void cleanup();
    void defaultAndBoundedValues();
    void independentMessages_data();
    void independentMessages();
    void buttonFocusDoesNotChangeAppearance();
    void cardHasUniformBackground_data();
    void cardHasUniformBackground();
    void cardUsesRequestedSpacing_data();
    void cardUsesRequestedSpacing();
    void messageLinesHaveEqualVisibleSpacing_data();
    void messageLinesHaveEqualVisibleSpacing();
    void cardBorderHasUniformThickness_data();
    void cardBorderHasUniformThickness();
    void buttonsHaveRequestedEdgeInsets_data();
    void buttonsHaveRequestedEdgeInsets();
    void messageSelectionPreservesPlainText();
    void individualButtonsAndFonts();
    void backdropEffects_data();
    void backdropEffects();
    void appearanceIsSmoothAndStops();
    void appearanceCanBeCancelledAndRepeated();
    void disappearanceKeepsFirstChoice_data();
    void disappearanceKeepsFirstChoice();
    void largeFontsRemainAccessible();
    void settingsEditOnlySelectedMessageAndButton();
    void settingsPreviewDoesNotPerformActions();
    void changeListIncludesOnlyCurrentDifferences();
    void changeListIncludesEveryMessage_data();
    void changeListIncludesEveryMessage();
    void settingsShowAndCopyChangeList();
    void uiSettingsDoNotWriteLegacyFiles();
    void actualMessagesChooseTheirSettings_data();
    void actualMessagesChooseTheirSettings();

  private:
    QMap<QByteArray, QVariant> originalProperties_;
};

void MessageAppearanceTests::initTestCase() {
    QVERIFY(notex::test::verifyExpectedDevicePixelRatio());
    qApp->setQuitOnLastWindowClosed(false);
    qApp->setStyle(QStyleFactory::create(QStringLiteral("Fusion")));
    registerApplicationFonts();
    applyLogicalPixelApplicationFont(*qApp);
    applyApplicationPalette(*qApp);
}

void MessageAppearanceTests::init() {
    originalProperties_.clear();
    for (const auto& name : qApp->dynamicPropertyNames()) {
        if (isMessageAppearanceProperty(name) || name.startsWith("notexMessageSettings")) {
            originalProperties_.insert(name, qApp->property(name.constData()));
            qApp->setProperty(name.constData(), QVariant());
        }
    }
}

void MessageAppearanceTests::cleanup() {
    for (const auto& name : qApp->dynamicPropertyNames()) {
        if (isMessageAppearanceProperty(name) || name.startsWith("notexMessageSettings")) {
            qApp->setProperty(name.constData(), QVariant());
        }
    }
    for (auto it = originalProperties_.cbegin(); it != originalProperties_.cend(); ++it) {
        qApp->setProperty(it.key().constData(), it.value());
    }
}

void MessageAppearanceTests::defaultAndBoundedValues() {
    for (int index = 0; index < static_cast<int>(MessageKind::Count); ++index) {
        const auto kind = static_cast<MessageKind>(index);
        QVERIFY(!messageKindName(kind).isEmpty());
        const auto value = messageAppearance(*qApp, kind);
        QVERIFY(value.backdrop.dimEnabled);
        QCOMPARE(value.backdrop.dimColor, QColor(Qt::white));
        QCOMPARE(value.backdrop.dimIntensity, 50);
        QVERIFY(!value.backdrop.blurEnabled);
        QCOMPARE(value.card.radius, 12);
        QCOMPARE(value.buttons.size(), messageButtonDefinitions(kind).size());
        for (const auto& button : value.buttons) {
            QCOMPARE(button.surface.background, QColor(QStringLiteral("#e4e4e4")));
            QCOMPARE(button.hoverColor, QColor(QStringLiteral("#d7d7d7")));
            QCOMPARE(button.surface.radius, 9);
        }
        const int messageSize = value.message.font.pixelSize();
        QCOMPARE(value.message.font,
                 defaultSegoeFont(messageSize, QFont::Normal, SegoeOpticalSize::Display));
        QCOMPARE(value.title.font,
                 defaultSegoeFont(messageSize + 4, QFont::DemiBold, SegoeOpticalSize::Display));
        QCOMPARE(value.buttonsFont.font, value.message.font);
    }
    QVERIFY(messageAppearanceChanges(*qApp).value(QStringLiteral("messages")).toObject().isEmpty());
    auto value = messageAppearance(*qApp, MessageKind::UnsavedChanges);
    value.card.radius = 500;
    value.card.borderWidth = -4;
    value.card.shadowWidth = 1000;
    value.card.background = QColor();
    value.backdrop.dimIntensity = 999;
    value.backdrop.blurRadius = -2;
    setMessageAppearance(*qApp, MessageKind::UnsavedChanges, value);
    const auto normalized = messageAppearance(*qApp, MessageKind::UnsavedChanges);
    QCOMPARE(normalized.card.radius, 48);
    QCOMPARE(normalized.card.borderWidth, 1);
    QCOMPARE(normalized.card.shadowWidth, 24);
    QCOMPARE(normalized.card.background, QColor(QStringLiteral("#f5f5f5")));
    QCOMPARE(normalized.backdrop.dimIntensity, 100);
    QCOMPARE(normalized.backdrop.blurRadius, 0);
}

void MessageAppearanceTests::independentMessages_data() {
    QTest::addColumn<int>("kindIndex");
    for (int index = 0; index < static_cast<int>(MessageKind::Count); ++index) {
        QTest::newRow(QByteArray::number(index).constData()) << index;
    }
}

void MessageAppearanceTests::independentMessages() {
    QFETCH(int, kindIndex);
    const auto kind = static_cast<MessageKind>(kindIndex);
    auto value = messageAppearance(*qApp, kind);
    value.card.background = QColor(70 + kindIndex, 120, 180);
    value.card.borderEnabled = false;
    value.card.shadowEnabled = false;
    value.card.radius = 0;
    value.title.font.setPixelSize(25);
    value.title.color = QColor(Qt::red);
    value.message.font.setPixelSize(19);
    value.message.color = QColor(Qt::blue);
    value.buttonsFont.font.setPixelSize(17);
    setMessageAppearance(*qApp, kind, value);
    for (int index = 0; index < static_cast<int>(MessageKind::Count); ++index) {
        if (index != kindIndex) {
            QCOMPARE(messageAppearance(*qApp, static_cast<MessageKind>(index)).card.background,
                     QColor(QStringLiteral("#f5f5f5")));
        }
    }
    PatternWindow window;
    window.resize(900, 520);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    InAppMessageDialog dialog(&window);
    dialog.setKind(kind);
    QTimer::singleShot(0, &dialog, [&] {
        finishAppearance(dialog);
        const auto cancel = qScopeGuard([&] { QTest::keyClick(&dialog, Qt::Key_Escape); });
        const auto* title = dialog.findChild<QLabel*>(QStringLiteral("inAppMessageTitle"));
        const auto* body = dialog.findChild<QLabel*>(QStringLiteral("inAppMessageText"));
        QVERIFY(title != nullptr);
        QVERIFY(body != nullptr);
        QCOMPARE(title->font().pixelSize(), 25);
        QCOMPARE(title->palette().color(QPalette::WindowText), QColor(Qt::red));
        QCOMPARE(body->font().pixelSize(), 19);
        QCOMPARE(body->palette().color(QPalette::WindowText), QColor(Qt::blue));
        auto* card = dialog.findChild<QWidget*>(QStringLiteral("inAppMessageCard"));
        QVERIFY(card != nullptr);
        QCOMPARE(card->grab().toImage().pixelColor(3, card->height() / 2), value.card.background);
    });
    QCOMPARE(dialog.exec(messageKindName(kind), QString::fromUtf8("Проверка оформления"),
                         {{QString::fromUtf8("ОК"), 0}}, 0, 0),
             0);
}

void MessageAppearanceTests::buttonFocusDoesNotChangeAppearance() {
    QWidget window;
    window.resize(900, 520);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    InAppMessageDialog dialog(&window);
    QTimer::singleShot(0, &dialog, [&] {
        finishAppearance(dialog);
        const auto cancel = qScopeGuard([&] {
            if (dialog.isVisible()) {
                QTest::keyClick(&dialog, Qt::Key_Escape);
            }
        });
        auto* save = dialog.findChild<QAbstractButton*>(QStringLiteral("inAppMessageButton0"));
        QVERIFY(save != nullptr);
        QTest::mouseMove(&dialog, QPoint(5, 5));
        QVERIFY(save->hasFocus());
        const QImage initial = save->grab().toImage();
        QVERIFY(window.grab().save(outputPath(QStringLiteral("message-defaults-preview.png"))));
        QTest::keyClick(save, Qt::Key_Tab);
        QVERIFY(!save->hasFocus());
        QCOMPARE(save->grab().toImage(), initial);
        QTest::keyClick(QApplication::focusWidget(), Qt::Key_Backtab);
        QVERIFY(save->hasFocus());
        QSignalSpy clicked(save, &QAbstractButton::clicked);
        QTest::mousePress(save, Qt::LeftButton);
        QVERIFY(save->isDown());
        QTest::mouseMove(save, QPoint(-5, -5));
        QTest::mouseRelease(save, Qt::LeftButton, Qt::NoModifier, QPoint(-5, -5));
        QVERIFY(!save->isDown());
        QCOMPARE(clicked.count(), 0);
        QTest::mouseMove(&dialog, QPoint(5, 5));
        QCOMPARE(save->grab().toImage(), initial);
        QTest::keyClick(&dialog, Qt::Key_Return);
    });
    QCOMPARE(dialog.exec(QString::fromUtf8("Несохранённые изменения"),
                         QString::fromUtf8("Сохранить изменения в файле «Безымянный»?"),
                         {{QString::fromUtf8("Сохранить"), 0},
                          {QString::fromUtf8("Не сохранять"), 1},
                          {QString::fromUtf8("Отмена"), 2}},
                         0, 2),
             0);
}

void MessageAppearanceTests::cardHasUniformBackground_data() {
    QTest::addColumn<QColor>("background");
    QTest::newRow("default") << QColor(QStringLiteral("#f5f5f5"));
    QTest::newRow("custom") << QColor(57, 135, 189);
}

void MessageAppearanceTests::cardHasUniformBackground() {
    QFETCH(QColor, background);
    auto value = messageAppearance(*qApp, MessageKind::UnsavedChanges);
    value.card.background = background;
    setMessageAppearance(*qApp, MessageKind::UnsavedChanges, value);
    QWidget window;
    window.resize(900, 520);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    InAppMessageDialog dialog(&window);
    QTimer::singleShot(0, &dialog, [&] {
        finishAppearance(dialog);
        const auto cancel = qScopeGuard([&] { QTest::keyClick(&dialog, Qt::Key_Escape); });
        auto* card = dialog.findChild<QWidget*>(QStringLiteral("inAppMessageCard"));
        auto* title = dialog.findChild<QLabel*>(QStringLiteral("inAppMessageTitle"));
        auto* message = dialog.findChild<QLabel*>(QStringLiteral("inAppMessageText"));
        QVERIFY(card && title && message);
        const QImage image = card->grab().toImage();
        const qreal dpr = image.devicePixelRatio();
        for (const QLabel* label : {title, message}) {
            const QPoint point = label->mapTo(card, QPoint(label->width() - 3, 1));
            QCOMPARE(image.pixelColor(qRound(point.x() * dpr), qRound(point.y() * dpr)),
                     background);
        }
        const QPoint gap = title->mapTo(card, QPoint(4, title->height() + 5));
        QCOMPARE(image.pixelColor(qRound(gap.x() * dpr), qRound(gap.y() * dpr)), background);
    });
    QCOMPARE(dialog.exec(QString::fromUtf8("Несохранённые изменения"),
                         QString::fromUtf8("Сохранить изменения в файле «Безымянный»?"),
                         {{QString::fromUtf8("Сохранить"), 0},
                          {QString::fromUtf8("Не сохранять"), 1},
                          {QString::fromUtf8("Отмена"), 2}},
                         0, 2),
             2);
}

void MessageAppearanceTests::cardUsesRequestedSpacing_data() {
    QTest::addColumn<QString>("messageText");
    QTest::addColumn<int>("messagePixels");
    QTest::addColumn<bool>("mustGrow");
    QTest::addColumn<QString>("fontFamily");
    QTest::addColumn<int>("cardBorderWidth");
    QTest::newRow("short") << QString::fromUtf8("Сохранить изменения в файле «Безымянный»?") << 14
                           << false << QString() << 1;
    const QString longPath = QString::fromUtf8("папка/") +
                             QString::fromUtf8("Большое_название_").repeated(22) +
                             QStringLiteral(".txt");
    const QString largeMessage =
        longPath + QString::fromUtf8("\n\nФайл слишком большой. Максимальный размер — 32 МиБ.");
    QTest::newRow("large-file") << largeMessage << 14 << true << QString() << 1;
    QTest::newRow("large-font") << largeMessage << 22 << true << QString() << 1;
    QTest::newRow("explicit-lines")
        << QString::fromUtf8("Первая строка\n\nСтрока с буквами рду\nПоследняя строка") << 14
        << false << QString() << 1;
    QTest::newRow("variable-font")
        << largeMessage << 22 << true << QStringLiteral("Segoe UI Variable") << 1;
    QTest::newRow("thick-border") << QString::fromUtf8("Сохранить изменения в файле «Безымянный»?")
                                  << 14 << false << QString() << 6;
    QTest::newRow("no-border") << QString::fromUtf8("Сохранить изменения в файле «Безымянный»?")
                               << 14 << false << QString() << 0;
}

void MessageAppearanceTests::cardUsesRequestedSpacing() {
    QFETCH(QString, messageText);
    QFETCH(int, messagePixels);
    QFETCH(bool, mustGrow);
    QFETCH(QString, fontFamily);
    QFETCH(int, cardBorderWidth);
    // Плоская граница H задаёт основную линию букв независимо от нижней точки «?» или «.».
    messageText += QStringLiteral(" H");
    const QString titleText = QString::fromUtf8("H Несохранённые изменения");
    auto appearance = messageAppearance(*qApp, MessageKind::UnsavedChanges);
    appearance.message.font.setPixelSize(messagePixels);
    if (!fontFamily.isEmpty()) {
        appearance.message.font.setFamily(fontFamily);
        appearance.title.font.setFamily(fontFamily);
    }
    appearance.card.borderEnabled = cardBorderWidth > 0;
    appearance.card.borderWidth = std::max(1, cardBorderWidth);
    setMessageAppearance(*qApp, MessageKind::UnsavedChanges, appearance);
    MainWindow window;
    window.addUntitledDocument();
    window.resize(1100, 900);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    InAppMessageDialog dialog(&window);
    QSize shortSize;
    QTimer::singleShot(0, &dialog, [&] {
        finishAppearance(dialog);
        auto* card = dialog.findChild<QWidget*>(QStringLiteral("inAppMessageCard"));
        if (card) {
            shortSize = card->size();
        }
        QTest::keyClick(&dialog, Qt::Key_Escape);
    });
    (void)dialog.exec(titleText, QString::fromUtf8("Короткое сообщение."),
                      {{QString::fromUtf8("Сохранить"), 0},
                       {QString::fromUtf8("Не сохранять"), 1},
                       {QString::fromUtf8("Отмена"), 2}},
                      0, 2);
    QTimer::singleShot(0, &dialog, [&] {
        finishAppearance(dialog);
        const auto cancel = qScopeGuard([&] { QTest::keyClick(&dialog, Qt::Key_Escape); });
        auto* card = dialog.findChild<QWidget*>(QStringLiteral("inAppMessageCard"));
        auto* title = dialog.findChild<QLabel*>(QStringLiteral("inAppMessageTitle"));
        auto* message = dialog.findChild<QLabel*>(QStringLiteral("inAppMessageText"));
        auto* button = dialog.findChild<QAbstractButton*>(QStringLiteral("inAppMessageButton0"));
        QVERIFY(card && title && message && button);
        QTest::qWait(50);
        const QImage cardImage = card->grab().toImage();
        const qreal dpr = cardImage.devicePixelRatio();
        const auto widgetImage = [&](const QWidget* widget) {
            const QPoint origin = widget->mapTo(card, QPoint());
            return cardImage.copy(QRect(qRound(origin.x() * dpr), qRound(origin.y() * dpr),
                                        qRound(widget->width() * dpr),
                                        qRound(widget->height() * dpr)));
        };
        QVERIFY(cardImage.save(outputPath(QStringLiteral("message-spacing-%1.png")
                                              .arg(QString::fromLatin1(QTest::currentDataTag())))));
        const QColor background =
            messageAppearance(*qApp, MessageKind::UnsavedChanges).card.background;
        const QImage titleImage = widgetImage(title);
        const QImage messageImage = widgetImage(message);
        const auto titleRows = textRows(titleImage, background);
        const auto messageRows = textRows(messageImage, background, qRound(3 * dpr));
        const auto buttonRows = textRows(widgetImage(button), background);
        QVERIFY(!titleRows.isEmpty() && !messageRows.isEmpty() && !buttonRows.isEmpty());
        // На референсе зазоры отмечены у основной линии букв, без хвостов «р» и «ф».
        const auto titleCapitalRows = textRows(
            titleImage.copy(
                0, 0, qRound(title->fontMetrics().horizontalAdvance(QStringLiteral("H")) * dpr),
                titleImage.height()),
            background);
        QVERIFY(!titleCapitalRows.isEmpty());
        int rightmost = 0;
        const auto lastLine = messageRows.last();
        for (int y = lastLine.first; y <= lastLine.second; ++y) {
            for (int x = 0; x < messageImage.width(); ++x) {
                if (messageImage.pixelColor(x, y) != background) {
                    rightmost = std::max(rightmost, x);
                }
            }
        }
        const int lastGlyphWidth =
            qRound(message->fontMetrics().horizontalAdvance(messageText.right(1)) * dpr);
        const auto lastGlyphRows =
            textRows(messageImage.copy(std::max(0, rightmost - lastGlyphWidth + 1), lastLine.first,
                                       lastGlyphWidth, lastLine.second - lastLine.first + 1),
                     background);
        QVERIFY(!lastGlyphRows.isEmpty());
        const int titleTop =
            qRound(title->mapTo(card, QPoint()).y() * dpr) + titleRows.first().first;
        const int titleBottom =
            qRound(title->mapTo(card, QPoint()).y() * dpr) + titleCapitalRows.last().second;
        const int messageTop =
            qRound(message->mapTo(card, QPoint()).y() * dpr) + messageRows.first().first;
        const int messageBottom = qRound(message->mapTo(card, QPoint()).y() * dpr) +
                                  lastLine.first + lastGlyphRows.last().second;
        const int buttonTop =
            qRound(button->mapTo(card, QPoint()).y() * dpr) + buttonRows.first().first;
        const int topGap = titleTop - qRound((appearance.card.shadowWidth + cardBorderWidth) * dpr);
        qInfo() << "MESSAGE_SPACING DPR" << dpr << "physical gaps" << topGap
                << messageTop - titleBottom - 1 << buttonTop - messageBottom - 1;
        // Отступ сверху начинается после рамки; тень находится снаружи карточки.
        QCOMPARE(topGap, qRound(24 * dpr));
        // Виджеты стоят на целой логической сетке. Выбираем ближайшие доступные
        // физические границы: при равном расстоянии оба варианта округления допустимы.
        // На DPR 1 это по-прежнему требует ровно 22 физических пикселя.
        const auto matchesLogicalGap = [dpr](const int previousEnd, const int nextStart) {
            const qreal target = previousEnd + 22 * dpr;
            const int lower = qRound(qFloor(target / dpr) * dpr);
            const int upper = qRound(qCeil(target / dpr) * dpr);
            const qreal nearest = qMin(qAbs(lower - target), qAbs(upper - target));
            return (nextStart == lower || nextStart == upper) &&
                   qFuzzyCompare(1 + qAbs(nextStart - target), 1 + nearest);
        };
        QVERIFY(matchesLogicalGap(titleBottom + 1, messageTop));
        QVERIFY(matchesLogicalGap(messageBottom + 1, buttonTop));
        auto* messageArea =
            dialog.findChild<QScrollArea*>(QStringLiteral("inAppMessageScrollArea"));
        auto* cardArea =
            dialog.findChild<QScrollArea*>(QStringLiteral("inAppMessageCardScrollArea"));
        QVERIFY(messageArea && cardArea);
        QCOMPARE(messageArea->verticalScrollBar()->maximum(), 0);
        QCOMPARE(cardArea->verticalScrollBar()->maximum(), 0);
        if (mustGrow) {
            QVERIFY(card->width() > shortSize.width());
            QVERIFY(card->height() > shortSize.height());
        }
    });
    QCOMPARE(dialog.exec(titleText, messageText,
                         {{QString::fromUtf8("Сохранить"), 0},
                          {QString::fromUtf8("Не сохранять"), 1},
                          {QString::fromUtf8("Отмена"), 2}},
                         0, 2),
             2);
}

void MessageAppearanceTests::messageLinesHaveEqualVisibleSpacing_data() {
    QTest::addColumn<int>("kindIndex");
    QTest::addColumn<int>("messagePixels");
    QTest::addColumn<bool>("wrappedPath");
    QTest::addColumn<QString>("fontFamily");
    for (int kind = 0; kind < static_cast<int>(MessageKind::Count); ++kind) {
        for (const int pixels : {14, 22}) {
            const QByteArray name = QByteArray::number(kind) + '-' + QByteArray::number(pixels);
            QTest::newRow(name.constData()) << kind << pixels << false << QString();
        }
    }
    QTest::newRow("wrapped-path") << static_cast<int>(MessageKind::EncodingError) << 14 << true
                                  << QString();
    QTest::newRow("wrapped-large-font")
        << static_cast<int>(MessageKind::EncodingError) << 22 << true << QString();
    QTest::newRow("variable-font") << static_cast<int>(MessageKind::UnsavedChanges) << 22 << false
                                   << QStringLiteral("Segoe UI Variable");
    QTest::newRow("monospaced-font") << static_cast<int>(MessageKind::UnsavedChanges) << 22 << false
                                     << QStringLiteral("Consolas");
}

void MessageAppearanceTests::messageLinesHaveEqualVisibleSpacing() {
    QFETCH(int, kindIndex);
    QFETCH(int, messagePixels);
    QFETCH(bool, wrappedPath);
    QFETCH(QString, fontFamily);
    const auto kind = static_cast<MessageKind>(kindIndex);
    auto appearance = messageAppearance(*qApp, kind);
    appearance.message.font.setPixelSize(messagePixels);
    if (!fontFamily.isEmpty()) {
        appearance.message.font.setFamily(fontFamily);
    }
    setMessageAppearance(*qApp, kind, appearance);
    MainWindow window;
    window.addUntitledDocument();
    window.resize(1100, 900);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    InAppMessageDialog dialog(&window);
    dialog.setKind(kind);
    // Регистры, цифры, хвосты и знаки пути не меняют общий шаг строк. В строках только
    // со строчными буквами сверху остаётся место под отсутствующие заглавные и цифры.
    const QString text =
        wrappedPath
            ? QDir::toNativeSeparators(
                  QDir(notex::test::testArtifactDirectory()).filePath(QStringLiteral("folder"))) +
                  QDir::separator() + QString::fromUtf8("ыыыыыыыыыыыыФф").repeated(14) +
                  QStringLiteral("aaaaaaaaaaaa").repeated(15) +
                  QString::fromUtf8(".txt\n\nСимвол нельзя сохранить в Windows-1251.")
            : QString::fromUtf8(
                  "C:\r\n\\Users\\folder\\Файл_с_буквой_ф\nыыыыыыыыыыыыыыыыыыыыыыыыыФф\n"
                  "аааааааааааааааааааааааааа.txt\n1234567890\nааааааааа\n\n"
                  "Символ нельзя сохранить в Windows-1251.");
    QTimer::singleShot(0, &dialog, [&] {
        finishAppearance(dialog);
        const auto cancel = qScopeGuard([&] { QTest::keyClick(&dialog, Qt::Key_Escape); });
        QTest::qWait(30);
        auto* card = dialog.findChild<QWidget*>(QStringLiteral("inAppMessageCard"));
        auto* message = dialog.findChild<QLabel*>(QStringLiteral("inAppMessageText"));
        QVERIFY(card && message);
        const QImage cardImage = card->grab().toImage();
        const qreal dpr = cardImage.devicePixelRatio();
        const QPoint origin = message->mapTo(card, QPoint());
        const QImage messageImage =
            cardImage.copy(qRound(origin.x() * dpr), qRound(origin.y() * dpr),
                           qRound(message->width() * dpr), qRound(message->height() * dpr));
        const auto rows = textRows(messageImage, appearance.card.background, qRound(3 * dpr));
        const auto lines = wrappedLines(text, message->font(), message->width());
        QCOMPARE(rows.size(), lines.size());
        if (wrappedPath) {
            QVERIFY(rows.size() >= 5);
        } else {
            QCOMPARE(rows.size(), 7);
        }
        QVERIFY(cardImage.save(outputPath(QStringLiteral("message-line-spacing-%1.png")
                                              .arg(QString::fromLatin1(QTest::currentDataTag())))));
        const auto capitals =
            fontInkRows(message->font(), QStringLiteral("H\u041d0123456789"), dpr);
        for (qsizetype line = 1; line < rows.size(); ++line) {
            const auto previous = fontInkRows(message->font(), lines[line - 1], dpr);
            const auto current = fontInkRows(message->font(), lines[line], dpr);
            const int capitalTop = rows[line].first - current.first + capitals.first;
            const int previousCapitalBottom =
                rows[line - 1].second - previous.second + capitals.second;
            // Проверяем готовый снимок и реальные формы букв, а не отступы виджетов.
            QCOMPARE(capitalTop - previousCapitalBottom - 1, qRound(10 * dpr));
            if (!wrappedPath && line == 5) {
                QVERIFY(rows[line].first - previousCapitalBottom - 1 > qRound(10 * dpr));
            }
        }
        QCOMPARE(message->text(), text);
    });
    (void)dialog.exec(messageKindName(kind), text, {{QString::fromUtf8("ОК"), 0}}, 0, 0);
}

void MessageAppearanceTests::cardBorderHasUniformThickness_data() {
    QTest::addColumn<int>("kindIndex");
    QTest::addColumn<int>("borderWidth");
    QTest::addColumn<int>("radius");
    for (int kind = 0; kind < static_cast<int>(MessageKind::Count); ++kind) {
        for (const int width : {1, 6}) {
            const QByteArray name = QByteArray::number(kind) + '-' + QByteArray::number(width);
            QTest::newRow(name.constData()) << kind << width << (width == 1 ? 12 : 28);
        }
    }
}

void MessageAppearanceTests::cardBorderHasUniformThickness() {
    QFETCH(int, kindIndex);
    QFETCH(int, borderWidth);
    QFETCH(int, radius);
    const auto kind = static_cast<MessageKind>(kindIndex);
    auto appearance = messageAppearance(*qApp, kind);
    appearance.card.background = Qt::white;
    // Разница синего и красного выделяет рамку из серой тени и белого фона.
    appearance.card.borderColor = QColor(30, 80, 160);
    appearance.card.borderWidth = borderWidth;
    appearance.card.radius = radius;
    setMessageAppearance(*qApp, kind, appearance);
    QWidget window;
    window.resize(1100, 900);
    window.setAutoFillBackground(true);
    QPalette palette = window.palette();
    palette.setColor(QPalette::Window, Qt::white);
    window.setPalette(palette);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    InAppMessageDialog dialog(&window);
    dialog.setKind(kind);
    QTimer::singleShot(0, &dialog, [&] {
        finishAppearance(dialog);
        const auto cancel = qScopeGuard([&] { QTest::keyClick(&dialog, Qt::Key_Escape); });
        QTest::qWait(30);
        auto* card = dialog.findChild<QWidget*>(QStringLiteral("inAppMessageCard"));
        QVERIFY(card);
        const QImage image = card->grab().toImage();
        const qreal dpr = image.devicePixelRatio();
        QVERIFY(image.save(outputPath(QStringLiteral("message-border-%1.png")
                                          .arg(QString::fromLatin1(QTest::currentDataTag())))));
        const auto coverage = [&](const QPointF& point) {
            const qreal x = point.x() * dpr - 0.5;
            const qreal y = point.y() * dpr - 0.5;
            const int left = qFloor(x);
            const int top = qFloor(y);
            const auto pixel = [&](const int column, const int row) {
                const QColor color = image.pixelColor(std::clamp(column, 0, image.width() - 1),
                                                      std::clamp(row, 0, image.height() - 1));
                return (color.blue() - color.red()) * color.alphaF() / 130.0;
            };
            const qreal upper =
                pixel(left, top) * (1 - x + left) + pixel(left + 1, top) * (x - left);
            const qreal lower =
                pixel(left, top + 1) * (1 - x + left) + pixel(left + 1, top + 1) * (x - left);
            return upper * (1 - y + top) + lower * (y - top);
        };
        const qreal extent = appearance.card.shadowWidth;
        constexpr qreal step = 0.125;
        constexpr qreal halfPi = 1.5707963267948966;
        for (int corner = 0; corner < 4; ++corner) {
            const bool right = corner % 2 != 0;
            const bool bottom = corner / 2 != 0;
            const QPointF center(right ? card->width() - extent - radius : extent + radius,
                                 bottom ? card->height() - extent - radius : extent + radius);
            for (int angle = 0; angle <= 4; ++angle) {
                const qreal radians = angle * halfPi / 4;
                const QPointF normal((right ? 1 : -1) * std::cos(radians),
                                     (bottom ? 1 : -1) * std::sin(radians));
                const QPointF middle = center + normal * (radius - borderWidth / 2.0);
                qreal thickness = 0;
                qreal moment = 0;
                for (qreal offset = -borderWidth - 2; offset <= borderWidth + 2; offset += step) {
                    const qreal weight = coverage(middle + normal * offset) * step;
                    thickness += weight;
                    moment += offset * weight;
                }
                const QString detail = QStringLiteral("corner=%1 angle=%2 width=%3 center=%4")
                                           .arg(corner)
                                           .arg(angle)
                                           .arg(thickness)
                                           .arg(moment / thickness);
                // Сглаживание распределяет цвет по соседним пикселям. Проверяем всю
                // толщину поперёк рамки и её центр, а не яркость одного пикселя на дуге.
                QVERIFY2(std::abs(thickness - borderWidth) < 0.16, qPrintable(detail));
                QVERIFY2(std::abs(moment / thickness) < 0.12, qPrintable(detail));
            }
        }
    });
    (void)dialog.exec(messageKindName(kind), QString::fromUtf8("Проверка рамки."),
                      {{QString::fromUtf8("ОК"), 0}}, 0, 0);
}

void MessageAppearanceTests::buttonsHaveRequestedEdgeInsets_data() {
    QTest::addColumn<int>("kindIndex");
    QTest::addColumn<int>("profile");
    for (int kind = 0; kind < static_cast<int>(MessageKind::Count); ++kind) {
        for (const int profile : {0, 1, 2}) {
            const QByteArray name = QByteArray::number(kind) + '-' + QByteArray::number(profile);
            QTest::newRow(name.constData()) << kind << profile;
        }
    }
    QTest::newRow("narrow-unsaved") << static_cast<int>(MessageKind::UnsavedChanges) << 3;
}

void MessageAppearanceTests::buttonsHaveRequestedEdgeInsets() {
    QFETCH(int, kindIndex);
    QFETCH(int, profile);
    const auto kind = static_cast<MessageKind>(kindIndex);
    auto appearance = messageAppearance(*qApp, kind);
    const QColor buttonColor(35, 100, 180);
    const QColor borderColor(200, 70, 40);
    if (profile == 1) {
        appearance.card.borderWidth = 6;
    } else if (profile == 2) {
        appearance.card.borderEnabled = false;
        appearance.card.shadowEnabled = false;
    }
    if (profile == 3) {
        appearance.buttonsFont.font.setPixelSize(22);
    }
    int shadow = 2;
    for (auto it = appearance.buttons.begin(); it != appearance.buttons.end(); ++it) {
        it->surface.background = buttonColor;
        it->hoverColor = buttonColor;
        it->surface.borderEnabled = profile != 0;
        it->surface.borderColor = borderColor;
        it->surface.borderWidth = 2;
        it->surface.shadowEnabled = profile != 0;
        it->surface.shadowWidth = shadow;
        shadow += 2;
    }
    setMessageAppearance(*qApp, kind, appearance);
    MainWindow window;
    window.addUntitledDocument();
    window.resize(profile == 3 ? 320 : 1100, 900);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    InAppMessageDialog dialog(&window);
    dialog.setKind(kind);
    QTimer::singleShot(0, &dialog, [&] {
        finishAppearance(dialog);
        const auto cancel = qScopeGuard([&] { QTest::keyClick(&dialog, Qt::Key_Escape); });
        QTest::qWait(30);
        auto* card = dialog.findChild<QWidget*>(QStringLiteral("inAppMessageCard"));
        QVERIFY(card != nullptr);
        const QImage image = card->grab().toImage();
        const qreal dpr = image.devicePixelRatio();
        int left = image.width();
        int top = image.height();
        int right = -1;
        int bottom = -1;
        for (int y = 0; y < image.height(); ++y) {
            for (int x = 0; x < image.width(); ++x) {
                const QColor pixel = image.pixelColor(x, y);
                // Фон, тень и текст серые. Цветовая разность сохраняет и сглаженные края кнопок.
                if (pixel.red() != pixel.blue()) {
                    left = std::min(left, x);
                    right = std::max(right, x);
                    top = std::min(top, y);
                    bottom = std::max(bottom, y);
                }
            }
        }
        QVERIFY(right >= left && bottom >= top);
        const int extent = appearance.card.shadowEnabled ? appearance.card.shadowWidth : 0;
        const int border = appearance.card.borderEnabled ? appearance.card.borderWidth : 0;
        QRect buttonBounds;
        const auto buttons = card->findChildren<QAbstractButton*>();
        for (const QAbstractButton* button : buttons) {
            buttonBounds |= QRect(button->mapTo(card, QPoint()), button->size());
        }
        const int inset = extent + border;
        QCOMPARE(buttonBounds.left() - inset, 20);
        QCOMPARE(card->width() - inset - buttonBounds.right() - 1, 20);
        QCOMPARE(card->height() - inset - buttonBounds.bottom() - 1, 20);
        QVERIFY(image.save(outputPath(QStringLiteral("message-button-insets-%1.png")
                                          .arg(QString::fromLatin1(QTest::currentDataTag())))));
        // Привязываем обе границы к сетке, вместо округления одного расстояния между ними.
        QCOMPARE(left, qRound(buttonBounds.left() * dpr));
        QCOMPARE(right + 1, qRound((buttonBounds.right() + 1) * dpr));
        QCOMPARE(bottom + 1, qRound((buttonBounds.bottom() + 1) * dpr));
        if (profile == 3) {
            QVERIFY(buttons.size() >= 2);
            QVERIFY(buttons.last()->mapTo(card, QPoint()).y() >
                    buttons.first()->mapTo(card, QPoint()).y());
        }
    });
    if (kind == MessageKind::UnsavedChanges) {
        (void)dialog.exec(messageKindName(kind), QString::fromUtf8("Сохранить изменения?"),
                          {{QString::fromUtf8("Сохранить"), 0},
                           {QString::fromUtf8("Не сохранять"), 1},
                           {QString::fromUtf8("Отмена"), 2}},
                          0, 2);
    } else {
        (void)dialog.exec(messageKindName(kind), QString::fromUtf8("Сообщение."),
                          {{QString::fromUtf8("ОК"), 0}}, 0, 0);
    }
}

void MessageAppearanceTests::messageSelectionPreservesPlainText() {
    const QString text = QString::fromUtf8("<b>Название & путь</b>\nВторая строка сообщения.");
    QWidget window;
    window.resize(900, 520);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    InAppMessageDialog dialog(&window);
    QTimer::singleShot(0, &dialog, [&] {
        finishAppearance(dialog);
        const auto cancel = qScopeGuard([&] { QTest::keyClick(&dialog, Qt::Key_Escape); });
        auto* message = dialog.findChild<QLabel*>(QStringLiteral("inAppMessageText"));
        QVERIFY(message != nullptr);
        QCOMPARE(message->textFormat(), Qt::PlainText);
        message->setSelection(0, static_cast<int>(text.size()));
        QCOMPARE(message->selectedText().replace(QChar::ParagraphSeparator, QChar::LineFeed), text);
        message->setSelection(0, 0);
        QTest::mousePress(message, Qt::LeftButton, Qt::NoModifier, QPoint(1, 1));
        const QPoint last(message->width() - 1, message->height() - 1);
        QMouseEvent drag(QEvent::MouseMove, last, message->mapToGlobal(last), Qt::NoButton,
                         Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(message, &drag);
        QTest::mouseRelease(message, Qt::LeftButton, Qt::NoModifier,
                            QPoint(message->width() - 1, message->height() - 1));
        QCOMPARE(message->selectedText().replace(QChar::ParagraphSeparator, QChar::LineFeed), text);
    });
    QCOMPARE(
        dialog.exec(QString::fromUtf8("Обычный текст"), text, {{QString::fromUtf8("ОК"), 0}}, 0, 0),
        0);
}

void MessageAppearanceTests::individualButtonsAndFonts() {
    auto value = messageAppearance(*qApp, MessageKind::UnsavedChanges);
    value.title.font.setPixelSize(29);
    value.message.font.setPixelSize(21);
    value.buttonsFont.font.setPixelSize(18);
    const QList<QColor> colors{QColor(Qt::red), QColor(Qt::green), QColor(Qt::blue)};
    for (int index = 0; index < 3; ++index) {
        auto& surface = value.buttons[index].surface;
        surface.background = colors[index];
        surface.radius = 0;
        surface.borderEnabled = true;
        surface.borderWidth = 3;
        surface.borderColor = QColor(Qt::yellow);
        surface.shadowEnabled = true;
        surface.shadowWidth = 6;
        surface.shadowIntensity = 60;
    }
    setMessageAppearance(*qApp, MessageKind::UnsavedChanges, value);
    PatternWindow window;
    window.resize(1100, 650);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    InAppMessageDialog dialog(&window);
    QTimer::singleShot(0, &dialog, [&] {
        finishAppearance(dialog);
        const auto cancel = qScopeGuard([&] { QTest::keyClick(&dialog, Qt::Key_Escape); });
        for (int index = 0; index < 3; ++index) {
            auto* button = dialog.findChild<QAbstractButton*>(
                QStringLiteral("inAppMessageButton%1").arg(index));
            QVERIFY(button != nullptr);
            QCOMPARE(button->font().pixelSize(), 18);
            const QImage image = button->grab().toImage();
            QCOMPARE(image.pixelColor(15, button->height() / 2), colors[index]);
            QCOMPARE(image.pixelColor(1, button->height() / 2), QColor(Qt::yellow));
            auto* card = dialog.findChild<QWidget*>(QStringLiteral("inAppMessageCard"));
            QVERIFY(card != nullptr);
            const QImage cardImage = card->grab().toImage();
            const QPoint shadow = button->mapTo(card, QPoint(-3, button->height() / 2));
            QVERIFY(cardImage.pixelColor(shadow) != value.card.background);
        }
        QVERIFY(
            window.grab().save(outputPath(QStringLiteral("message-custom-buttons-preview.png"))));
    });
    QCOMPARE(dialog.exec(QString::fromUtf8("Несохранённые изменения"),
                         QString::fromUtf8("Сохранить изменения в файле «Заметка.txt»?"),
                         {{QString::fromUtf8("Сохранить"), 0},
                          {QString::fromUtf8("Не сохранять"), 1},
                          {QString::fromUtf8("Отмена"), 2}},
                         0, 2),
             2);
}

void MessageAppearanceTests::backdropEffects_data() {
    QTest::addColumn<bool>("dim");
    QTest::addColumn<bool>("blur");
    QTest::newRow("none") << false << false;
    QTest::newRow("dim") << true << false;
    QTest::newRow("blur") << false << true;
    QTest::newRow("both") << true << true;
}

void MessageAppearanceTests::backdropEffects() {
    QFETCH(bool, dim);
    QFETCH(bool, blur);
    auto value = messageAppearance(*qApp, MessageKind::UnsavedChanges);
    value.card.shadowEnabled = false;
    value.card.borderEnabled = false;
    value.card.radius = 0;
    setMessageAppearance(*qApp, MessageKind::UnsavedChanges, value);
    PatternWindow window;
    window.resize(900, 540);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    const QImage original = window.grab().toImage();
    InAppMessageDialog dialog(&window);
    QTimer::singleShot(0, &dialog, [&] {
        finishAppearance(dialog);
        const auto cancel = qScopeGuard([&] { QTest::keyClick(&dialog, Qt::Key_Escape); });
        auto* card = dialog.findChild<QWidget*>(QStringLiteral("inAppMessageCard"));
        QVERIFY(card != nullptr);
        const QImage sharpCard = card->grab().toImage();
        value.backdrop.dimEnabled = dim;
        value.backdrop.dimColor = QColor(40, 80, 120);
        value.backdrop.dimIntensity = 50;
        value.backdrop.blurEnabled = blur;
        value.backdrop.blurRadius = 12;
        value.backdrop.blurTintColor = QColor(180, 40, 20);
        value.backdrop.blurTintIntensity = 40;
        setMessageAppearance(*qApp, MessageKind::UnsavedChanges, value);
        QTest::qWait(40);
        const QImage affected = window.grab().toImage();
        QCOMPARE(card->grab().toImage(), sharpCard);
        if (blur) {
            QVERIFY(contrast(affected) < contrast(original) / 2);
            if (!dim) {
                QVERIFY(affected.pixelColor(20, 80).red() > affected.pixelColor(20, 80).blue());
            }
        } else if (dim) {
            const QColor color = affected.pixelColor(20, 80);
            QVERIFY(std::abs(color.red() - 145) <= 1);
            QVERIFY(std::abs(color.green() - 165) <= 1);
            QVERIFY(std::abs(color.blue() - 185) <= 1);
        } else {
            QCOMPARE(affected.copy(0, 0, 120, 120), original.copy(0, 0, 120, 120));
        }
        if (blur && dim) {
            QVERIFY(window.grab().save(outputPath(QStringLiteral("message-backdrop-preview.png"))));
        }
        window.resize(1050, 600);
        QTest::qWait(40);
        QVERIFY(window.rect().contains(card->geometry()));
        QCOMPARE(card->geometry().center(), window.rect().center());
        if (blur) {
            QVERIFY(contrast(window.grab().toImage()) < contrast(original) / 2);
        }
        value.backdrop.dimEnabled = false;
        value.backdrop.blurEnabled = false;
        setMessageAppearance(*qApp, MessageKind::UnsavedChanges, value);
        QTest::qWait(40);
        QCOMPARE(contrast(window.grab().toImage()), contrast(original));
    });
    QCOMPARE(dialog.exec(QString::fromUtf8("Чёткая карточка"),
                         QString::fromUtf8("Размытие и затемнение применяются только к фону."),
                         {{QString::fromUtf8("Отмена"), 0}}, 0, 0),
             0);
    QCOMPARE(contrast(window.grab().toImage()), contrast(original));
}

void MessageAppearanceTests::appearanceIsSmoothAndStops() {
    auto value = messageAppearance(*qApp, MessageKind::UnsavedChanges);
    value.backdrop.dimEnabled = true;
    value.backdrop.dimColor = Qt::black;
    value.backdrop.dimIntensity = 50;
    value.backdrop.blurEnabled = true;
    value.backdrop.blurRadius = 12;
    setMessageAppearance(*qApp, MessageKind::UnsavedChanges, value);
    PatternWindow window;
    window.resize(900, 540);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    const QImage original = window.grab().toImage();
    InAppMessageDialog dialog(&window);
    QTimer::singleShot(0, &dialog, [&] {
        const auto cancel = qScopeGuard([&] { QTest::keyClick(&dialog, Qt::Key_Escape); });
        auto* animation =
            dialog.findChild<QVariantAnimation*>(QStringLiteral("inAppMessageAppearanceAnimation"));
        auto* card = dialog.findChild<QWidget*>(QStringLiteral("inAppMessageCard"));
        QVERIFY(animation && card);
        auto* opacity = qobject_cast<QGraphicsOpacityEffect*>(card->graphicsEffect());
        QVERIFY(opacity);
        QCOMPARE(animation->state(), QAbstractAnimation::Running);
        QCOMPARE(animation->duration(), 100);
        animation->pause();
        animation->setCurrentTime(0);
        QCOMPARE(opacity->opacity(), 0.0);
        QCOMPARE(window.grab().toImage().copy(0, 0, 120, 120), original.copy(0, 0, 120, 120));
        animation->setCurrentTime(animation->duration() / 2);
        QVERIFY(opacity->opacity() > 0.0 && opacity->opacity() < 1.0);
        const QImage midway = window.grab().toImage();
        QVERIFY(contrast(midway) < contrast(original));
        QVERIFY(midway.save(outputPath(QStringLiteral("message-appearance-midway.png"))));
        animation->resume();
        animation->setCurrentTime(animation->duration());
        QCOMPARE(animation->state(), QAbstractAnimation::Stopped);
        QVERIFY(!opacity->isEnabled());
        const QImage completed = window.grab().toImage();
        QVERIFY(contrast(completed) < contrast(midway));
        QVERIFY(completed.save(outputPath(QStringLiteral("message-appearance-completed.png"))));
        const auto* title = dialog.findChild<QLabel*>(QStringLiteral("inAppMessageTitle"));
        QVERIFY(title && title->isVisible());
        QTest::qWait(30);
        QCOMPARE(window.grab().toImage(), completed);
    });
    QCOMPARE(dialog.exec(QString::fromUtf8("Плавное появление"),
                         QString::fromUtf8("Карточка остаётся чёткой, а фон меняется плавно."),
                         {{QString::fromUtf8("ОК"), 0}}, 0, 0),
             0);
    QCOMPARE(window.grab().toImage(), original);
}

void MessageAppearanceTests::appearanceCanBeCancelledAndRepeated() {
    QWidget window;
    window.resize(900, 540);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    InAppMessageDialog dialog(&window);
    for (int attempt = 0; attempt < 2; ++attempt) {
        QTimer::singleShot(0, &dialog, [&] {
            const auto cancel = qScopeGuard([&] { QTest::keyClick(&dialog, Qt::Key_Escape); });
            auto* animation = dialog.findChild<QVariantAnimation*>(
                QStringLiteral("inAppMessageAppearanceAnimation"));
            QVERIFY(animation);
            QCOMPARE(animation->state(), QAbstractAnimation::Running);
            QVERIFY(animation->currentTime() < animation->duration());
            QTest::keyClick(&dialog, Qt::Key_Escape);
        });
        QCOMPARE(dialog.exec(QString::fromUtf8("Отмена"), QString::fromUtf8("Повторный показ."),
                             {{QString::fromUtf8("ОК"), 1}}, 1, 0),
                 0);
        QVERIFY(!dialog.isVisible());
        auto* animation =
            dialog.findChild<QVariantAnimation*>(QStringLiteral("inAppMessageAppearanceAnimation"));
        QVERIFY(animation);
        QCOMPARE(animation->state(), QAbstractAnimation::Stopped);
    }
}

void MessageAppearanceTests::disappearanceKeepsFirstChoice_data() {
    QTest::addColumn<bool>("early");
    QTest::newRow("after-appearance") << false;
    QTest::newRow("during-appearance") << true;
}

void MessageAppearanceTests::disappearanceKeepsFirstChoice() {
    QFETCH(bool, early);
    auto value = messageAppearance(*qApp, MessageKind::UnsavedChanges);
    value.backdrop.dimEnabled = true;
    value.backdrop.dimColor = Qt::black;
    value.backdrop.dimIntensity = 50;
    value.backdrop.blurEnabled = true;
    value.backdrop.blurRadius = 12;
    setMessageAppearance(*qApp, MessageKind::UnsavedChanges, value);
    PatternWindow window;
    window.resize(900, 540);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    const QImage original = window.grab().toImage();
    InAppMessageDialog dialog(&window);
    bool checked = false;
    QTimer::singleShot(0, &dialog, [&] {
        const auto cancel = qScopeGuard([&] {
            QTest::keyClick(&dialog, Qt::Key_Escape);
            auto* pending = dialog.findChild<QVariantAnimation*>(
                QStringLiteral("inAppMessageAppearanceAnimation"));
            if (pending && pending->state() == QAbstractAnimation::Paused) {
                pending->resume();
            }
        });
        auto* animation =
            dialog.findChild<QVariantAnimation*>(QStringLiteral("inAppMessageAppearanceAnimation"));
        QVERIFY(animation);
        animation->setCurrentTime(early ? 40 : animation->duration());
        const qreal visibleOpacity = animation->currentValue().toReal();
        const QImage visible = window.grab().toImage();
        auto* accept = dialog.findChild<QAbstractButton*>(QStringLiteral("inAppMessageButton1"));
        QVERIFY(accept);
        QTest::mouseClick(accept, Qt::LeftButton);
        QVERIFY(dialog.isVisible());
        QCOMPARE(animation->duration(), 100);
        QCOMPARE(animation->state(), QAbstractAnimation::Running);
        QCOMPARE(animation->startValue().toReal(), visibleOpacity);
        QCOMPARE(animation->endValue().toReal(), 0.0);
        animation->pause();
        animation->setCurrentTime(50);
        QVERIFY(animation->currentValue().toReal() > 0.0);
        QVERIFY(animation->currentValue().toReal() < visibleOpacity);
        const QImage midway = window.grab().toImage();
        QVERIFY(contrast(midway) > contrast(visible));
        QVERIFY(contrast(midway) < contrast(original));
        QVERIFY(midway.save(outputPath(QStringLiteral("message-disappearance-%1.png").arg(early))));
        // Повторная отмена во время исчезновения не должна заменять уже выбранный ответ.
        QTest::keyClick(&dialog, Qt::Key_Escape);
        QCOMPARE(animation->currentTime(), 50);
        animation->resume();
        animation->setCurrentTime(animation->duration());
        QVERIFY(!dialog.isVisible());
        QCOMPARE(window.grab().toImage(), original);
        checked = true;
    });
    QCOMPARE(dialog.exec(QString::fromUtf8("Исчезновение"), QString::fromUtf8("Выберите ответ."),
                         {{QString::fromUtf8("ОК"), 1}, {QString::fromUtf8("Отмена"), 0}}, 1, 0),
             1);
    QVERIFY(checked);
}

void MessageAppearanceTests::largeFontsRemainAccessible() {
    auto value = messageAppearance(*qApp, MessageKind::UnsavedChanges);
    value.title.font.setPixelSize(60);
    value.message.font.setPixelSize(60);
    value.buttonsFont.font.setPixelSize(60);
    setMessageAppearance(*qApp, MessageKind::UnsavedChanges, value);
    QWidget window;
    window.resize(360, 300);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    InAppMessageDialog dialog(&window);
    QTimer::singleShot(0, &dialog, [&] {
        finishAppearance(dialog);
        const auto cancel = qScopeGuard([&] { QTest::keyClick(&dialog, Qt::Key_Escape); });
        auto* area = dialog.findChild<QScrollArea*>(QStringLiteral("inAppMessageCardScrollArea"));
        QVERIFY(area != nullptr);
        QVERIFY(area->verticalScrollBar()->maximum() > 0);
        auto* messageArea =
            dialog.findChild<QScrollArea*>(QStringLiteral("inAppMessageScrollArea"));
        auto* message = dialog.findChild<QLabel*>(QStringLiteral("inAppMessageText"));
        QVERIFY(messageArea && message);
        QImage messageImage = message->grab().toImage();
        for (int y = 0; y < messageImage.height(); ++y) {
            for (int x = 0; x < messageImage.width(); ++x) {
                const QColor color = messageImage.pixelColor(x, y);
                messageImage.setPixelColor(
                    x, y, color.alpha() > 0 && qGray(color.rgb()) < 200 ? Qt::black : Qt::white);
            }
        }
        const auto rows = textRows(messageImage, Qt::white);
        QVERIFY(!rows.isEmpty());
        QVERIFY2(
            qRound(messageArea->viewport()->height() * message->devicePixelRatioF()) >=
                rows.first().second - rows.first().first + 1,
            qPrintable(QStringLiteral("viewport=%1, line=%2, body=%3x%4, content=%5x%6, minimum=%7")
                           .arg(messageArea->viewport()->height())
                           .arg(rows.first().second - rows.first().first + 1)
                           .arg(message->width())
                           .arg(message->height())
                           .arg(area->widget()->width())
                           .arg(area->widget()->height())
                           .arg(area->widget()->minimumHeight())));
        QTest::keyClick(QApplication::focusWidget(), Qt::Key_Backtab);
        QCOMPARE(QApplication::focusWidget()->objectName(), QStringLiteral("inAppMessageButton2"));
        QVERIFY(area->verticalScrollBar()->value() > 0);
        QTest::keyClick(QApplication::focusWidget(), Qt::Key_Return);
    });
    QCOMPARE(dialog.exec(QString::fromUtf8("Несохранённые изменения"),
                         QString::fromUtf8("Сохранить изменения?"),
                         {{QString::fromUtf8("Сохранить"), 0},
                          {QString::fromUtf8("Не сохранять"), 1},
                          {QString::fromUtf8("Отмена"), 2}},
                         0, 2),
             2);
}

void MessageAppearanceTests::settingsEditOnlySelectedMessageAndButton() {
    MessageAppearancePage dialog;
    dialog.show();
    QVERIFY(QTest::qWaitForWindowExposed(&dialog));
    auto* kinds = dialog.findChild<QComboBox*>(QStringLiteral("messageKindComboBox"));
    auto* buttons = dialog.findChild<QComboBox*>(QStringLiteral("messageButtonComboBox"));
    auto* cardRadius = dialog.findChild<QSpinBox*>(QStringLiteral("messageCardRadiusSpinBox"));
    auto* buttonRadius = dialog.findChild<QSpinBox*>(QStringLiteral("messageButtonRadiusSpinBox"));
    QVERIFY(kinds && buttons && cardRadius && buttonRadius);
    QCOMPARE(kinds->count(), static_cast<int>(MessageKind::Count));
    kinds->setCurrentIndex(kinds->findData(static_cast<int>(MessageKind::UnsavedChanges)));
    cardRadius->setValue(23);
    QCOMPARE(messageAppearance(*qApp, MessageKind::UnsavedChanges).card.radius, 23);
    QCOMPARE(messageAppearance(*qApp, MessageKind::SaveError).card.radius, 12);
    buttons->setCurrentIndex(buttons->findData(1));
    buttonRadius->setValue(17);
    buttons->setCurrentIndex(buttons->findData(0));
    QCOMPARE(buttonRadius->value(), 9);
    QCOMPARE(messageAppearance(*qApp, MessageKind::UnsavedChanges).buttons[1].surface.radius, 17);
    kinds->setCurrentIndex(kinds->findData(static_cast<int>(MessageKind::SaveError)));
    QCOMPARE(cardRadius->value(), 12);
    auto* tabs = dialog.findChild<QTabWidget*>(QStringLiteral("messageAppearanceTabs"));
    QVERIFY(tabs != nullptr);
    tabs->setCurrentIndex(0);
    auto* background =
        dialog.findChild<QPushButton*>(QStringLiteral("messageCardBackgroundColorButton"));
    QVERIFY(background != nullptr);
    QTimer::singleShot(0, &dialog, [&] {
        auto* picker = notex::test::activeSettingsEditor<notex::ui::SettingsColorEditor>();
        const auto close = qScopeGuard([&] {
            if (picker && picker->isVisible()) {
                notex::test::closeSettingsEditor(picker);
            }
        });
        QVERIFY(picker != nullptr);

        QVERIFY(!picker->isWindow());

        QVERIFY(!picker->isWindow());
        picker->setCurrentColor(QColor(Qt::cyan));
        notex::test::applySettingsEditor(picker, true);
    });
    QVERIFY(notex::test::openAdvancedSettingsColor(background));
    QCoreApplication::processEvents();
    QCOMPARE(messageAppearance(*qApp, MessageKind::SaveError).card.background, QColor(Qt::cyan));
    QCOMPARE(messageAppearance(*qApp, MessageKind::UnsavedChanges).card.radius, 23);
    tabs->setCurrentIndex(1);
    auto* titleFont = dialog.findChild<QPushButton*>(QStringLiteral("messageTitleFontButton"));
    QVERIFY(titleFont != nullptr);
    QTimer::singleShot(0, &dialog, [&] {
        auto* picker = notex::test::activeSettingsEditor<notex::ui::LogicalPixelFontEditor>();
        const auto close = qScopeGuard([&] {
            if (picker && picker->isVisible()) {
                notex::test::closeSettingsEditor(picker);
            }
        });
        QVERIFY(picker != nullptr);
        QFont selected = picker->currentFont();
        selected.setPixelSize(27);
        picker->setCurrentFont(selected);
        picker->setCurrentColor(QColor(Qt::magenta));
        notex::test::applySettingsEditor(picker, true);
    });
    titleFont->click();
    QCoreApplication::processEvents();
    QCOMPARE(messageAppearance(*qApp, MessageKind::SaveError).title.font.pixelSize(), 27);
    QCOMPARE(messageAppearance(*qApp, MessageKind::SaveError).title.color, QColor(Qt::magenta));
    QCOMPARE(messageAppearance(*qApp, MessageKind::SaveError).message.font.pixelSize(), 14);
    auto* reset = dialog.findChild<QPushButton*>(QStringLiteral("messageResetButton"));
    QVERIFY(reset != nullptr);
    reset->click();
    QCoreApplication::processEvents();
    QCOMPARE(messageAppearance(*qApp, MessageKind::SaveError).card.background,
             QColor(QStringLiteral("#f5f5f5")));
    QCOMPARE(messageAppearance(*qApp, MessageKind::UnsavedChanges).card.radius, 23);
    tabs->setCurrentIndex(0);
    QVERIFY(dialog.grab().save(outputPath(QStringLiteral("message-settings-preview.png"))));
}

void MessageAppearanceTests::settingsPreviewDoesNotPerformActions() {
    MainWindow window;
    auto* document = window.addUntitledDocument();
    document->editor()->setPlainText(QStringLiteral("unsaved text"));
    document->setModified(true);
    QSignalSpy saveSpy(&window, &MainWindow::saveRequested);
    MessageAppearancePage dialog(&window);
    window.show();
    dialog.show();
    QVERIFY(QTest::qWaitForWindowExposed(&dialog));
    QTimer::singleShot(0, &dialog, [&] {
        auto* preview = dialog.window()->findChild<InAppMessageDialog*>(
            QStringLiteral("messageAppearancePreview"));
        const auto close = qScopeGuard([&] {
            if (preview && preview->isVisible()) {
                QTest::keyClick(preview, Qt::Key_Escape);
            }
        });
        QVERIFY(preview != nullptr);
        auto* save = preview->findChild<QAbstractButton*>(QStringLiteral("inAppMessageButton0"));
        QVERIFY(save != nullptr);
        QTest::mouseClick(save, Qt::LeftButton);
    });
    dialog.findChild<QPushButton*>(QStringLiteral("messagePreviewButton"))->click();
    QCoreApplication::processEvents();
    QCOMPARE(saveSpy.count(), 0);
    QCOMPARE(window.documentText(), QStringLiteral("unsaved text"));
    QVERIFY(document->isModified());
}

void MessageAppearanceTests::changeListIncludesOnlyCurrentDifferences() {
    QVERIFY(messageAppearanceChanges(*qApp).value(QStringLiteral("messages")).toObject().isEmpty());
    auto value = messageAppearance(*qApp, MessageKind::UnsavedChanges);
    const auto defaultTitleFont = value.title.font;
    value.card.radius = 27;
    value.card.background = QColor(12, 34, 56, 128);
    value.title.font.setFamilies({QStringLiteral("Consolas")});
    value.title.font.setPixelSize(29);
    value.title.font.setWeight(QFont::Bold);
    value.title.font.setStyle(QFont::StyleItalic);
    value.title.font.setHintingPreference(QFont::PreferNoHinting);
    value.title.font.setVariableAxis(QFont::Tag("opsz"), 10.5F);
    value.title.font.setVariableAxis(QFont::Tag("wght"), 700.0F);
    value.title.font.setFeature(QFont::Tag("liga"), 0);
    value.title.color = QColor(1, 2, 3, 120);
    value.message.font.setPixelSize(21);
    value.buttonsFont.font.setPixelSize(23);
    value.buttons[0].surface.radius = 17;
    value.buttons[0].hoverColor = QColor(21, 22, 23, 34);
    value.buttons[1].surface.borderEnabled = true;
    value.buttons[1].surface.borderWidth = 3;
    value.buttons[2].surface.shadowEnabled = true;
    value.backdrop.dimEnabled = false;
    value.backdrop.dimIntensity = 42;
    value.backdrop.blurEnabled = true;
    value.backdrop.blurRadius = 15;
    value.backdrop.blurTintColor = QColor(13, 14, 15, 230);
    value.backdrop.blurTintIntensity = 37;
    setMessageAppearance(*qApp, MessageKind::UnsavedChanges, value);
    const auto report = messageAppearanceChanges(*qApp);
    QCOMPARE(report.value(QStringLiteral("format")).toString(),
             QStringLiteral("NoteX.messageAppearanceChanges"));
    QCOMPARE(report.value(QStringLiteral("version")).toInt(), 1);
    const auto messages = report.value(QStringLiteral("messages")).toObject();
    QCOMPARE(messages.size(), 1);
    const auto unsaved = messages.value(QStringLiteral("unsavedChanges")).toObject();
    QCOMPARE(unsaved.value(QStringLiteral("buttonNames"))
                 .toObject()
                 .value(QStringLiteral("0"))
                 .toString(),
             QString::fromUtf8("Сохранить"));
    const auto changes = unsaved.value(QStringLiteral("changes")).toObject();
    const auto change = [&](const char* name) {
        return changes.value(QLatin1String(name)).toObject();
    };
    QCOMPARE(change("card.radius").value(QStringLiteral("default")).toInt(), 12);
    QCOMPARE(change("card.radius").value(QStringLiteral("current")).toInt(), 27);
    QCOMPARE(change("card.background").value(QStringLiteral("current")).toString(),
             QStringLiteral("#800c2238"));
    QCOMPARE(change("title.font.families").value(QStringLiteral("current")).toArray(),
             QJsonArray::fromStringList({QStringLiteral("Consolas")}));
    QCOMPARE(change("title.font.pixelSize").value(QStringLiteral("current")).toInt(), 29);
    QCOMPARE(change("title.font.weight").value(QStringLiteral("current")).toInt(), 700);
    QCOMPARE(change("title.font.style").value(QStringLiteral("current")).toInt(),
             static_cast<int>(QFont::StyleItalic));
    QCOMPARE(change("title.font.hintingPreference").value(QStringLiteral("current")).toInt(),
             static_cast<int>(QFont::PreferNoHinting));
    const auto defaultOpticalSize =
        change("title.font.variableAxes.opsz").value(QStringLiteral("default"));
    if (defaultTitleFont.isVariableAxisSet(QFont::Tag("opsz")))
        QCOMPARE(defaultOpticalSize.toDouble(), 36.0);
    else
        QVERIFY(defaultOpticalSize.isNull());
    QCOMPARE(change("title.font.variableAxes.opsz").value(QStringLiteral("current")).toDouble(),
             10.5);
    QCOMPARE(change("title.font.variableAxes.wght").value(QStringLiteral("current")).toDouble(),
             700.0);
    QVERIFY(changes.contains(QStringLiteral("title.font.features.liga")));
    QVERIFY(change("title.font.features.liga").value(QStringLiteral("default")).isNull());
    QCOMPARE(change("title.font.features.liga").value(QStringLiteral("current")).toInt(), 0);
    QCOMPARE(change("title.color").value(QStringLiteral("current")).toString(),
             QStringLiteral("#78010203"));
    QCOMPARE(change("message.font.pixelSize").value(QStringLiteral("current")).toInt(), 21);
    QCOMPARE(change("buttonsFont.font.pixelSize").value(QStringLiteral("current")).toInt(), 23);
    QCOMPARE(change("buttons.0.radius").value(QStringLiteral("current")).toInt(), 17);
    QCOMPARE(change("buttons.0.hoverColor").value(QStringLiteral("current")).toString(),
             QStringLiteral("#22151617"));
    QVERIFY(change("buttons.1.borderEnabled").value(QStringLiteral("current")).toBool());
    QCOMPARE(change("buttons.1.borderWidth").value(QStringLiteral("current")).toInt(), 3);
    QVERIFY(change("buttons.2.shadowEnabled").value(QStringLiteral("current")).toBool());
    QVERIFY(!change("backdrop.dimEnabled").value(QStringLiteral("current")).toBool());
    QCOMPARE(change("backdrop.dimIntensity").value(QStringLiteral("current")).toInt(), 42);
    QVERIFY(change("backdrop.blurEnabled").value(QStringLiteral("current")).toBool());
    QCOMPARE(change("backdrop.blurRadius").value(QStringLiteral("current")).toInt(), 15);
    QCOMPARE(change("backdrop.blurTintColor").value(QStringLiteral("current")).toString(),
             QStringLiteral("#e60d0e0f"));
    QCOMPARE(change("backdrop.blurTintIntensity").value(QStringLiteral("current")).toInt(), 37);
    QVERIFY(!changes.contains(QStringLiteral("card.borderWidth")));
    QVERIFY(!changes.contains(QStringLiteral("message.color")));
    // Возврат к стандартному значению удаляет отличие, независимо от истории изменений.
    value.card.radius = 12;
    setMessageAppearance(*qApp, MessageKind::UnsavedChanges, value);
    QVERIFY(!messageAppearanceChanges(*qApp)
                 .value(QStringLiteral("messages"))
                 .toObject()
                 .value(QStringLiteral("unsavedChanges"))
                 .toObject()
                 .value(QStringLiteral("changes"))
                 .toObject()
                 .contains(QStringLiteral("card.radius")));
    auto other = messageAppearance(*qApp, MessageKind::OpenError);
    other.card.radius = 33;
    setMessageAppearance(*qApp, MessageKind::OpenError, other);
    QCOMPARE(messageAppearanceChanges(*qApp).value(QStringLiteral("messages")).toObject().size(),
             2);
    setMessageAppearance(*qApp, MessageKind::UnsavedChanges, defaultMessageAppearance(*qApp));
    const auto remaining =
        messageAppearanceChanges(*qApp).value(QStringLiteral("messages")).toObject();
    QCOMPARE(remaining.size(), 1);
    QVERIFY(remaining.contains(QStringLiteral("openError")));
    setMessageAppearance(*qApp, MessageKind::OpenError, defaultMessageAppearance(*qApp));
    QVERIFY(messageAppearanceChanges(*qApp).value(QStringLiteral("messages")).toObject().isEmpty());
}

void MessageAppearanceTests::changeListIncludesEveryMessage_data() {
    QTest::addColumn<int>("kindIndex");
    QTest::addColumn<QString>("key");
    const QStringList keys{QStringLiteral("unsavedChanges"), QStringLiteral("renameError"),
                           QStringLiteral("encodingError"),  QStringLiteral("openError"),
                           QStringLiteral("saveError"),      QStringLiteral("startupError"),
                           QStringLiteral("newWindowError"), QStringLiteral("openFolderError")};
    QCOMPARE(keys.size(), static_cast<int>(MessageKind::Count));
    for (int index = 0; index < static_cast<int>(MessageKind::Count); ++index) {
        QTest::newRow(keys[index].toLatin1().constData()) << index << keys[index];
    }
}

void MessageAppearanceTests::changeListIncludesEveryMessage() {
    QFETCH(int, kindIndex);
    QFETCH(QString, key);
    const auto kind = static_cast<MessageKind>(kindIndex);
    auto value = messageAppearance(*qApp, kind);
    value.card.radius = 27;
    for (auto it = value.buttons.begin(); it != value.buttons.end(); ++it) {
        it->surface.radius = 17;
    }
    setMessageAppearance(*qApp, kind, value);
    const auto messages =
        messageAppearanceChanges(*qApp).value(QStringLiteral("messages")).toObject();
    QCOMPARE(messages.size(), 1);
    QVERIFY(messages.contains(key));
    const auto changes = messages.value(key).toObject().value(QStringLiteral("changes")).toObject();
    QCOMPARE(changes.size(), value.buttons.size() + 1);
    for (auto it = value.buttons.cbegin(); it != value.buttons.cend(); ++it) {
        const auto radius =
            changes.value(QStringLiteral("buttons.%1.radius").arg(it.key())).toObject();
        QCOMPARE(radius.value(QStringLiteral("default")).toInt(), 9);
        QCOMPARE(radius.value(QStringLiteral("current")).toInt(), 17);
    }
}

void MessageAppearanceTests::settingsShowAndCopyChangeList() {
    auto originalClipboard = std::make_unique<QMimeData>();
    if (const QMimeData* original = QApplication::clipboard()->mimeData()) {
        for (const auto& format : original->formats()) {
            originalClipboard->setData(format, original->data(format));
        }
    }
    const auto restoreClipboard = qScopeGuard([&] {
        const bool idle = notex::test::waitForClipboardIdle();
        QApplication::clipboard()->setMimeData(originalClipboard.release());
        QVERIFY(idle);
    });
    MessageAppearancePage settings;
    settings.show();
    QVERIFY(QTest::qWaitForWindowExposed(&settings));
    auto* radius = settings.findChild<QSpinBox*>(QStringLiteral("messageCardRadiusSpinBox"));
    auto* open = settings.findChild<QPushButton*>(QStringLiteral("messageChangesButton"));
    QVERIFY(radius && open);
    QCOMPARE(open->text(), QString::fromUtf8("Посмотреть список изменений"));
    const int defaultRadius = radius->value();
    for (const int pixels : {defaultRadius + 15, defaultRadius}) {
        radius->setValue(pixels);
        QTimer::singleShot(0, &settings, [&] {
            auto* dialog =
                settings.window()->findChild<QWidget*>(QStringLiteral("settingsChangesPage"));
            const auto close = qScopeGuard([&] {
                if (dialog) {
                    notex::test::closeSettingsEditor(dialog);
                }
            });
            QVERIFY(dialog);
            auto* view = dialog->findChild<QTextEdit*>(QStringLiteral("settingsChangesText"));
            auto* copy =
                dialog->findChild<QPushButton*>(QStringLiteral("settingsChangesCopyButton"));
            QVERIFY(view && copy);
            QVERIFY(view->isReadOnly());
            if (pixels == defaultRadius) {
                auto* empty = dialog->findChild<QLabel*>(QStringLiteral("settingsChangesEmpty"));
                QVERIFY(empty && empty->isVisible());
                QVERIFY(!view->isVisible());
                QVERIFY(!copy->isEnabled());
                QVERIFY(dialog->grab().save(
                    outputPath(QStringLiteral("message-changes-%1.png").arg(pixels))));
                return;
            }
            QJsonParseError error;
            const auto jsonStart = view->toPlainText().indexOf(QLatin1Char('{'));
            QVERIFY(jsonStart > 0);
            QVERIFY(view->toPlainText().left(jsonStart).contains(
                QStringLiteral("сначала уточни нужное значение этого параметра")));
            const QJsonDocument report =
                QJsonDocument::fromJson(view->toPlainText().mid(jsonStart).toUtf8(), &error);
            QCOMPARE(error.error, QJsonParseError::NoError);
            QCOMPARE(report.object(), settingsChanges(*qApp));
            QVERIFY(!report.object().value(QStringLiteral("messages")).toObject().isEmpty());
            QVERIFY(notex::test::waitForClipboardIdle());
            QTest::mouseClick(copy, Qt::LeftButton, Qt::NoModifier, QPoint(), 100);
            QCoreApplication::processEvents();
            QCOMPARE(QApplication::clipboard()->text(), view->toPlainText());
            QTest::qWait(20);
            QVERIFY(dialog->grab().save(
                outputPath(QStringLiteral("message-changes-%1.png").arg(pixels))));
        });
        open->click();
        QCoreApplication::processEvents();
    }
    QVERIFY(settings.grab().save(outputPath(QStringLiteral("message-settings-ui-preview.png"))));
}

void MessageAppearanceTests::uiSettingsDoNotWriteLegacyFiles() {
    QTemporaryDir directory(outputPath(QStringLiteral("message-settings-ui-tests-XXXXXX")));
    QVERIFY(directory.isValid());
    const QString path = directory.filePath(QStringLiteral("NoteX.messages.ini"));
    const QByteArray original("[Messages]\nunsavedChanges=legacy-settings\n");
    QFile legacy(path);
    QVERIFY(legacy.open(QIODevice::WriteOnly));
    QCOMPARE(legacy.write(original), original.size());
    legacy.close();
    // UI хранит живые значения только в QApplication текущего процесса.
    // Оставшиеся старые свойства не включают запись или ошибки загрузки.
    qApp->setProperty("notexMessageSettingsPath", path);
    qApp->setProperty("notexMessageSettingsLoadFailed", true);
    {
        MessageAppearancePage dialog;
        auto* radius = dialog.findChild<QSpinBox*>(QStringLiteral("messageCardRadiusSpinBox"));
        auto* status = dialog.findChild<QLabel*>(QStringLiteral("messageAppearanceStatus"));
        QVERIFY(radius && status);
        QCOMPARE(radius->value(), 12);
        QVERIFY(status->text().contains(QString::fromUtf8("только в текущем запуске")));
        radius->setValue(22);
    }
    QVERIFY(legacy.open(QIODevice::ReadOnly));
    QCOMPARE(legacy.readAll(), original);
    legacy.close();
    const QString missing = directory.filePath(QStringLiteral("new-settings.ini"));
    qApp->setProperty("notexMessageSettingsPath", missing);
    {
        MessageAppearancePage reopened;
        auto* radius = reopened.findChild<QSpinBox*>(QStringLiteral("messageCardRadiusSpinBox"));
        QVERIFY(radius);
        QCOMPARE(radius->value(), 22);
        radius->setValue(30);
    }
    QVERIFY(!QFileInfo::exists(missing));
    QCOMPARE(messageAppearance(*qApp, MessageKind::UnsavedChanges).card.radius, 30);
}

void MessageAppearanceTests::actualMessagesChooseTheirSettings_data() {
    independentMessages_data();
}

void MessageAppearanceTests::actualMessagesChooseTheirSettings() {
    QFETCH(int, kindIndex);
    const auto kind = static_cast<MessageKind>(kindIndex);
    auto value = messageAppearance(*qApp, kind);
    value.title.color = QColor(30, 40 + kindIndex, 170);
    setMessageAppearance(*qApp, kind, value);
    MainWindow window;
    window.addDocument(QStringLiteral("one\ntwo"), QStringLiteral("document.txt"),
                       outputPath(QStringLiteral("document.txt")), notex::core::TextEncoding::Utf8,
                       notex::core::LineEnding::Lf);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    InAppMessageDialog startup;
    if (kind == MessageKind::StartupError) {
        startup.setKind(kind);
    }
    QTimer::singleShot(0, &window, [&] {
        auto* dialog =
            kind == MessageKind::StartupError ? &startup : window.findChild<InAppMessageDialog*>();
        const auto cancel = qScopeGuard([&] {
            if (dialog) {
                QTest::keyClick(dialog, Qt::Key_Escape);
            }
        });
        QVERIFY(dialog != nullptr);
        auto* title = dialog->findChild<QLabel*>(QStringLiteral("inAppMessageTitle"));
        QVERIFY(title != nullptr);
        QCOMPARE(title->palette().color(QPalette::WindowText), value.title.color);
    });
    const notex::core::FileError error{notex::core::FileErrorKind::Open, QStringLiteral("file.txt"),
                                       QStringLiteral("example"), -1};
    switch (kind) {
    case MessageKind::UnsavedChanges:
        (void)window.askAboutUnsavedChanges();
        break;
    case MessageKind::RenameError:
        window.showFileError(FileOperation::Rename, error);
        break;
    case MessageKind::EncodingError: {
        auto encodingError = error;
        encodingError.kind = notex::core::FileErrorKind::Encode;
        window.showFileError(FileOperation::Save, encodingError);
        break;
    }
    case MessageKind::OpenError:
        window.showFileError(FileOperation::Open, error);
        break;
    case MessageKind::SaveError:
        window.showFileError(FileOperation::Save, error);
        break;
    case MessageKind::StartupError:
        (void)startup.exec(QStringLiteral("NoteX"), QStringLiteral("example"),
                           {{QStringLiteral("OK"), 0}}, 0, 0);
        break;
    case MessageKind::NewWindowError:
        window.showNewWindowError();
        break;
    case MessageKind::OpenFolderError:
        window.showFolderOpenError(QStringLiteral("example/folder"));
        break;
    case MessageKind::Count:
        break;
    }
    QCOMPARE(window.documentText(), QStringLiteral("one\ntwo"));
}

QTEST_MAIN(MessageAppearanceTests)
#include "message_appearance_tests.moc"
