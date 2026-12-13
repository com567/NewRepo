#include "RoleService.h"
#include "Common/Base/SensitiveWords.hpp"
#include "Common/Redis/CacheCodec.hpp"
#include "Common/Redis/RedisCache.h"
#include "ContextHolder.h"
#include "Dao/MenuDao.h"
#include "Domain/Entity/User.hpp"

#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <climits>
#include <functional>
#include <stdexcept>

namespace {

	void validateFields(const std::shared_ptr<Role>& role);

	// 按 role_key 取该角色可读的菜单 id（teacher 与 admin 一样读全部，common 读非 admin）
	QList<qint32> assignableMenuIds(const QString& roleKey)
	{
		QList<qint32> ids;
		for (const auto& menu : MenuDao::instance()->GetAssignableMenuList(roleKey)) {
			if (menu) {
				const qint32 id = static_cast<qint32>(menu->function_id);
				if (!ids.contains(id)) {
					ids.append(id);
				}
			}
		}
		return ids;
	}

	// 权限标识驱动行为的角色：超级管理员 ('超级管理员', 'admin') 与教职员工 ('教职员工', 'teacher')。
	// 改掉它们的名称/标识，用户表 remark 或 role_user 就会失去对应角色，权限判定悬空，
	// 所以改名/改标识/停用/删除在业务层统一拒绝（新增时不受影响）。
	bool isBuiltinAdmin(const std::shared_ptr<Role>& role)
	{
		return role && (role->role_name == ContextHolder::superAdminRole()
			|| ContextHolder::isSuperAdminRoleKey(role->role_key)
			|| role->role_name == ContextHolder::teacherRole()
			|| ContextHolder::isTeacherRoleKey(role->role_key));
	}

	// 修改角色共用的校验：返回库里的原始角色（保留创建信息用），失败抛异常
	std::shared_ptr<Role> validateRoleForUpdate(const std::shared_ptr<Role>& role)
	{
		validateFields(role);
		if (role->role_id <= 0) {
			throw std::runtime_error("角色 ID 无效");
		}
		const auto old = RoleDao::instance()->search_by_id(role->role_id);
		if (!old) {
			throw std::runtime_error("角色不存在或已被删除");
		}
		if (isBuiltinAdmin(old)
			&& (old->role_name != role->role_name || old->role_key != role->role_key)) {
			throw std::runtime_error("系统角色的名称与权限标识不可修改");
		}
		if (auto same = RoleDao::instance()->search_by_name(role->role_name);
			same && same->role_id != role->role_id) {
			throw std::runtime_error("角色名称已被其他角色占用");
		}
		if (auto same = RoleDao::instance()->search_by_key(role->role_key);
			same && same->role_id != role->role_id) {
			throw std::runtime_error("权限标识已被其他角色占用");
		}
		return old;
	}

	// 创建信息不允许被编辑覆盖
	std::shared_ptr<Role> makeToUpdate(const std::shared_ptr<Role>& role,
		const std::shared_ptr<Role>& old, const QString& actor)
	{
		auto toUpdate = std::make_shared<Role>(*role);
		toUpdate->creation_time = old->creation_time;
		toUpdate->creator = old->creator;
		toUpdate->is_unsubscribe = old->is_unsubscribe;
		toUpdate->update_by = actor;
		return toUpdate;
	}

