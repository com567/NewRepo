#include "RedisCache.h"
#include "CacheCodec.hpp"
#include "Common/Config/Config.h"

#include <sw/redis++/redis++.h>

#include <QDebug>
#include <QJsonArray>
#include <chrono>
#include <exception>
#include <iterator>
#include <string>
#include <vector>

struct RedisCache::Impl {
	std::unique_ptr<sw::redis::Redis> redis;
	int ttl{ 300 };
};

RedisCache::RedisCache()
	: m_impl(std::make_unique<Impl>())
{
	auto config = Config::instance();
	const bool enabled = config->getValue(QStringLiteral("redis/enabled"), true).toBool();
	m_impl->ttl = config->getValue(QStringLiteral("redis/ttl"), 300).toInt();
	if (!enabled) {
		qInfo() << "[Redis] disabled by config.ini";
		return;
	}

	const QString host = config->getValue(QStringLiteral("redis/host"),
		QStringLiteral("43.138.243.7")).toString();
	const int port = config->getValue(QStringLiteral("redis/port"), 6379).toInt();
	const QString password = config->getValue(QStringLiteral("redis/password"), QString()).toString();

	try {
		sw::redis::ConnectionOptions opts;
		opts.host = host.toStdString();
		opts.port = port;
		opts.password = password.toStdString();
		// 冷启动时系统 DNS/socket 初始化偶有几百 ms 抖动，500ms 会让首次
		// ping 直接超时；RedisCache 是进程级单例，构造失败后本会话不再重试，
		// 所以这里给到 1.5s：最坏情况只拖住启动一次，换来缓存稳定可用。
		opts.connect_timeout = std::chrono::milliseconds(1500);
		opts.socket_timeout = std::chrono::milliseconds(1500);

		sw::redis::ConnectionPoolOptions poolOpts;
		poolOpts.size = 4;
		m_impl->redis = std::make_unique<sw::redis::Redis>(opts, poolOpts);
		m_impl->redis->ping();
		qInfo() << "[Redis] connected to" << host << port;
	}
	catch (const std::exception& e) {
		qWarning() << "[Redis] unavailable, fall back to MySQL:" << e.what();
		m_impl->redis.reset();
	}
}

RedisCache::~RedisCache() = default;

RedisCache* RedisCache::instance()
{
	static RedisCache cache;
	return &cache;
}

bool RedisCache::available() const
{
	return static_cast<bool>(m_impl->redis);
}

int RedisCache::defaultTtl() const
{
	return m_impl->ttl;
}

bool RedisCache::get(const QString& key, QString& value)
{
	if (!m_impl->redis) {
		return false;
	}
	try {
		const auto result = m_impl->redis->get(key.toStdString());
		if (!result) {
			return false;
		}
		value = QString::fromStdString(*result);
		return true;
	}
	catch (const std::exception& e) {
		qWarning() << "[Redis] get failed:" << e.what();
		return false;
	}
}

bool RedisCache::set(const QString& key, const QString& value, int ttlSeconds)
{
	if (!m_impl->redis) {
		return false;
	}
	try {
		const int ttl = ttlSeconds < 0 ? m_impl->ttl : ttlSeconds;
		m_impl->redis->set(key.toStdString(), value.toStdString(),
			std::chrono::seconds(ttl));
		return true;
	}
	catch (const std::exception& e) {
		qWarning() << "[Redis] set failed:" << e.what();
		return false;
	}
}

bool RedisCache::del(const QString& key)
{
	if (!m_impl->redis) {
		return false;
	}
	try {
		m_impl->redis->del(key.toStdString());
		return true;
	}
	catch (const std::exception& e) {
		qWarning() << "[Redis] del failed:" << e.what();
		return false;
	}
}

void RedisCache::delPrefix(const QString& prefix)
{
	if (!m_impl->redis) {
		return;
	}
	try {
		const std::string pattern = (prefix + QStringLiteral("*")).toStdString();
		std::vector<std::string> keys;
		sw::redis::Cursor cursor = 0;
		do {
			cursor = m_impl->redis->scan(cursor, pattern, 100, std::back_inserter(keys));
		} while (cursor != 0);
		// 一次 pipeline 发完所有 DEL，避免每条 key 一次网络往返。
		// redis++ 的 Pipeline 析构只回收连接，不会自动 flush，必须显式 exec()。
		if (!keys.empty()) {
			auto pipe = m_impl->redis->pipeline();
			for (const auto& key : keys) {
				pipe.del(key);
			}
			pipe.exec();
		}
	}
	catch (const std::exception& e) {
		qWarning() << "[Redis] delPrefix failed:" << e.what();
	}
}

bool RedisCache::getJson(const QString& key, QJsonDocument& doc)
{
	QString text;
	if (!get(key, text)) {
		return false;
	}
	QJsonParseError err;
	doc = QJsonDocument::fromJson(text.toUtf8(), &err);
	if (err.error != QJsonParseError::NoError || doc.isNull()) {
		return false;
	}
	return true;
}

bool RedisCache::setJson(const QString& key, const QJsonDocument& doc, int ttlSeconds)
{
	return set(key, QString::fromUtf8(doc.toJson(QJsonDocument::Compact)), ttlSeconds);
}

void RedisCache::invalidateUsers()
{
	delPrefix(QString::fromLatin1(CacheCodec::kPrefix) + QStringLiteral("user:"));
	// 用户改了角色/权限后，导航路由也会变，一并清掉
	delPrefix(QString::fromLatin1(CacheCodec::kPrefix) + QStringLiteral("router:"));
}

void RedisCache::invalidateRoles()
{
	delPrefix(QString::fromLatin1(CacheCodec::kPrefix) + QStringLiteral("role:"));
	// 角色授权或角色菜单变了，该角色下所有用户的路由都要重算
	delPrefix(QString::fromLatin1(CacheCodec::kPrefix) + QStringLiteral("router:"));
}

void RedisCache::invalidateMenus()
{
	delPrefix(QString::fromLatin1(CacheCodec::kPrefix) + QStringLiteral("menu:"));
	delPrefix(QString::fromLatin1(CacheCodec::kPrefix) + QStringLiteral("router:"));
}

void RedisCache::saveSession(qint32 userId, const QJsonObject& info)
{
	// ttl=0：按 Redis 默认配置，不设过期时间
	setJson(CacheCodec::keySession(userId), QJsonDocument(info), 0);
}

bool RedisCache::loadSession(qint32 userId, QJsonObject& info)
{
	QJsonDocument doc;
	if (!getJson(CacheCodec::keySession(userId), doc)) {
		return false;
	}
	info = doc.object();
	return true;
}

void RedisCache::clearSession(qint32 userId)
{
	del(CacheCodec::keySession(userId));
}
