#pragma once

#include "ui/corner_radius_settings.h"
#include "ui/find_panel_appearance_settings.h"
#include "ui/hover_delay.h"

#include <QAbstractButton>
#include <QApplication>
#include <QLabel>
#include <QLineEdit>
#include <QPainter>
#include <QResizeEvent>

#include <algorithm>

class QLayout;

namespace notex::ui {

// Общие поля и кнопки встроенных панелей поиска и действий с документом.
// Контурные стрелки и крестик используют подсветку кнопки закрытия уведомлений NoteX.
class FindPanelIconButton final : public QAbstractButton {
  public:
    enum class Glyph {
        Next,
        Previous,
        Close,
        Disclosure,
        FindAll,
        Replace,
        ReplaceAll,
        Filters,
        GoToLine,
        Confirm
    };

    FindPanelIconButton(const Glyph glyph, const QString& objectName, const QString& description,
                        const int extent, QWidget* parent)
        : QAbstractButton(parent), glyph_(glyph) {
        setObjectName(objectName);
        setAccessibleName(description);
        setToolTip(description);
        setCursor(Qt::PointingHandCursor);
        setFocusPolicy(Qt::TabFocus);
        setFixedSize(extent, extent);
    }

  protected:
    void paintEvent(QPaintEvent* event) override {
        Q_UNUSED(event);
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        if (isEnabled() && underMouse() && hoverHighlightReady(this)) {
            painter.setPen(Qt::NoPen);
            painter.setBrush(findPanelAppearance(*qApp).buttonBackground);
            const qreal radius = cornerRadius(*qApp, highlightRole());
            painter.drawRoundedRect(QRectF(rect()), radius, radius);
        }
        const FindPanelAppearance appearance = findPanelAppearance(*qApp);
        painter.setPen(QPen(isEnabled() ? appearance.glyph : appearance.disabledGlyph, 1.4,
                            Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        const QPointF center = QRectF(rect()).center();
        if (glyph_ == Glyph::Disclosure || glyph_ == Glyph::Filters) {
            const qreal sign = glyph_ == Glyph::Disclosure && isChecked() ? -1.0 : 1.0;
            painter.drawLine(center + QPointF(-4.0, -2.0 * sign),
                             center + QPointF(0.0, 2.0 * sign));
            painter.drawLine(center + QPointF(0.0, 2.0 * sign), center + QPointF(4.0, -2.0 * sign));
            return;
        }
        if (glyph_ == Glyph::Close) {
            constexpr qreal kCrossHalfExtent = 4.0;
            painter.drawLine(center + QPointF(-kCrossHalfExtent, -kCrossHalfExtent),
                             center + QPointF(kCrossHalfExtent, kCrossHalfExtent));
            painter.drawLine(center + QPointF(kCrossHalfExtent, -kCrossHalfExtent),
                             center + QPointF(-kCrossHalfExtent, kCrossHalfExtent));
            return;
        }
        if (glyph_ == Glyph::FindAll) {
            painter.drawEllipse(center + QPointF(-4.0, -2.0), 3.0, 3.0);
            painter.drawLine(center + QPointF(-2.0, 0.0), center + QPointF(0.0, 2.0));
            for (const qreal y : {-5.0, 0.0, 5.0}) {
                painter.drawLine(center + QPointF(3.0, y), center + QPointF(7.0, y));
            }
            return;
        }
        if (glyph_ == Glyph::ReplaceAll) {
            // Левая черта совпадает с началом нижней стрелки, правая — с концом верхней.
            painter.drawLine(center + QPointF(-4.0, -3.0), center + QPointF(6.0, -3.0));
            painter.drawLine(center + QPointF(-4.0, -3.0), center + QPointF(-1.0, -6.0));
            painter.drawLine(center + QPointF(-4.0, -3.0), center + QPointF(-1.0, 0.0));
            painter.drawLine(center + QPointF(-6.0, -6.0), center + QPointF(-6.0, 0.0));
            painter.drawLine(center + QPointF(-6.0, 3.0), center + QPointF(4.0, 3.0));
            painter.drawLine(center + QPointF(4.0, 3.0), center + QPointF(1.0, 0.0));
            painter.drawLine(center + QPointF(4.0, 3.0), center + QPointF(1.0, 6.0));
            painter.drawLine(center + QPointF(6.0, 0.0), center + QPointF(6.0, 6.0));
            return;
        }
        if (glyph_ == Glyph::Replace) {
            painter.drawLine(center + QPointF(-6.0, -3.0), center + QPointF(6.0, -3.0));
            painter.drawLine(center + QPointF(6.0, -3.0), center + QPointF(3.0, -6.0));
            painter.drawLine(center + QPointF(6.0, -3.0), center + QPointF(3.0, 0.0));
            painter.drawLine(center + QPointF(6.0, 3.0), center + QPointF(-6.0, 3.0));
            painter.drawLine(center + QPointF(-6.0, 3.0), center + QPointF(-3.0, 0.0));
            painter.drawLine(center + QPointF(-6.0, 3.0), center + QPointF(-3.0, 6.0));
            return;
        }
        if (glyph_ == Glyph::Confirm) {
            painter.drawLine(center + QPointF(-5.0, 0.0), center + QPointF(-1.0, 4.0));
            painter.drawLine(center + QPointF(-1.0, 4.0), center + QPointF(6.0, -4.0));
            return;
        }
        if (glyph_ == Glyph::GoToLine) {
            painter.drawLine(center + QPointF(-6.0, 0.0), center + QPointF(3.0, 0.0));
            painter.drawLine(center + QPointF(0.0, -3.0), center + QPointF(3.0, 0.0));
            painter.drawLine(center + QPointF(0.0, 3.0), center + QPointF(3.0, 0.0));
            painter.drawLine(center + QPointF(6.0, -5.0), center + QPointF(6.0, 5.0));
            return;
        }
        const qreal sign = glyph_ == Glyph::Next ? 1.0 : -1.0;
        painter.drawLine(center + QPointF(0.0, -5.0 * sign), center + QPointF(0.0, 5.0 * sign));
        painter.drawLine(center + QPointF(-4.0, 1.0 * sign), center + QPointF(0.0, 5.0 * sign));
        painter.drawLine(center + QPointF(4.0, 1.0 * sign), center + QPointF(0.0, 5.0 * sign));
    }

  private:
    [[nodiscard]] CornerRadiusRole highlightRole() const noexcept {
        switch (glyph_) {
        case Glyph::Disclosure:
            return CornerRadiusRole::FindDisclosureHighlight;
        case Glyph::FindAll:
            return CornerRadiusRole::FindAllHighlight;
        case Glyph::Next:
            return CornerRadiusRole::FindNextHighlight;
        case Glyph::Previous:
            return CornerRadiusRole::FindPreviousHighlight;
        case Glyph::Close:
            return CornerRadiusRole::FindCloseHighlight;
        case Glyph::Replace:
            return CornerRadiusRole::ReplaceOneHighlight;
        case Glyph::ReplaceAll:
            return CornerRadiusRole::ReplaceAllHighlight;
        case Glyph::Confirm:
            return CornerRadiusRole::ReplaceOneHighlight;
        case Glyph::GoToLine:
            return CornerRadiusRole::FindNextHighlight;
        case Glyph::Filters:
            return CornerRadiusRole::FindFiltersHighlight;
        }
        return CornerRadiusRole::FindCloseHighlight;
    }

    Glyph glyph_;
};

// Отдельная надпись сохраняет собственный шрифт подсказки, не влияя на введённый текст.
class FindPanelLineEdit final : public QLineEdit {
  public:
    explicit FindPanelLineEdit(const QString& hint, QWidget* parent)
        : QLineEdit(parent), hint_(new QLabel(hint, this)) {
        hint_->setAttribute(Qt::WA_TransparentForMouseEvents);
        hint_->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
        hint_->setTextFormat(Qt::PlainText);
        connect(this, &QLineEdit::textChanged, hint_, [this] {
            hint_->setVisible(text().isEmpty());
            updateEmptyCaretMargin();
        });
        updateEmptyCaretMargin();
        updateHintGeometry();
    }

    void setHintAppearance(const QFont& font, const QColor& color) {
        hint_->setFont(font);
        QPalette hintPalette = hint_->palette();
        hintPalette.setColor(QPalette::WindowText, color);
        hint_->setPalette(hintPalette);
        hint_->setStyleSheet(
            QStringLiteral("color: %1; background: transparent;").arg(color.name()));
        updateHintGeometry();
    }

  protected:
    void resizeEvent(QResizeEvent* event) override {
        QLineEdit::resizeEvent(event);
        updateHintGeometry();
    }

  private:
    void updateEmptyCaretMargin() {
        // В пустом поле каретка стоит перед неподвижной подсказкой; введённый текст
        // возвращается на обычный отступ.
        const int leftMargin = text().isEmpty() ? -3 : 0;
        if (textMargins().left() != leftMargin) {
            setTextMargins(leftMargin, 0, 0, 0);
        }
    }

    void updateHintGeometry() {
        constexpr int kTextInset = 10;
        hint_->setGeometry(kTextInset, -1, std::max(0, width() - 2 * kTextInset), height());
    }

    QLabel* hint_ = nullptr;
};

[[nodiscard]] int inputPanelFieldHeight(const FindPanelAppearance& appearance);
[[nodiscard]] QString inputPanelFieldStyle(const QString& selector,
                                           const FindPanelAppearance& appearance, qreal radius);
void applyInputPanelFieldSelection(QWidget& field, const FindPanelAppearance& appearance);
void paintInputPanelFieldShadow(QPainter& painter, const QRectF& rect, qreal radius,
                                const FindPanelAppearance& appearance);

// Применяет единое оформление панели/полей и возвращает место под внешнюю тень.
int refreshInputPanelAppearance(QWidget& panel, QLayout& layout,
                                const QList<FindPanelLineEdit*>& fields);
void paintInputPanel(QPainter& painter, const QWidget& panel, const QRect& surface,
                     int shadowExtent, const QList<FindPanelLineEdit*>& fields);

} // namespace notex::ui
