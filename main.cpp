#include "MainWindow.h"

#include <QApplication>
#include <QFile>
#include <QGuiApplication>
#include <QThreadPool>
#include <QThread>

#include <cstdio>

namespace {
// 让 qInfo/qWarning（如 [Redis] connected）真正出现在控制台：
// Qt 默认 message handler 在本环境不往控制台输出，排查线上问题很不便。
void logToStderr(QtMsgType type, const QMessageLogContext&, const QString& text)
{
    const char* level = "INFO";
    switch (type) {
    case QtDebugMsg:    level = "DEBUG"; break;
    case QtInfoMsg:     level = "INFO";  break;
    case QtWarningMsg:  level = "WARN";  break;
    case QtCriticalMsg: level = "CRIT";  break;
    case QtFatalMsg:    level = "FATAL"; break;
    }
    const QByteArray line = QStringLiteral("[%1] %2\n")
        .arg(QLatin1String(level), text).toLocal8Bit();
    std::fputs(line.constData(), stderr);
    std::fflush(stderr);
}
}

int main(int argc, char* argv[])
{
    // 必须在 QApplication 之前设置
    QGuiApplication::setHighDpiScaleFactorRoundingPolicy(
        Qt::HighDpiScaleFactorRoundingPolicy::PassThrough);
    qInstallMessageHandler(logToStderr);

    QApplication app(argc, argv);
    QCoreApplication::setOrganizationName(QStringLiteral("Hdy"));
    QCoreApplication::setApplicationName(QStringLiteral("HdyStudentManager"));

    // DB 连接按线程隔离，线程开太多等于连接开太多；8 条足够覆盖并发读写
    QThreadPool::globalInstance()->setMaxThreadCount(
        qBound(2, QThread::idealThreadCount(), 8));

    QFile file(QStringLiteral(":/Resources/qss/style.css"));
    if (file.open(QFile::ReadOnly)) {
        app.setStyleSheet(QString::fromUtf8(file.readAll()));
    }

    MainWindow window;
    window.showMaximized();
    return app.exec();
}
