#include "Config.h"
#include <QStandardPaths>
#include <QFile>
#include <QDir>

Config::Config(const QString& filename)
	:m_settings(filename, QSettings::IniFormat)
{
}

Config::~Config()
{
}

Config* Config::instance()
{
    // 进程级单例：此前每次调用都 new 一个 QSettings 并重读 config.ini，
    // 头像渲染每条记录都调一次，属于高频读盘热点。
    static Config config(QStringLiteral("config.ini"));

    if (!config.contains(QStringLiteral("app/profile"))) {
        QString path;
        // 优先放 D 盘，否则放用户目录
        if (QFile::exists(QStringLiteral("D:/"))) {
            path = QDir::fromNativeSeparators(QStringLiteral("D:/HdyStudentManager/user/avatar"));
        }
        else {
            path = QDir::fromNativeSeparators(
                QStandardPaths::writableLocation(QStandardPaths::HomeLocation)
                + QStringLiteral("/HdyStudentManager/user/avatar"));
        }
        if (!QDir(path).exists()) {
            QDir().mkpath(path);
        }
        config.m_settings.setValue(QStringLiteral("app/profile"), path);
        config.m_settings.sync();
    }

    return &config;
}

void Config::setValue(const QAnyStringView& key, const QVariant& value)
{
	 m_settings.setValue(key, value);
     m_settings.sync();
}

QVariant Config::getValue(const QAnyStringView& key)
{
	return m_settings.value(key);
}

QVariant Config::getValue(const QAnyStringView& key, const QVariant& defaultValue)
{
	return m_settings.value(key, defaultValue);
}

QString Config::profilePath() const
{
    // 头像列表逐行调用，路径初始化后不再变化，缓存一次即可
    static const QString path = QDir::fromNativeSeparators(
        m_settings.value(QStringLiteral("app/profile")).toString());
    return path;
}

bool Config::contains(QAnyStringView key)
{
	return m_settings.contains(key);
}

void Config::remove(QAnyStringView key)
{
	m_settings.remove(key);
	m_settings.sync();
}
