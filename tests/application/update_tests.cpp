#include "application/application_coordinator.h"
#include "application/portable_storage.h"
#include "application/windows/update_service.h"
#include "ui/document_view.h"
#include "ui/in_app_message_dialog.h"
#include "ui/main_window.h"
#include "ui/text_editor.h"
#include <QAbstractButton>
#include <QAction>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QProgressDialog>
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
    void manualCancel() {
        using namespace notex::application;
        QTemporaryDir directory(QStringLiteral(NOTEX_TEST_ARTIFACT_ROOT "/cancel-XXXXXX"));
        QVERIFY(directory.isValid());
        PortableStorage storage(directory.path());
        QVERIFY(storage.prepare(false).succeeded());
        QSettings(storage.updatesFilePath(), QSettings::IniFormat).setValue("automatic", false);
        ApplicationCoordinator coordinator;
        UpdateService service(coordinator, storage,
                              [](QObject* parent) { return new TestNetwork(parent); });
        auto* window = coordinator.createWindow();
        QTimer timer;
        connect(&timer, &QTimer::timeout, window, [window] {
            if (auto* button = window->findChild<QAbstractButton*>("inAppMessageButton1");
                button && button->isVisible())
                button->click();
        });
        timer.start(80);
        for (auto* action : window->actions())
            if (action->shortcut() == QKeySequence(Qt::Key_F6))
                action->trigger();
        const auto folder = directory.filePath(".notex-update");
        QTRY_VERIFY(QFile::exists(folder + "/package.zip"));
        timer.stop();
        auto* progress = window->findChild<QProgressDialog*>();
        QVERIFY(progress);
        QTest::keyClick(progress, Qt::Key_Escape);
        QTRY_VERIFY(!QFile::exists(folder));
        QVERIFY(window->isVisible());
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
        QVERIFY(directory.isValid());
        PortableStorage storage(directory.path());
        QVERIFY(storage.prepare(false).succeeded());
        ApplicationCoordinator coordinator;
        UpdateService service(coordinator, storage);
        auto* unsaved = coordinator.createWindow();
        auto* other = coordinator.createWindow();
        QCOMPARE(coordinator.windowCount(), 2);
        auto* editor = unsaved->activeDocument()->editor();
        editor->insertPlainText(QStringLiteral("тест"));
        for (auto* action : other->actions()) {
            if (action->text() == QStringLiteral("Проверять обновления при запуске")) {
                QVERIFY(action->isChecked());
                action->trigger();
                QVERIFY(!action->isChecked());
                QVERIFY(unsaved->actions().contains(action));
            }
        }
        QVERIFY(!QSettings(storage.updatesFilePath(), QSettings::IniFormat)
                     .value("automatic", true)
                     .toBool());
        QTimer timer;
        connect(&timer, &QTimer::timeout, unsaved, [unsaved] {
            if (unsaved->messageDialog().isActive())
                QTest::keyClick(&unsaved->messageDialog(), Qt::Key_Escape);
        });
        timer.start(100);
        QVERIFY(!closeEditors());
        timer.stop();
        QVERIFY(unsaved->isVisible());
        QCOMPARE(editor->toPlainText(), QStringLiteral("тест"));
        editor->undo();
        QVERIFY(closeEditors());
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
