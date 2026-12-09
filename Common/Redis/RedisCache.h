#pragma once

#include <QJsonDocument>
#include <QJsonObject>
#include <QString>
#include <memory>

/*
 * Redis 缓存门面（进程级单例）。
 *
 * 设计约束：
 *  - redis-plus-plus 头文件只放在 .cpp，避免污染全项目 TU（本项目改 .h 会全量重编）。
 *  - Redis 对象内部自带连接池且线程安全，可在 AsyncDb 的 worker 线程直接调用。
 *  - 任何 Redis 异常都在这里吞掉并退化成 miss，业务层完全无感：
 *    Redis 挂掉 = 每次都 miss = 走原来的 MySQL 查询，功能不受影响。
 *  - 列表缓存有 TTL 兜底（防写后失效遗漏导致永久脏读）；登录会话按用户要求
 *    不设 TTL（Redis 默认行为）。
 */
class RedisCache
{
public:
	static RedisCache* instance();

	// Redis 是否可用（不可用 = 所有 get 直接 miss、set/del 静默返回 false）
	bool available() const;
	// 列表缓存默认 TTL，秒；0 表示不设过期
	int defaultTtl() const;

	// 原始字符串：ttlSeconds < 0 用默认 TTL，0 表示不过期
	bool get(const QString& key, QString& value);
	bool set(const QString& key, const QString& value, int ttlSeconds = -1);
	bool del(const QString& key);
	// SCAN + DEL，不用 KEYS（避免阻塞 Redis）
	void delPrefix(const QString& prefix);

	bool getJson(const QString& key, QJsonDocument& doc);
	bool setJson(const QString& key, const QJsonDocument& doc, int ttlSeconds = -1);

	// 写操作后失效：按命名空间清掉该模块的全部列表缓存
	void invalidateUsers();
	void invalidateRoles();
	void invalidateMenus();

	// 登录会话（按 Redis 默认配置，不设过期时间）
	void saveSession(qint32 userId, const QJsonObject& info);
	bool loadSession(qint32 userId, QJsonObject& info);
	void clearSession(qint32 userId);

private:
	RedisCache();
	~RedisCache();
	RedisCache(const RedisCache&) = delete;
	RedisCache& operator=(const RedisCache&) = delete;

	struct Impl;
	std::unique_ptr<Impl> m_impl;
};
