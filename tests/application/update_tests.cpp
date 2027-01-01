#include "application/application_coordinator.h"
#include "application/portable_storage.h"
#include "application/windows/update_service.h"
#include "ui/application_palette.h"
#include "ui/document_view.h"
#include "ui/in_app_message_dialog.h"
#include "ui/main_window.h"
#include "ui/settings_page.h"
#include "ui/text_editor.h"
#include "ui/transient_notification.h"
#include <QAbstractButton>
#include <QAction>
#include <QCheckBox>
#include <QDir>
#include <QElapsedTimer>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QListWidget>
#include <QNetworkReply>
#include <QTemporaryDir>
#include <QTest>
#include <QTimer>

using namespace notex::application::updates;

namespace {
QJsonObject fixture(const QString& number) {
    QJsonArray assets;
    for (const auto& name :
         QStringList{"NoteX-" + number + "-windows-x64.zip", "update.json", "update.sig"})
        assets.append(QJsonObject{
            {"name", name},
            {"state", "uploaded"},
            {"size", 123},
            {"browser_download_url",
             "https://github.com/alex4280/NoteX/releases/download/v" + number + "/" + name}});
    return {{"tag_name", "v" + number}, {"published_at", "2026-01-01"},
            {"draft", false},           {"prerelease", false},
            {"assets", assets},         {"body", QStringLiteral("Обновление\n---\nИнструкции")}};
}
class Reply final : public QNetworkReply {
  public:
    Reply(QObject* parent, QByteArray bytes, bool wait) : QNetworkReply(parent), bytes_(bytes) {
        setAttribute(QNetworkRequest::HttpStatusCodeAttribute, 200);
        open(ReadOnly);
        QTimer::singleShot(0, this, [this, wait] {
            emit readyRead();
            if (!wait) {
                setFinished(true);
                emit finished();
            }
        });
    }
    void abort() override {
        setError(OperationCanceledError, "cancel");
        setFinished(true);
        emit finished();
    }
    qint64 bytesAvailable() const override {
        return bytes_.size() + QNetworkReply::bytesAvailable();
    }
    qint64 readData(char* data, qint64 max) override {
        const auto n = qMin(max, qint64(bytes_.size()));
        if (!n)
            return -1;
        std::copy_n(bytes_.constData(), n, data);
        bytes_.remove(0, n);
        return n;
    }

  private:
    QByteArray bytes_;
};
class TestNetwork final : public QNetworkAccessManager {
  public:
    using QNetworkAccessManager::QNetworkAccessManager;
    QNetworkReply* createRequest(Operation, const QNetworkRequest& request, QIODevice*) override {
        const auto path = request.url().path();
        return new Reply(this,
                         path.endsWith("/latest") ? QJsonDocument(fixture("99.0.0")).toJson()
                                                  : QByteArray("partial"),
                         path.endsWith(".zip"));
    }
};
} // namespace

