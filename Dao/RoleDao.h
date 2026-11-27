#pragma once

#include "Common/Base/Singleton.hpp"
#include "Domain/Entity/Role.hpp"
#include "SqlConnection.hpp"

#include <QSqlDatabase>
#include <QSet>
#include <memory>

/*
 * 角色表名。role.sql 里用的是 `role`，而 role 在 MySQL 8 里是关键字，
 * 不带反引号会语法错；偏偏 SqlBuilder 的 validIdentifier() 只允许
 * [A-Za-z0-9_]，会把带反引号的表名判成非法。
 * 所以 RoleDao 全部手写成参数化 SQL：表/列名写死在代码里，值一律走 ? 占位符。
 * 库里若换了表名，只改这一个常量即可。
 */
inline constexpr const char* kRoleTableName = "`role`";

/*
 * 建议的表结构（列名与 Role.hpp、role.sql 完全对应）：
 *
 * CREATE TABLE `role` (
 *   role_id         INT NOT NULL AUTO_INCREMENT COMMENT 'ID',
 *   role_name      VARCHAR(32) NOT NULL UNIQUE COMMENT '角色名称',
 *   role_key       VARCHAR(64) NOT NULL COMMENT '角色权限标识',
 *   role_sort      TINYINT NOT NULL COMMENT '显示排序',
 *   creation_time  DATE NOT NULL COMMENT '创建时间',
 *   creator        VARCHAR(36) NOT NULL COMMENT '创建者',
 *   update_by      VARCHAR(36) NULL DEFAULT NULL COMMENT '更新者',
 *   user_state     TINYINT DEFAULT 1 COMMENT '角色状态:0-禁用 1-正常',
 *   is_unsubscribe TINYINT DEFAULT 1 COMMENT '是否注销:0-是 1-否',
 *   remark         VARCHAR(128) COMMENT '备注',
 *   PRIMARY KEY (role_id)
 * );
 */
class RoleDao : public Singleton<RoleDao>
{
	friend class Singleton<RoleDao>;

public:
	RoleDao();
	~RoleDao();

	/*
	 * 组合查询 + 分页：keyword 模糊匹配 role_name / role_key；
	 * state 传 "0"/"1" 精确匹配 user_state，空串不过滤；
	 * roleName 精确匹配角色名称（下拉筛选用）。
	 * page 从 1 开始，按 role_sort、role_id 排序；desc 为 true 时整体倒序。
	 * max_size 是「最多可见多少条」的窗口，末页超出窗口的部分会截断。
	 */
	QList<std::shared_ptr<Role>> search_roles_page(int page, int pageSize, int max_size,
		const QString& keyword = QString(),
		const QString& state = QString(),
		const QString& roleName = QString(),
		bool desc = false,
		const QSqlDatabase& con = getConnection());

	// 同条件下的总条数（口径与分页查询一致，同样封顶在 max_size）
	qint64 search_roles_count(int max_size,
		const QString& keyword = QString(),
		const QString& state = QString(),
		const QString& roleName = QString(),
		const QSqlDatabase& con = getConnection());

	std::shared_ptr<Role> search_by_id(qint32 id, const QSqlDatabase& con = getConnection());
	std::shared_ptr<Role> search_by_name(const QString& name, const QSqlDatabase& con = getConnection());
	std::shared_ptr<Role> search_by_key(const QString& key, const QSqlDatabase& con = getConnection());

	// role_id 是自增列，插入时不带；creation_time / creator 由 Service 填好
	bool insert_role(const std::shared_ptr<Role>& role, const QSqlDatabase& con = getConnection());
	bool update_role(const std::shared_ptr<Role>& role, const QSqlDatabase& con = getConnection());

	// 伪删除：不 DELETE 整行，只把 user_state 置 0（列表里会显示成「禁用」）
	bool delete_role_by_id(qint32 id, const QSqlDatabase& con = getConnection());

	// 角色可查看的菜单 id 集合。实际 SQL 在 RoleMenuDao，这里保留接口兼容旧调用方。
	QSet<quint32> menuIdsOfRole(qint32 roleId, const QSqlDatabase& con = getConnection());
	// 覆盖式写入（事务在 RoleMenuDao::replacePairs 内）。调用方负责按 perms 过滤 menuIds。
	bool setMenuIdsOfRole(qint32 roleId, const QSet<quint32>& menuIds, const QSqlDatabase& con = getConnection());
};
