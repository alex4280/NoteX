#pragma once

#include "core/document_state.h"

#include <QBitArray>
#include <QByteArray>
#include <QList>
#include <QWidget>

class QTimer;
class QPaintEvent;
class QTextBlock;

namespace notex::ui {

class TextEditor;

// Один открытый документ: собственный редактор и собственные файловые метаданные.
class DocumentView final : public QWidget {
    Q_OBJECT

  public:
    explicit DocumentView(QString displayName, QWidget* parent = nullptr);

    [[nodiscard]] TextEditor* editor() const noexcept;
    [[nodiscard]] core::DocumentState& state() noexcept;
    [[nodiscard]] const core::DocumentState& state() const noexcept;
    [[nodiscard]] const QString& displayName() const noexcept;
    [[nodiscard]] bool isModified() const;
    [[nodiscard]] bool isSavedFile() const;
    [[nodiscard]] bool isPinned() const noexcept;
    [[nodiscard]] int characterCount() const noexcept;
    [[nodiscard]] int wordCount() const noexcept;
    [[nodiscard]] int selectedWordCount() const;

    void setDisplayName(QString displayName);
    void loadText(const QString& text);
    // Использует снимок текущего текста, уже полученный для записи или загрузки.
    void markSaved(const QString& text);
    void setModified(bool modified);
    void setPinned(bool pinned) noexcept;
    // Обрабатывает изменённые строки; большой диапазон завершается через события UI.
    void refreshTextStatistics();

  protected:
    void paintEvent(QPaintEvent* event) override;
    void hideEvent(QHideEvent* event) override;
    void showEvent(QShowEvent* event) override;

  signals:
    void textStatisticsChanged();
    void modificationChanged();

  private:
    void scheduleTextStatisticsUpdate();
    [[nodiscard]] bool invalidateWordCounts(const QTextBlock& block, int first, int last,
                                            bool sameLength);
    void compareChangedBlocks(int first, int last);
    [[nodiscard]] int wordsInBlocks(int first, int end) const;
    void captureSavedText(const QString* source = nullptr);
    [[nodiscard]] int savedBlockLength(int number) const;
    [[nodiscard]] bool matchesSavedBlock(int number, const QString& text);

    TextEditor* editor_ = nullptr;
    QTimer* wordCountTimer_ = nullptr;
    core::DocumentState state_;
    QString displayName_;
    int wordCount_ = 0;
    // -1 означает изменённую строку. Таймер обрабатывает только грязный диапазон,
    // порциями, чтобы вставка большого текста не задерживала ввод и отрисовку.
    struct BlockStatistics {
        mutable int words = -1;
        int revision = -1;
    };
    QList<BlockStatistics> blockWordCounts_{{0, -1}};
    // Полные строки выделения [first, end). При движении мыши меняются только края.
    struct WordRange {
        int first = 0;
        int end = 0;
        int words = 0;
    };
    mutable WordRange selectionWords_;
    mutable int countedWords_ = 0;
    int firstDirtyBlock_ = -1;
    int lastDirtyBlock_ = -1;
    bool textChangePending_ = false;
    bool modifiedBeforeChange_ = false;
    bool statisticsPaused_ = false;
    bool pinned_ = false;
    // Точный эталон без второй полной UTF-16 копии и отдельных аллокаций для строк.
    // Ограничение по символам удерживает размер буферов и для длинных строк.
    struct SavedChunk {
        QByteArray bytes;
        bool compressed = false;
    };
    QList<SavedChunk> savedChunks_;
    QList<int> savedBlockOffsets_{0, 0};
    QByteArray comparisonChunk_;
    int comparisonChunkIndex_ = -1;
    QBitArray changedBlocks_;
    int changedBlockCount_ = 0;
    core::TextEncoding savedEncoding_ = core::TextEncoding::Utf8;
    core::LineEnding savedLineEnding_ = core::LineEnding::Crlf;
    int comparisonStart_ = -1;
    int comparisonSuffix_ = 0;
    bool explicitlyModified_ = false;
};

} // namespace notex::ui
