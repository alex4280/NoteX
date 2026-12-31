#pragma once

#include "ui/notification_appearance_settings.h"
#include <QCheckBox>
#include <QColor>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QEvent>
#include <QFont>
#include <QFrame>
#include <QHash>
#include <QImage>
#include <QLineEdit>
#include <QListView>
#include <QListWidget>
#include <QPainter>
#include <QPointer>
#include <QPushButton>
#include <QRadioButton>
#include <QSpinBox>
#include <QTabBar>
#include <QTabWidget>
#include <QTextEdit>
#include <QTextLayout>
#include <QToolButton>
#include <QVariantAnimation>
#include <QVariantMap>
#include <functional>
#include <utility>

class QFont;
class QLineEdit;
class QPushButton;
class QSpinBox;
class QVBoxLayout;
class QPainter;
class QGridLayout;
class QFormLayout;

namespace notex::ui {
class SettingsCard;
class SettingsComboBox;
class SettingsSwitch;
// Последовательная карточка параметров на той же странице, без перехода в подраздел.
QFormLayout* addSettingsCard(QVBoxLayout* layout, const QString& title, const QString& name = {});
QVBoxLayout* addSettingsColumnCard(QVBoxLayout* layout, const QString& title);
SettingsCard* addSettingsControlCard(QVBoxLayout* layout, const QString& title);
SettingsSwitch* addSettingsSwitchCard(QVBoxLayout* layout, const QString& title,
                                      const QString& description, const QString& name);
SettingsComboBox* addSettingsComboCard(QVBoxLayout* layout, const QString& title,
                                       const QString& name);
QVBoxLayout* addSettingsRowCardGroup(QVBoxLayout* layout, const QString& name,
                                     const QString& title = {});
// Последний элемент раскладки — виджет, после которого ставится карточка сброса.
void addSettingsResetCard(QVBoxLayout* layout, const QString& label, QPushButton* reset);
void alignSettingsForm(QFormLayout& form);
// Значок поверх карточки не участвует в раскладке подписи и переключателя.
QToolButton* installSettingsSwitchWarning(SettingsSwitch& toggle, QWidget& label,
                                          const QString& warning, std::function<bool()> visible,
                                          std::function<void()> open = {});
// Для непрозрачного цвета достаточно RGB, у остальных сохраняем альфа-канал.
QString settingsColorText(const QColor& color);
void setSettingsColorButton(QPushButton* button, const QColor& color);
enum class AnimationRole;
void animateSettingsTransition(QWidget* widget, AnimationRole role);
void drawSettingsChoice(QPainter& painter, const QRectF& bounds, bool radio, bool checked,
                        bool enabled, bool hovered);
void drawSettingsChevron(QPainter& painter, const QPointF& center, int size, const QPen& pen);
// Вертикальные границы строки отсчитываются от окна в физических пикселях.
void paintSettingsRowHighlight(QPainter& painter, const QRectF& row, int top, int bottom,
                               int border, const QColor& color, const QPoint& origin);
void paintSettingsWidgetBorder(QPainter& painter, const QWidget& widget);

// Видимые границы текста в физических пикселях для строк настроек и поиска.
struct SettingsTextBlock {
    SettingsTextBlock(const QString& text, const QFont& font, const QWidget* device, qreal width,
                      qreal dpr, bool measureHorizontal = false);
    [[nodiscard]] qreal unwrappedWidth() const;
    // Рисует измеренную однострочную подпись с тем же физическим началом.
    [[nodiscard]] QImage singleLineImage(const QColor& color, qreal dpr) const;

    QTextLayout layout;
    qreal lineWidth;
    int top = 0;
    int height = 0;
    // Измеряются при запросе точных горизонтальных границ.
    int left = 0;
    int inkWidth = 0;
    int mainHeight = 0;
    int lastBaseline = 0;
};

// Один коэффициент смешивания для всей поверхности карточки.
class SettingsCardHoverAnimation final : public QVariantAnimation {
  public:
    explicit SettingsCardHoverAnimation(QObject* parent);
    void setHovered(bool hovered, bool animate = true);
    [[nodiscard]] QColor background(const QString& group) const;
};

// Однотонная подложка страницы. Кэш цвета обновляется общим оформлением;
// QSS дочерних карточек не должен заменять его палитрой приложения.
class SettingsPageSurface final : public QWidget {
  public:
    explicit SettingsPageSurface(QWidget* parent) : QWidget(parent) {
        setProperty("settingsPageContent", true);
    }
    void setContentBackground(const QColor& color);