class UpdateTests final : public QObject {
    Q_OBJECT
  private slots:
    void initTestCase() { QApplication::setApplicationVersion("0.1.4"); }
    void manualInstall() {
        using namespace notex::application;
        QTemporaryDir directory(QStringLiteral(NOTEX_TEST_ARTIFACT_ROOT "/manual-XXXXXX"));
        QVERIFY(directory.isValid());
        PortableStorage storage(directory.path());
        QVERIFY(storage.prepare(false).succeeded());
        QSettings(storage.updatesFilePath(), QSettings::IniFormat).setValue("automatic", false);
        const auto active = directory.filePath(".notex/" + QApplication::applicationVersion());
        QVERIFY(QDir().mkpath(active));
        QFile inventory(active + "/NoteX.files.json");
        QVERIFY(inventory.open(QIODevice::NewOnly | QIODevice::WriteOnly));
        inventory.close();
        ApplicationCoordinator coordinator;
        UpdateService service(coordinator, storage,
                              [](QObject* scope) { return new TestNetwork(scope); });
        auto* window = coordinator.createWindow();
        auto* editor = window->activeDocument()->editor();
        editor->insertPlainText(QStringLiteral("тест"));
        window->activateWindow();
        QVERIFY(QTest::qWaitForWindowActive(window));
        editor->setFocus();
        QTRY_COMPARE(QApplication::focusWidget(), editor);
        for (auto* a : window->actions())
            if (a->shortcut() == QKeySequence(Qt::Key_F6)) {
                a->trigger();
                a->trigger();
            }
        QTRY_VERIFY(window->findChild<QWidget*>("updateNotification"));
        auto* toast = window->findChild<QWidget*>("updateNotification");
        QCOMPARE(toast->cursor().shape(), Qt::PointingHandCursor);
        QVERIFY(!QApplication::activeModalWidget());
        QCOMPARE(QApplication::focusWidget(), editor);
        const auto archive = directory.filePath(".notex/staging/package.zip");
        QVERIFY(!QFile::exists(archive));
        QTest::keyClick(editor, Qt::Key_F6, Qt::AltModifier);
        QTRY_VERIFY(QFile::exists(archive));
        QCOMPARE(editor->toPlainText(), QStringLiteral("тест"));
        QVERIFY(editor->document()->isUndoAvailable());
        QTimer timer;
        connect(&timer, &QTimer::timeout, window, [window] {
            if (window->messageDialog().isActive())
                QTest::keyClick(&window->messageDialog(), Qt::Key_Escape);
        });
        timer.start(50);
        QVERIFY(!window->close());
        timer.stop();
        QCOMPARE(editor->toPlainText(), QStringLiteral("тест"));
        QVERIFY(window->isVisible());
        editor->undo();
    }
    void notification() {
        notex::ui::MainWindow window;
        window.addUntitledDocument();
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        int clicks = 0;
        window.showUpdateNotification(QStringLiteral("Нажмите для обновления"), [&] { ++clicks; });
        auto* toast = window.findChild<QWidget*>("updateNotification");
        QVERIFY(toast);
        auto* timer = toast->findChild<QTimer*>("transientNotificationTimer");
        QCOMPARE(timer->interval(), 7000);
        QEnterEvent enter({1, 1}, {1, 1}, {1, 1});
        QApplication::sendEvent(toast, &enter);
        QVERIFY(!timer->isActive());
        QEvent leave(QEvent::Leave);
        QApplication::sendEvent(toast, &leave);
        QVERIFY(timer->isActive());
        QTest::mouseClick(toast, Qt::LeftButton);
        window.activateUpdateNotification();
        QCOMPARE(clicks, 1);
        QElapsedTimer clock;
        clock.start();
        window.showUpdateNotification(QStringLiteral("Установлена последняя версия NoteX."));
        QTRY_VERIFY_WITH_TIMEOUT(!toast->isVisible(), 9500);
        QVERIFY(clock.elapsed() >= 7000);
    }
    void geometry() {
        using namespace notex::ui;
        MainWindow window;
        window.addUntitledDocument();
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        const auto scale = window.devicePixelRatioF();
        if (qEnvironmentVariableIsSet("NOTEX_EXPECTED_DPR"))
            QCOMPARE(scale, qEnvironmentVariable("NOTEX_EXPECTED_DPR").toDouble());
        QDir artifacts(QStringLiteral(NOTEX_TEST_ARTIFACT_ROOT "/updates/") +
                       QString::number(scale));
        QVERIFY(artifacts.mkpath("."));
        for (auto mode : {ApplicationThemeMode::Light, ApplicationThemeMode::Dark}) {
            setApplicationThemeMode(*qApp, mode);
            for (int width : {580, 1050}) {
                const auto stem = QString::number(int(mode)) + "-" + QString::number(width);
                window.resize(width, 640);
                window.showSettingsPage();
                QTest::qWait(350);
                auto* categories = window.findChild<QListWidget*>("settingsCategoryList");
                auto* enabled = window.findChild<QCheckBox*>("settingsAutoCheck");
                QVERIFY(enabled);
                enabled->setChecked(width > 600);
                QVERIFY(categories);
                QCOMPARE(categories->item(0)->text(), QStringLiteral("Общие"));
                categories->setCurrentRow(0);
                QVERIFY(window.grab().save(artifacts.filePath(stem + "-settings.png")));
                window.showUpdateNotification(QStringLiteral(
                    "Обновление 0.1.5 установлено. Новая версия откроется при следующем запуске."));
                QTest::qWait(350);
                auto* toast = window.findChild<QWidget*>("updateNotification");
                QVERIFY(toast && toast->isVisible());
                QCOMPARE(toast->x() - window.mapToGlobal(QPoint(0, 0)).x(), 12);
                QVERIFY(toast->width() <= window.width() - 24);
                auto* label = toast->findChild<QLabel*>();
                QVERIFY(label);
                QVERIFY(qAbs(label->geometry().left() -
                             (toast->width() - label->geometry().right() - 1)) <= 1);
                const auto shot = toast->grab().toImage();
                if (width == 580) {
                    // Исходный дефект давал 12 и 8 пикселей сверху и снизу при DPR 1.
                    QImage text(label->size() * scale, QImage::Format_ARGB32_Premultiplied);
                    text.setDevicePixelRatio(scale);
                    text.fill(Qt::transparent);
                    label->render(&text, QPoint(), QRegion(), QWidget::DrawChildren);
                    QRect ink;

                    for (int y = 0; y < text.height(); ++y)
                        for (int x = 0; x < text.width(); ++x)
                            if (qAlpha(text.pixel(x, y)) > 0)
                                ink |= QRect(x, y, 1, 1);
                    QVERIFY(!ink.isEmpty());
                    const int below = text.height() - ink.bottom() - 1;
                    qInfo() << "DPR" << scale << "text gaps" << ink.top() << below;
                    QVERIFY(qAbs(ink.top() - below) <= 1);
                }
                QVERIFY(shot.save(artifacts.filePath(stem + "-toast.png")));
                window.dismissUpdateNotification();
            }
        }
        setApplicationThemeMode(*qApp, ApplicationThemeMode::System);
    }
    void numeric() {
        Release release;
        for (const auto& pair : QList<QPair<QString, QString>>{
                 {"0.1.9", "0.1.10"}, {"0.9.9", "0.10.0"}, {"1.9.9", "2.0.0"}}) {
            auto raw = QJsonDocument(fixture(pair.second)).toJson();
            QVERIFY(parse(raw, pair.first, release).isEmpty());
            QCOMPARE(release.version, pair.second);
            QCOMPARE(release.notes, QStringLiteral("Обновление"));
            QVERIFY(parse(raw, pair.second, release).isEmpty());
            QVERIFY(release.version.isEmpty());
            QVERIFY(
                parse(QJsonDocument(fixture(pair.first)).toJson(), pair.second, release).isEmpty());
            QVERIFY(release.version.isEmpty());
        }
    }
    void rejects() {
        Release release;
        QVERIFY(!parse("{", "0.1.0", release).isEmpty());
        for (const auto& number : {"2", "0.1.2-rc", "0.01.2", "1.2.3.4", "../0.1.2"})
            QVERIFY(!parse(QJsonDocument(fixture(number)).toJson(), "0.1.0", release).isEmpty());
        for (const auto& field : {"draft", "prerelease", "published_at", "assets", "body"}) {
            auto obj = fixture("0.1.1");
            obj[field] = true;
            QVERIFY(!parse(QJsonDocument(obj).toJson(), "0.1.0", release).isEmpty());
        }
        auto raw = QJsonDocument(fixture("0.1.1")).toJson();
        QVERIFY(!parse(raw.replace("alex4280", "another"), "0.1.0", release).isEmpty());
        QVERIFY(!trusted(QUrl("https://github.com.example.org/download")));
        QVERIFY(!trusted(QUrl("http://github.com")));
        QVERIFY(!trusted(QUrl("https://github.com:9090")));
        QVERIFY(trusted(QUrl("https://release-assets.githubusercontent.com")));
    }
    void schedule() {
        QVERIFY(!enoughSpace(128 * 1024 * 1024, 1000));
        QVERIFY(enoughSpace(512 * 1024 * 1024, 1000));
        QVERIFY(!due(false, 0, 500000));
        QVERIFY(due(true, 0, 500000));
        QVERIFY(!due(true, 500000, 586399));
        QVERIFY(due(true, 500000, 586400));
        QVERIFY(due(true, 500000, 499999));
    }
    void windowsAndPreferences() {
        using namespace notex::application;
        QTemporaryDir directory(QStringLiteral(NOTEX_TEST_ARTIFACT_ROOT "/prefs-XXXXXX"));
        PortableStorage storage(directory.path());
        QVERIFY(storage.prepare(false).succeeded());
        QSettings prefs(storage.updatesFilePath(), QSettings::IniFormat);
        prefs.setValue("automatic", false);
        prefs.sync();
        ApplicationCoordinator coordinator;
        UpdateService service(coordinator, storage,
                              [](QObject* scope) { return new TestNetwork(scope); });
        auto* one = coordinator.createWindow();
        auto* two = coordinator.createWindow();
        one->showSettingsPage();
        two->showSettingsPage();
        auto* install = one->findChild<QCheckBox*>("settingsAutoInstall");
        auto* check = one->findChild<QCheckBox*>("settingsAutoCheck");
        auto* other = two->findChild<QCheckBox*>("settingsAutoInstall");
        QVERIFY(install && check && other);
        QVERIFY(!check->isChecked() && !install->isEnabled() && install->isChecked());
        for (bool automatic : {false, true}) {
            check->setChecked(true);
            QTRY_VERIFY(install->isEnabled());
            install->setChecked(automatic);
            QTRY_COMPARE(other->isChecked(), automatic);
            check->setChecked(false);
            QTRY_VERIFY(!other->isEnabled());
            QCOMPARE(other->isChecked(), automatic);
            prefs.sync();
            QCOMPARE(prefs.value("install").toBool(), automatic);
            QVERIFY(!prefs.value("automatic").toBool());
        }
    }
    void offline() {
        for (auto error :
             {QNetworkReply::HostNotFoundError, QNetworkReply::TimeoutError,
              QNetworkReply::RemoteHostClosedError, QNetworkReply::OperationCanceledError,
              QNetworkReply::SslHandshakeFailedError})
            QVERIFY(!networkError(0, error).isEmpty());
        for (int code : {403, 404, 429, 500, 502, 503})
            QVERIFY(!networkError(code, 0).isEmpty());
        QVERIFY(networkError(200, 0).isEmpty());
    }
};
QTEST_MAIN(UpdateTests)
#include "update_tests.moc"
