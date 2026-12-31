#include "ui/document_view.h"

#include "ui/corner_radius_settings.h"
#include "ui/text_editor.h"

#include <QApplication>
#include <QElapsedTimer>
#include <QPainter>
#include <QStringView>
#include <QTextBlock>
#include <QTextDocument>
#include <QTimer>
#include <QVBoxLayout>
#include <QtMath>

#include <algorithm>
#include <cstring>
#include <utility>

namespace notex::ui {

namespace {

constexpr int kWordCountUpdateDelayMs = 250;
constexpr int kStatisticsSliceMs = 3;
constexpr int kSavedChunkCharacters = 64 * 1024;

// Те же Unicode-категории L/M/N и '_', что у прежнего регулярного выражения,
// без создания объекта совпадения и захваченной строки для каждого слова.
[[nodiscard]] int countWords(const QStringView text) {
    int wordCount = 0;
    bool inWord = false;
    for (qsizetype i = 0; i < text.size(); ++i) {
        char32_t character = text.at(i).unicode();
        if (character < 128) {
            const bool word = (character >= U'a' && character <= U'z') ||
                              (character >= U'A' && character <= U'Z') ||
                              (character >= U'0' && character <= U'9') || character == U'_';
            wordCount += word && !inWord;
            inWord = word;
            continue;
        }
        if (QChar::isHighSurrogate(character) && i + 1 < text.size() &&
            text.at(i + 1).isLowSurrogate()) {
            character = QChar::surrogateToUcs4(text.at(i), text.at(i + 1));
            ++i;
        }
        const auto category = QChar::category(character);
        const bool word =
            (category >= QChar::Letter_Uppercase && category <= QChar::Letter_Other) ||
            (category >= QChar::Mark_NonSpacing && category <= QChar::Number_Other);
        wordCount += word && !inWord;
        inWord = word;
    }
    return wordCount;
}

} // namespace

DocumentView::DocumentView(QString displayName, QWidget* parent)
    : QWidget(parent), displayName_(std::move(displayName)) {
    editor_ = new TextEditor(this);
    wordCountTimer_ = new QTimer(this);
    wordCountTimer_->setSingleShot(true);
    wordCountTimer_->setInterval(kWordCountUpdateDelayMs);
    blockWordCounts_[0].revision = editor_->document()->begin().revision();

    connect(editor_->document(), &QTextDocument::contentsChange, this,
            [this](int position, int removed, int added) {
                if (!removed && !added)
                    return;
                const auto* document = editor_->document();
                const auto block = document->findBlock(position);
                const int first = block.blockNumber();
                const int last = position + added < block.position() + block.length()
                                     ? first
                                     : document
                                           ->findBlock(std::min(position + added,
                                                                document->characterCount() - 1))
                                           .blockNumber();
                if (!invalidateWordCounts(block, first, last, removed == added))
                    return;
                selectionWords_ = {};
                if (!textChangePending_)
                    modifiedBeforeChange_ = isModified();
                textChangePending_ = true;
                compareChangedBlocks(first, last);
                scheduleTextStatisticsUpdate();
            });
    connect(editor_->document(), &QTextDocument::contentsChanged, this, [this] {
        if (!textChangePending_)
            return;
        textChangePending_ = false;
        explicitlyModified_ = false;
        if (modifiedBeforeChange_ != isModified())
            emit modificationChanged();
    });
    connect(wordCountTimer_, &QTimer::timeout, this, &DocumentView::refreshTextStatistics);

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    layout->addWidget(editor_);
}

void DocumentView::hideEvent(QHideEvent* event) {
    statisticsPaused_ = true;
    wordCountTimer_->stop();
    QWidget::hideEvent(event);
}

void DocumentView::showEvent(QShowEvent* event) {
    QWidget::showEvent(event);
    statisticsPaused_ = false;
    if (firstDirtyBlock_ >= 0 && !wordCountTimer_->isActive())
        wordCountTimer_->start(0);
}

void DocumentView::paintEvent(QPaintEvent*) {
    const qreal radius = cornerRadius(*qApp, CornerRadiusRole::Editor);
    const QRect editorRect = editor_->geometry();
    // Фон за скруглениями совпадает с цветом соседних панелей.
    const int topHeight = std::min(height() / 2, editorRect.top() + qCeil(radius) + 1);
    const int bottomHeight =
        std::min(height() - height() / 2, height() - editorRect.bottom() + qCeil(radius));
    QPainter painter(this);
    painter.fillRect(QRect(0, 0, width(), topHeight), editor_->topCornerBackgroundColor());
    painter.fillRect(QRect(0, height() - bottomHeight, width(), bottomHeight),
                     editor_->bottomCornerBackgroundColor());
}

TextEditor* DocumentView::editor() const noexcept { return editor_; }

core::DocumentState& DocumentView::state() noexcept { return state_; }

const core::DocumentState& DocumentView::state() const noexcept { return state_; }

const QString& DocumentView::displayName() const noexcept { return displayName_; }

bool DocumentView::isModified() const {
    return explicitlyModified_ || comparisonStart_ >= 0 || changedBlockCount_ != 0 ||
           state_.encoding() != savedEncoding_ || state_.lineEnding() != savedLineEnding_;
}

bool DocumentView::isSavedFile() const { return state_.hasFilePath() && !isModified(); }

bool DocumentView::isPinned() const noexcept { return pinned_; }

int DocumentView::characterCount() const noexcept {
    const QTextDocument* document = editor_->document();
    return std::max(0, document->characterCount() - document->blockCount());
}

int DocumentView::wordCount() const noexcept { return wordCount_; }

int DocumentView::selectedWordCount() const {
    const auto cursor = editor_->textCursor();
    const int start = cursor.selectionStart();
    const int end = cursor.selectionEnd();
    const auto* document = editor_->document();
    if (start == end)
        return 0;
    if (start == 0 && end == document->characterCount() - 1)
        return wordsInBlocks(0, document->blockCount());
    const auto left = document->findBlock(start);
    const auto right = document->findBlock(end);
    if (left == right)
        return countWords(cursor.selectedText());

    int first = left.blockNumber();
    int limit = right.blockNumber();
    int words = 0;
    if (start != left.position()) {
        words += countWords(QStringView(left.text()).sliced(start - left.position()));
        ++first;
    }
    if (end == right.position() + right.length() - 1)
        ++limit;
    else if (end != right.position())
        words += countWords(QStringView(right.text()).left(end - right.position()));
    return words + wordsInBlocks(first, limit);
}

int DocumentView::wordsInBlocks(int first, int end) const {
    if (first >= end)
        return 0;
    // В уже подсчитанном диапазоне не нужны ни QTextBlock, ни копии текста.
    // Если выделение опередило порционный подсчёт, он использует уже готовые числа.
    const auto sum = [this](int from, int to) {
        int result = 0;
        QTextBlock block;
        int next = -1;
        for (int i = from; i < to; ++i) {
            auto& cached = blockWordCounts_.at(i).words;
            if (cached < 0) {
                block = i == next ? block.next() : editor_->document()->findBlockByNumber(i);
                cached = countWords(block.text());
                countedWords_ += cached;
                next = i + 1;
            }
            result += cached;
        }
        return result;
    };
    const int size = int(blockWordCounts_.size());
    const auto& old = selectionWords_;
    const int length = end - first;
    const int overlap = std::max(0, std::min(old.end, end) - std::max(old.first, first));
    const int removed = old.end - old.first - overlap;
    const int added = length - overlap;
    const int outside = size - length;
    int words;
    if (firstDirtyBlock_ < 0 && outside < length && outside < qint64(added) + removed) {
        words = countedWords_ - sum(0, first) - sum(end, size);
    } else if (removed < overlap) {
        words = old.words + sum(first, old.first) - sum(old.first, first) + sum(old.end, end) -
                sum(end, old.end);
    } else {
        words = sum(first, end);
    }
    selectionWords_ = {first, end, words};
    return words;
}

void DocumentView::setDisplayName(QString displayName) { displayName_ = std::move(displayName); }

void DocumentView::loadText(const QString& text) {
    editor_->setPlainText(text);
    refreshTextStatistics();
    markSaved(text);
}

void DocumentView::markSaved(const QString& text) {
    // После setPlainText позиции блоков совпадают со смещениями входа,
    // кроме случая, когда Qt дополнительно свернул пары CRLF.
    captureSavedText(text.size() == editor_->document()->characterCount() - 1 ? &text : nullptr);
    changedBlockCount_ = 0;
    comparisonStart_ = -1;
    setModified(false);
}

void DocumentView::setModified(const bool modified) {
    if (!modified) {
        // Если изменился только формат или путь, точный эталон уже актуален.
        if (comparisonStart_ >= 0 || changedBlockCount_ != 0)
            captureSavedText();
        savedEncoding_ = state_.encoding();
        savedLineEnding_ = state_.lineEnding();
        changedBlocks_.clear();
        changedBlockCount_ = 0;
        comparisonStart_ = -1;
    }
    explicitlyModified_ = modified;
    editor_->document()->setModified(modified);
    emit modificationChanged();
}

void DocumentView::compareChangedBlocks(int first, int last) {
    QTextDocument* document = editor_->document();
    const int blocks = document->blockCount();
    // Пока номера сдвинуты, храним границы от разных концов документа.
    // За пределами объединения правок прежние биты различий остаются точными.
    if (first < 0 || last < first) {
        first = 0;
        last = blocks - 1;
    }
    if (comparisonStart_ >= 0) {
        first = std::min(first, comparisonStart_);
        last = std::max(last, blocks - comparisonSuffix_ - 1);
    }
    if (blocks != savedBlockOffsets_.size() - 1) {
        comparisonStart_ = first;
        comparisonSuffix_ = blocks - last - 1;
        return;
    }
    comparisonStart_ = -1;
    auto block = document->findBlockByNumber(first);
    for (int number = first; block.isValid() && number <= last; ++number, block = block.next()) {
        // Отличие длины проверяется без извлечения текста: даже длинная строка
        // не копируется при обычном добавлении символов.
        const bool changed = block.length() - 1 != savedBlockLength(number) ||
                             !matchesSavedBlock(number, block.text());
        if (changedBlocks_.isEmpty()) {
            if (!changed)
                continue;
            changedBlocks_.resize(document->blockCount());
        }
        if (changedBlocks_.testBit(number) != changed) {
            changedBlocks_.setBit(number, changed);
            changedBlockCount_ += changed ? 1 : -1;
        }
    }
}

void DocumentView::captureSavedText(const QString* source) {
    savedChunks_.clear();
    savedBlockOffsets_.clear();
    savedBlockOffsets_.reserve(qsizetype(editor_->document()->blockCount()) + 1);
    comparisonChunk_.clear();
    comparisonChunkIndex_ = -1;
    QString text;
    const auto appendChunk = [this, &text] {
        const auto* raw = reinterpret_cast<const uchar*>(text.constData());
        const qsizetype size = text.size() * qsizetype(sizeof(QChar));
        QByteArray bytes = size > 1024 ? qCompress(raw, size, 1) : QByteArray{};
        const bool compressed = !bytes.isEmpty() && bytes.size() < size;
        if (compressed)
            bytes.squeeze(); // qCompress оставляет резерв под несжатую группу.
        else
            bytes = QByteArray(reinterpret_cast<const char*>(raw), size);
        savedChunks_.append({std::move(bytes), compressed});
        text.resize(0);
    };
    // Смещения относятся к тексту без разделителей абзацев. Последнее — конец документа.
    int offset = 0;
    qsizetype sourceOffset = 0;
    for (auto block = editor_->document()->begin(); block.isValid(); block = block.next()) {
        savedBlockOffsets_.append(offset);
        const int length = block.length() - 1;
        offset += length;
        const auto line = source ? QString() : block.text();
        QStringView remaining =
            source ? QStringView(*source).sliced(sourceOffset, length) : QStringView(line);
        sourceOffset += length + 1;
        while (!remaining.isEmpty()) {
            const auto part = remaining.left(kSavedChunkCharacters - text.size());
            text += part;
            remaining = remaining.sliced(part.size());
            if (text.size() == kSavedChunkCharacters)
                appendChunk();
        }
    }
    savedBlockOffsets_.append(offset);
    if (!text.isEmpty())
        appendChunk();
}

int DocumentView::savedBlockLength(const int number) const {
    return savedBlockOffsets_.at(number + 1) - savedBlockOffsets_.at(number);
}

bool DocumentView::matchesSavedBlock(const int number, const QString& text) {
    int offset = savedBlockOffsets_.at(number);
    QStringView remaining(text);
    while (!remaining.isEmpty()) {
        const int chunk = offset / kSavedChunkCharacters;
        if (chunk != comparisonChunkIndex_) {
            const auto& saved = savedChunks_.at(chunk);
            comparisonChunk_ = saved.compressed ? qUncompress(saved.bytes) : saved.bytes;
            comparisonChunkIndex_ = chunk;
        }
        const int start = offset % kSavedChunkCharacters;
        const auto part = remaining.left(kSavedChunkCharacters - start);
        if (comparisonChunk_.size() < (start + part.size()) * qsizetype(sizeof(QChar)) ||
            std::memcmp(part.data(), comparisonChunk_.constData() + start * sizeof(QChar),
                        size_t(part.size()) * sizeof(QChar)) != 0)
            return false;
        remaining = remaining.sliced(part.size());
        offset += int(part.size());
    }
    return true;
}

void DocumentView::setPinned(const bool pinned) noexcept { pinned_ = pinned; }

void DocumentView::refreshTextStatistics() {
    wordCountTimer_->stop();
    if (firstDirtyBlock_ < 0)
        return;
    QElapsedTimer budget;
    budget.start();
    QTextBlock block;
    int next = -1;
    for (int number = firstDirtyBlock_; number <= lastDirtyBlock_; ++number) {
        auto& count = blockWordCounts_[number].words;
        if (count < 0) {
            block = number == next ? block.next() : editor_->document()->findBlockByNumber(number);
            next = number + 1;
            count = countWords(block.text());
            blockWordCounts_[number].revision = block.revision();
            countedWords_ += count;
        }
        if (number < lastDirtyBlock_ && (number == next - 1 || number % 256 == 0) &&
            budget.hasExpired(kStatisticsSliceMs)) {
            firstDirtyBlock_ = number + 1;
            if (!statisticsPaused_)
                wordCountTimer_->start(0);
            return;
        }
    }
    firstDirtyBlock_ = lastDirtyBlock_ = -1;
    if (wordCount_ == countedWords_) {
        return;
    }

    wordCount_ = countedWords_;
    emit textStatisticsChanged();
}

bool DocumentView::invalidateWordCounts(const QTextBlock& firstBlock, const int first,
                                        const int last, const bool sameLength) {
    const auto* document = editor_->document();
    const int count = last - first + 1;
    const int delta = document->blockCount() - int(blockWordCounts_.size());
    const int oldCount = count - delta;
    if (first < 0 || last < first || oldCount < 0 || first + oldCount > blockWordCounts_.size()) {
        blockWordCounts_.fill({}, document->blockCount());
        countedWords_ = 0;
        firstDirtyBlock_ = 0;
        lastDirtyBlock_ = document->blockCount() - 1;
        return true;
    }
    // QSyntaxHighlighter посылает contentsChange и для одних форматов.
    // Ревизии самих строк при этом прежние: текст, статистика и признак
    // несохранённых изменений не должны обновляться из-за подсветки поиска.
    if (sameLength && delta == 0) {
        bool changed = false;
        auto block = firstBlock;
        for (int number = first; block.isValid() && number <= last;
             ++number, block = block.next()) {
            if (block.revision() != blockWordCounts_.at(number).revision) {
                changed = true;
                break;
            }
        }
        if (!changed)
            return false;
    }
    for (int i = first; i < first + oldCount; ++i)
        countedWords_ -= std::max(0, blockWordCounts_.at(i).words);
    if (delta < 0)
        blockWordCounts_.remove(first, -delta);
    else if (delta > 0)
        blockWordCounts_.insert(first, delta, BlockStatistics{});
    // У обычной правки одной короткой строки сразу готовы все три числа.
    // Для больших вставок и длинных строк сохраняем порционную обработку.
    if (first == last && firstDirtyBlock_ < 0 && !statisticsPaused_ &&
        firstBlock.length() <= 1024) {
        const int words = countWords(firstBlock.text());
        blockWordCounts_[first] = {words, firstBlock.revision()};
        countedWords_ += words;
        wordCount_ = countedWords_;
        return true;
    }
    auto block = firstBlock;
    for (int number = first; block.isValid() && number <= last; ++number, block = block.next())
        blockWordCounts_[number] = {-1, block.revision()};
    if (lastDirtyBlock_ >= first)
        lastDirtyBlock_ += delta;
    firstDirtyBlock_ = firstDirtyBlock_ < 0 ? first : std::min(firstDirtyBlock_, first);
    lastDirtyBlock_ = std::max(lastDirtyBlock_, last);
    return true;
}

void DocumentView::scheduleTextStatisticsUpdate() {
    emit textStatisticsChanged();
    if (firstDirtyBlock_ >= 0 && !statisticsPaused_ && !wordCountTimer_->isActive())
        wordCountTimer_->start(kWordCountUpdateDelayMs);
}

} // namespace notex::ui