  protected:
    bool event(QEvent* event) override;
    void paintEvent(QPaintEvent* event) override;

  private:
    QColor background_;
};

// Qt продолжает рисовать содержимое и обрабатывать ввод; рамку рисуем последней.
template <class Base> class SettingsFramedWidget : public Base {
  public:
    template <class... Args>
    explicit SettingsFramedWidget(Args&&... args) : Base(std::forward<Args>(args)...) {
        this->setProperty("settingsOwnBorder", true);
    }

  protected:
    bool event(QEvent* event) override {
        const bool handled = Base::event(event);
        if (event->type() == QEvent::Paint) {
            QPainter painter(this);
            paintSettingsWidgetBorder(painter, *this);
        }
        return handled;
    }
};
using SettingsPushButton = SettingsFramedWidget<QPushButton>;
using SettingsToolButton = SettingsFramedWidget<QToolButton>;
using SettingsFrame = SettingsFramedWidget<QFrame>;
using SettingsTextEdit = SettingsFramedWidget<QTextEdit>;
using SettingsListView = SettingsFramedWidget<QListView>;
using SettingsListWidget = SettingsFramedWidget<QListWidget>;

class SettingsTabBar final : public QTabBar {
  public:
    using QTabBar::QTabBar;

  protected:
    void paintEvent(QPaintEvent* event) override;
};
class SettingsTabWidget final : public QTabWidget {
  public:
    explicit SettingsTabWidget(QWidget* parent = nullptr);
};

// Оставляет фокус на контейнере, если Qt перенёс его на поле при смене страницы.
void keepFocusOffSettingsFields(QWidget* page);

// Закрытый список пропускает колесо к прокрутке страницы.
class SettingsComboBox final : public QComboBox {
  public:
    explicit SettingsComboBox(QWidget* parent = nullptr);
    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;
    void showPopup() override;

  protected:
    void paintEvent(QPaintEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;

  private:
    mutable QFont measuredFont_;
    mutable int iconWidth_ = 0;
    mutable int textWidth_ = -1;
};
class SettingsSpinBox final : public QSpinBox {
  public:
    explicit SettingsSpinBox(QWidget* parent = nullptr);
    QSize sizeHint() const override;

  protected:
    void paintEvent(QPaintEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;
};
class SettingsDoubleSpinBox final : public QDoubleSpinBox {
  public:
    explicit SettingsDoubleSpinBox(QWidget* parent = nullptr);
    QSize sizeHint() const override;

  protected:
    void paintEvent(QPaintEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;
};
class SettingsLineEdit final : public QLineEdit {
  public:
    using QLineEdit::QLineEdit;

  protected:
    void paintEvent(QPaintEvent* event) override;
};

// Переключатели сохраняют Qt-сигналы и доступность, но могут переносить длинную подпись.
class SettingsCheckBox final : public QCheckBox {
  public:
    explicit SettingsCheckBox(QWidget* parent = nullptr);
    SettingsCheckBox(const QString& text, QWidget* parent = nullptr);
    bool hasHeightForWidth() const override { return true; }
    int heightForWidth(int width) const override;
    QSize minimumSizeHint() const override;

  protected:
    void paintEvent(QPaintEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    bool hitButton(const QPoint& position) const override { return rect().contains(position); }
};
// Независимое включение с немедленным действием. Состояние и ввод принадлежат QCheckBox.
class SettingsSwitch final : public QCheckBox {
  public:
    explicit SettingsSwitch(QWidget* parent = nullptr);
    SettingsSwitch(const QString& text, QWidget* parent = nullptr);
    bool hasHeightForWidth() const override { return true; }
    int heightForWidth(int width) const override;
    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;
    [[nodiscard]] QRect textRect() const;

  protected:
    void paintEvent(QPaintEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    bool hitButton(const QPoint& position) const override { return rect().contains(position); }
};

// Штатный крестик QLineEdit сохраняет очистку и доступность; фон рисуется отдельно.
void installSettingsSearchClearAppearance(QToolButton* button);

class SettingsRadioButton final : public QRadioButton {
  public:
    explicit SettingsRadioButton(QWidget* parent = nullptr);
    SettingsRadioButton(const QString& text, QWidget* parent = nullptr);
    bool hasHeightForWidth() const override { return true; }
    int heightForWidth(int width) const override;
    QSize minimumSizeHint() const override;