	// 按 roleKey 允许的菜单过滤界面勾选，防绕过界面塞入越权菜单（顺带去重）
	QList<qint32> filterAssignableIds(const QString& roleKey, const QSet<quint32>& menuIds)
	{
		const QList<qint32> allowed = assignableMenuIds(roleKey);
		QList<qint32> filtered;
		for (quint32 id : menuIds) {
			const qint32 menuId = static_cast<qint32>(id);
			if (allowed.contains(menuId) && !filtered.contains(menuId)) {
				filtered.append(menuId);
			}
		}
		return filtered;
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
		// 敏感词兜底：界面已经弹过警告框，这里防绕过（角色名/备注都是展示字段）
		if (const QString hit = SensitiveWords::firstMatch(role->role_name); !hit.isEmpty()) {
			throw std::runtime_error(QStringLiteral("角色名称包含敏感词：%1").arg(hit).toStdString());
		}
		if (const QString hit = SensitiveWords::firstMatch(role->remark); !hit.isEmpty()) {
			throw std::runtime_error(QStringLiteral("备注包含敏感词：%1").arg(hit).toStdString());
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
	// 超级管理员不再有 5000 条上限；普通用户仍限制 500 条
	return ContextHolder::isSuperAdmin() ? INT_MAX : 500;
}

QString RoleService::currentActor() const
{
	const auto self = ContextHolder::instance()->getSelf();
	if (!self) {
		return QString();
	}
	return self->nickName.isEmpty() ? self->userName : self->nickName;
}

namespace {

QList<std::shared_ptr<Role>> cachedRoles(const QString& key,
	std::function<QList<std::shared_ptr<Role>>()> load)
{
	QJsonDocument doc;
	if (RedisCache::instance()->getJson(key, doc) && doc.isArray()) {
		return CacheCodec::rolesFromJson(doc.array());
	}
	auto roles = load();
	RedisCache::instance()->setJson(key, QJsonDocument(CacheCodec::rolesToJson(roles)));
	return roles;
}

}   // namespace

QList<std::shared_ptr<Role>> RoleService::search_roles_page(int page, int pageSize,
	const QString& keyword, const QString& state, const QString& roleName, bool desc)
{
	const QString key = CacheCodec::keyRolePage(CacheCodec::joinParams({
		QStringLiteral("page"), QString::number(maxCount()),
		QString::number(page), QString::number(pageSize),
		keyword, state, roleName, desc ? QStringLiteral("1") : QStringLiteral("0") }));
	return cachedRoles(key, [this, page, pageSize, keyword, state, roleName, desc] {
		return m_dao->search_roles_page(page, pageSize, maxCount(), keyword, state, roleName, desc);
	});
}

qint64 RoleService::search_roles_count(const QString& keyword, const QString& state, const QString& roleName)
{
	const QString key = CacheCodec::keyRolePage(CacheCodec::joinParams({
		QStringLiteral("count"), QString::number(maxCount()), keyword, state, roleName }));
	QJsonDocument doc;
	if (RedisCache::instance()->getJson(key, doc) && doc.isObject()) {
		return static_cast<qint64>(doc.object().value(QStringLiteral("count")).toDouble());
	}
	const qint64 count = m_dao->search_roles_count(maxCount(), keyword, state, roleName);
	QJsonObject obj;
	obj[QStringLiteral("count")] = static_cast<qint64>(count);
	RedisCache::instance()->setJson(key, QJsonDocument(obj));
	return count;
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

	// 界面传进来的 menu_ids 再按 perms 过滤一遍，防绕过界面直接塞 admin 菜单。
	// 过滤在写库前完成，DAO 的 insertRoleWithMenus 只认过滤后的列表。
	const QList<qint32> allowed = assignableMenuIds(toInsert->role_key);
	QList<qint32> filtered;
	for (qint32 id : toInsert->menu_ids) {
		if (allowed.contains(id)) {
			filtered.append(id);
		}
	}
	toInsert->menu_ids = filtered;

	// role 表 + role_menu 表在同一个事务里写：要么全成功，要么全回滚
	if (!m_menuDao->insertRoleWithMenus(toInsert)) {
		return false;
	}
	// 自增 id 回填给界面（insertRoleWithMenus 内部由 RoleDao::insert_role 填好）
	role->role_id = toInsert->role_id;
	RedisCache::instance()->invalidateRoles();
	return true;
}

bool RoleService::updateRole(const std::shared_ptr<Role>& role)
{
	if (!ContextHolder::isSuperAdmin()) {
		return false;
	}
	const auto old = validateRoleForUpdate(role);
	const bool ok = m_dao->update_role(makeToUpdate(role, old, currentActor()));
	if (ok) RedisCache::instance()->invalidateRoles();
	return ok;
}

bool RoleService::updateRole(const std::shared_ptr<Role>& role, const QSet<quint32>& menuIds)
{
	if (!ContextHolder::isSuperAdmin()) {
		return false;
	}
	const auto old = validateRoleForUpdate(role);
	auto toUpdate = makeToUpdate(role, old, currentActor());

	// 按「修改后的 role_key」判定可读范围：标识从 common 改成 admin 时，
	// 界面新勾选的 admin 菜单才不会被误过滤掉
	const QList<qint32> filtered = filterAssignableIds(toUpdate->role_key, menuIds);

	// role 表与 role_menu 在同一个事务里更新，任一步失败全回滚
	const bool ok = m_menuDao->updateRoleWithMenus(toUpdate, filtered);
	if (ok) RedisCache::instance()->invalidateRoles();
	return ok;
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

	// 按角色标识再拦一道防越权（admin/teacher 全菜单，common 非 admin）
	const bool ok = m_menuDao->replacePairs(roleId, filterAssignableIds(role->role_key, menuIds));
	if (ok) RedisCache::instance()->invalidateRoles();
	return ok;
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
		throw std::runtime_error("系统角色不能删除");
	}
	// 同一事务里伪删除 role 并清掉该角色的全部 role_menu 授权对
	const bool ok = m_menuDao->deleteRoleWithMenus(id);
	if (ok) RedisCache::instance()->invalidateRoles();
	return ok;
}

QSet<qint32> RoleService::userIdsOfRole(qint32 roleId)
{
	if (roleId <= 0) {
		return {};
	}
	return m_userRoleDao->userIdsOfRole(roleId);
}

bool RoleService::assignUsersToRole(const std::shared_ptr<Role>& role,
	const QSet<qint32>& toAdd, const QSet<qint32>& toRemove)
{
	// 业务层兜底：绕过 UI 直接调 Service 也改不了角色分配
	if (!ContextHolder::isSuperAdmin()) {
		return false;
	}
	if (!role || role->role_id <= 0) {
		return false;
	}
	// 没有任何变化：连事务都不开，直接返回成功
	if (toAdd.isEmpty() && toRemove.isEmpty()) {
		return true;
	}

	// remark 是实际写权限的来源（isSuperAdmin 只看它），必须与 role_user 同步改
	QString remark;
	if (ContextHolder::isSuperAdminRoleKey(role->role_key)
		|| ContextHolder::isSuperAdminRole(role->role_name)) {
		remark = ContextHolder::superAdminRole();
	}
	else if (ContextHolder::isTeacherRoleKey(role->role_key)
		|| ContextHolder::isTeacherRole(role->role_name)) {
		remark = ContextHolder::teacherRole();
	}
	else if (!ContextHolder::isSuperAdminRoleKey(role->role_key)
		&& role->role_key != ContextHolder::normalRoleKey()) {
		// 自定义角色：remark 记角色名便于界面展示，但不因此获得系统写权限
		remark = role->role_name;
	}

	// 防止超管把自己从 admin 里删掉，导致系统再无超管可用：
	// 现在 toRemove 直接就是「被取消勾选的人」，不用再查一次旧绑定。
	if (ContextHolder::isSuperAdminRoleKey(role->role_key)
		&& toRemove.contains(ContextHolder::selfId())) {
		throw std::runtime_error("不能取消自己的超级管理员角色");
	}

	const bool ok = m_userRoleDao->assignUsersToRole(role->role_id, toAdd, toRemove, remark);
	// 分配会改 user.remark（决定权限），用户列表和角色列表缓存都要失效
	if (ok) {
		RedisCache::instance()->invalidateUsers();
		RedisCache::instance()->invalidateRoles();
	}
	return ok;
}
