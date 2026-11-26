#include "RoleService.h"
#include "ContextHolder.h"
#include "Dao/MenuDao.h"
#include "Domain/Entity/User.hpp"

#include <QRegularExpression>
#include <stdexcept>

namespace {

	// 内置超级管理员角色：role.sql 里是 ('超级管理员', 'admin')。
	// 删掉它或改掉它的标识，用户表 remark 里的「超级管理员」就失去对应角色，
	// 整套权限判定会悬空，所以这两个动作在业务层直接拒绝。
	bool isBuiltinAdmin(const std::shared_ptr<Role>& role)
	{
		return role && (role->role_name == ContextHolder::superAdminRole()
			|| ContextHolder::isSuperAdminRoleKey(role->role_key));
	}

	void validateFields(const std::shared_ptr<Role>& role)
	{
		if (!role) {
			throw std::runtime_error("角色数据为空");
		}
		if (role->role_name.trimmed().isEmpty()) {
			throw std::runtime_error("角色名称不能为空");
		}
		if (role->role_name.size() > 32) {
			throw std::runtime_error("角色名称不能超过 32 个字符");
		}
		if (role->role_key.trimmed().isEmpty()) {
			throw std::runtime_error("权限标识不能为空");
		}
		if (role->role_key.size() > 64) {
			throw std::runtime_error("权限标识不能超过 64 个字符");
		}
		// 权限标识会参与后续权限匹配，限定成字母/数字/下划线，别混进空格或符号
		static const QRegularExpression keyRe(QStringLiteral("^[A-Za-z0-9_]+$"));
		if (!keyRe.match(role->role_key).hasMatch()) {
			throw std::runtime_error("权限标识只能包含字母、数字和下划线");
		}
	}

}   // namespace

RoleService::RoleService()
	: m_dao(RoleDao::instance())
{
}

RoleService::~RoleService() {}

int RoleService::maxCount()
{
	if (!ContextHolder::isLoggedIn()) {
		return 0;
	}
	return ContextHolder::isSuperAdmin() ? 5000 : 500;
}

QString RoleService::currentActor() const
{
	const auto self = ContextHolder::instance()->getSelf();
	if (!self) {
		return QString();
	}
	return self->nickName.isEmpty() ? self->userName : self->nickName;
}

QList<std::shared_ptr<Role>> RoleService::search_roles_page(int page, int pageSize,
	const QString& keyword, const QString& state, const QString& roleName, bool desc)
{
	return m_dao->search_roles_page(page, pageSize, maxCount(), keyword, state, roleName, desc);
}

qint64 RoleService::search_roles_count(const QString& keyword, const QString& state, const QString& roleName)
{
	return m_dao->search_roles_count(maxCount(), keyword, state, roleName);
}

bool RoleService::insertRole(const std::shared_ptr<Role>& role)
{
	// UI 闸门只管体验，业务层必须再兜一道，防止绕过界面直接调用
	if (!ContextHolder::isSuperAdmin()) {
		return false;
	}
	validateFields(role);

	if (m_dao->search_by_name(role->role_name)) {
		throw std::runtime_error("角色名称已存在");
	}
	if (m_dao->search_by_key(role->role_key)) {
		throw std::runtime_error("权限标识已存在");
	}

	// 在副本上补齐系统字段，别改坏界面手里的对象
	auto toInsert = std::make_shared<Role>(*role);
	toInsert->role_id = 0;              // 自增列
	toInsert->creation_time.clear();    // 由 Dao 填当天日期
	toInsert->creator = currentActor();
	toInsert->update_by.clear();
	toInsert->is_unsubscribe = 1;
	if (!m_dao->insert_role(toInsert)) {
		return false;
	}
	// 自增 id 回填给界面，保存后紧接着要写 role_menu
	role->role_id = toInsert->role_id;
	return true;
}

bool RoleService::updateRole(const std::shared_ptr<Role>& role)
{
	if (!ContextHolder::isSuperAdmin()) {
		return false;
	}
	validateFields(role);
	if (role->role_id <= 0) {
		throw std::runtime_error("角色 ID 无效");
	}

	const auto old = m_dao->search_by_id(role->role_id);
	if (!old) {
		throw std::runtime_error("角色不存在或已被删除");
	}
	if (isBuiltinAdmin(old)
		&& (old->role_name != role->role_name || old->role_key != role->role_key)) {
		throw std::runtime_error("内置超级管理员角色的名称与权限标识不可修改");
	}

	if (auto same = m_dao->search_by_name(role->role_name); same && same->role_id != role->role_id) {
		throw std::runtime_error("角色名称已被其他角色占用");
	}
	if (auto same = m_dao->search_by_key(role->role_key); same && same->role_id != role->role_id) {
		throw std::runtime_error("权限标识已被其他角色占用");
	}

	auto toUpdate = std::make_shared<Role>(*role);
	// 创建信息不允许被编辑覆盖
	toUpdate->creation_time = old->creation_time;
	toUpdate->creator = old->creator;
	toUpdate->is_unsubscribe = old->is_unsubscribe;
	toUpdate->update_by = currentActor();
	return m_dao->update_role(toUpdate);
}

QSet<quint32> RoleService::menuIdsOfRole(qint32 roleId)
{
	return m_dao->menuIdsOfRole(roleId);
}

bool RoleService::setRoleMenus(qint32 roleId, const QSet<quint32>& menuIds)
{
	// 业务层兜底：UI 闸门只是提示，绕过界面调 Service 也改不了授权
	if (!ContextHolder::isSuperAdmin() || roleId <= 0) {
		return false;
	}
	const auto role = m_dao->search_by_id(roleId);
	if (!role) {
		return false;
	}

	// 只有 admin 角色能拿 perms=admin 的菜单；界面勾选之外再拦一道防越权
	QSet<quint32> assignable;
	for (const auto& menu : MenuDao::instance()->GetAssignableMenuList(role->role_key)) {
		if (menu) {
			assignable.insert(menu->function_id);
		}
	}
	QSet<quint32> filtered;
	for (quint32 id : menuIds) {
		if (assignable.contains(id)) {
			filtered.insert(id);
		}
	}
	return m_dao->setMenuIdsOfRole(roleId, filtered);
}

bool RoleService::deleteRoleById(qint32 id)
{
	if (!ContextHolder::isSuperAdmin()) {
		return false;
	}
	if (id <= 0) {
		return false;
	}
	const auto role = m_dao->search_by_id(id);
	if (!role) {
		return false;
	}
	if (isBuiltinAdmin(role)) {
		throw std::runtime_error("内置超级管理员角色不能删除");
	}
	return m_dao->delete_role_by_id(id);
}
