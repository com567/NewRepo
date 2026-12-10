#pragma once

#include "Common/Base/Singleton.hpp"
#include "Domain/Entity/Role.hpp"
#include "SqlConnection.hpp"

#include <QSqlDatabase>
#include <QSet>
#include <memory>

// `role` 是 MySQL 关键字，且 SqlBuilder::validIdentifier() 只允许 [A-Za-z0-9_]，
// 带反引号的表名会被判非法。因此 RoleDao 手写参数化 SQL：表/列名写死，值一律 ? 占位。
// 换库表名时只改这一个常量。表结构见 D:/Desktop/role.sql。
inline constexpr const char* kRoleTableName = "`role`";

class RoleDao : public Singleton<RoleDao>
{
	friend class Singleton<RoleDao>;

public:
	RoleDao();
	~RoleDao();

	// keyword 模糊匹配 role_name / role_key；state "0"/"1" 精确过滤，空串不过滤；
	// roleName 精确匹配名称。page 从 1 开始，按 role_sort / role_id 排序，desc 整体倒序。
	// max_size 是可见窗口上限，末页超出部分截断；count 口径一致。
	QList<std::shared_ptr<Role>> search_roles_page(int page, int pageSize, int max_size,
		const QString& keyword = QString(),
		const QString& state = QString(),
		const QString& roleName = QString(),
		bool desc = false,
		const QSqlDatabase& con = getConnection());
	qint64 search_roles_count(int max_size,
		const QString& keyword = QString(),
		const QString& state = QString(),
		const QString& roleName = QString(),
		const QSqlDatabase& con = getConnection());

	std::shared_ptr<Role> search_by_id(qint32 id, const QSqlDatabase& con = getConnection());
	std::shared_ptr<Role> search_by_name(const QString& name, const QSqlDatabase& con = getConnection());
	std::shared_ptr<Role> search_by_key(const QString& key, const QSqlDatabase& con = getConnection());

	// role_id 自增不插入；creation_time / creator 由 Service 填
	bool insert_role(const std::shared_ptr<Role>& role, const QSqlDatabase& con = getConnection());
	bool update_role(const std::shared_ptr<Role>& role, const QSqlDatabase& con = getConnection());

	// 伪删除：只把 user_state 置 0，列表显示为「禁用」
	bool delete_role_by_id(qint32 id, const QSqlDatabase& con = getConnection());

	// 菜单授权：实际 SQL 在 RoleMenuDao，这里保留接口兼容旧调用方。
	// setMenuIdsOfRole 是覆盖写（事务在 RoleMenuDao::replacePairs），调用方负责按 perms 过滤。
	QSet<quint32> menuIdsOfRole(qint32 roleId, const QSqlDatabase& con = getConnection());
	bool setMenuIdsOfRole(qint32 roleId, const QSet<quint32>& menuIds, const QSqlDatabase& con = getConnection());
};