  protected:
    void paintEvent(QPaintEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    bool hitButton(const QPoint& position) const override { return rect().contains(position); }
};

// Общая шапка карточек. Встроенное содержимое раскрывается под ней.
class SettingsCard : public QFrame {
    Q_OBJECT
  public:
    SettingsCard(const QString& title, const QString& name, QWidget* parent,
                 QWidget* sharedSurface = nullptr);
    void setDescription(const QString& description);
    void alignContentToPixels();
    void setExpandableContent(QWidget* content);
    SettingsSwitch* addSwitch();
    SettingsComboBox* addComboBox();
    [[nodiscard]] QPushButton* heading() const noexcept { return heading_; }
    void refreshSurface();

  signals:
    void activated();

  protected:
    bool event(QEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;

  private:
    void setHeadingHovered(bool hovered, bool animate = true);
    [[nodiscard]] QColor headingHighlight() const;
    QPushButton* heading_ = nullptr;
    QVBoxLayout* layout_ = nullptr;
    SettingsCardHoverAnimation* hover_ = nullptr;
    QWidget* expandableContent_ = nullptr;
    // Общая поверхность принадлежит предку и живёт дольше строки.
    QWidget* sharedSurface_ = nullptr;
};

// Карточка открывает подраздел. Его поля создаются один раз по требованию;
// страница настроек управляет их показом и Qt-владением после переноса.
class SettingsSection final : public SettingsCard {
    Q_OBJECT
  public:
    SettingsSection(const QString& title, const QString& name, QWidget* parent);
    void setContent(QWidget* content);
    void setContentFactory(std::function<QWidget*()> factory);
    void ensureContent();
    [[nodiscard]] QWidget* content() const noexcept { return content_; }
    // Сохраняет только навигацию; значения остаются у QApplication/окна.
    [[nodiscard]] QVariantMap navigationState() const;
    void restoreNavigationState(const QVariantMap& state);

  signals:
    void contentCreated(QWidget* content);

  private:
    QPointer<QWidget> content_;
    std::function<QWidget*()> contentFactory_;
    QHash<QString, int> navigationIndexes_;
};

// Встроенный выбор RGB/HEX/alpha, цветового поля и общей сессионной палитры.
class SettingsColorEditor final : public QWidget {
    Q_OBJECT
  public:
    explicit SettingsColorEditor(QWidget* parent = nullptr);
    [[nodiscard]] QColor currentColor() const { return color_; }
    void setCurrentColor(const QColor& color);

  signals:
    void colorChanged(const QColor& color);

  protected:
    bool eventFilter(QObject* watched, QEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;

  private:
    void updateControls();
    void updatePalette();
    void updatePaletteLayout();
    void chooseColor(const QColor& color);
    QColor color_ = Qt::black;
    QLineEdit* hex_ = nullptr;
    QSpinBox* channels_[4]{};
    QWidget* colorField_ = nullptr;
    QWidget* swatch_ = nullptr;
    QList<QPushButton*> paletteButtons_;
    QGridLayout* paletteLayout_ = nullptr;
    int paletteColumns_ = 0;
    int paletteIndex_ = 0;
};

// Образец поверхности внутри страницы, без окон и операций с документами.
class SettingsSurfaceSample final : public QWidget {
    Q_OBJECT
  public:
    explicit SettingsSurfaceSample(QWidget* parent);
    [[nodiscard]] QColor textColor() const { return textColor_; }
    [[nodiscard]] QString sampleText() const { return text_; }
    void setAppearance(const NotificationSurfaceAppearance& surface, const QFont& font,
                       const QColor& color, const QString& text);

  protected:
    void paintEvent(QPaintEvent* event) override;

  private:
    NotificationSurfaceAppearance surface_;
    QColor textColor_;
    QString text_;
};

// Эти действия открывают редактор в SettingsPage; окон и вложенных циклов событий нет.
void editSettingsColor(QWidget* anchor, const QString& title, const QColor& initial,
                       std::function<void(const QColor&)> apply);
void editSettingsFont(QWidget* anchor, const QString& title, const QFont& initial,
                      const QColor& color, std::function<void(const QFont&, const QColor&)> apply,
                      bool editColor = true);
void showEmbeddedSettingsChanges(QWidget* anchor);
void applySettingsStyle(QWidget* root);
// Один наблюдатель страницы обновляет её контролы по событиям, без второй модели.
void watchSettings(QWidget* owner, std::function<void()> refresh);

} // namespace notex::ui
