#include "application/portable_storage.h"
#include "application/single_instance_channel.h"

#include <QApplication>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTimer>
#include <QtTest>

#include <thread>

// Проверяет пересылку аргументов повторного запуска через локальный канал.
class SingleInstanceChannelTests final : public QObject {
    Q_OBJECT

  private slots:
    void singleInstanceChannelForwardsLaunchArguments();
};

void SingleInstanceChannelTests::singleInstanceChannelForwardsLaunchArguments() {
    // Закрытие окон в предыдущих тестах может оставить Quit и остановить локальный сервер.
    QCoreApplication::removePostedEvents(qApp, QEvent::Quit);
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    QCoreApplication::processEvents();
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const notex::application::PortableStorage storage(directory.path());
    QVERIFY(storage.prepare().succeeded());
    notex::application::SingleInstanceChannel primaryChannel(storage);
    QCOMPARE(primaryChannel.startOrForward({}), notex::application::StartupDisposition::Primary);
    QSignalSpy launchSpy(&primaryChannel,
                         &notex::application::SingleInstanceChannel::launchReceived);
    QObject::connect(&primaryChannel, &notex::application::SingleInstanceChannel::launchReceived,
                     &primaryChannel, [] {
                         QEventLoop nested;
                         QTimer::singleShot(50, &nested, &QEventLoop::quit);
                         nested.exec();
                         QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
                     });
    const QStringList expectedArguments{QStringLiteral("first.txt"),
                                        QStringLiteral("второй документ.txt")};
    notex::application::StartupDisposition secondaryDisposition =
        notex::application::StartupDisposition::Failed;
    QString error;

    std::thread sender([&] {
        notex::application::SingleInstanceChannel secondaryChannel(storage);
        secondaryDisposition = secondaryChannel.startOrForward(expectedArguments);
        error = secondaryChannel.errorString();
    });
    QElapsedTimer timer;
    timer.start();
    while (launchSpy.count() == 0 && timer.elapsed() < 3000) {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
        QTest::qWait(10);
    }
    sender.join();

    QVERIFY2(secondaryDisposition == notex::application::StartupDisposition::Forwarded,
             qPrintable(error));
    QCOMPARE(launchSpy.count(), 1);
    QCOMPARE(launchSpy.constFirst().constFirst().toStringList(), expectedArguments);
}

QTEST_MAIN(SingleInstanceChannelTests)

#include "single_instance_channel_tests.moc"
