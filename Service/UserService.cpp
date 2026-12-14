#include "UserService.h"
#include "Common/Base/SensitiveWords.hpp"
#include "Common/Config/Config.h"
#include "Common/Redis/CacheCodec.hpp"
#include "Common/Redis/RedisCache.h"
#include "Common/Utils/CaptchaMaker.h"
#include "ContextHolder.h"
#include "Dao/RoleDao.h"
#include "Dao/RoleUserDao.h"
#include <QDateTime>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <climits>
#include <functional>
#include <stdexcept>

UserService::UserService()
	:userService(UserDao::instance())
{
}

UserService::~UserService()
{
}

namespace {

/*
 * 角色名规范化 + 校验：user.remark 存角色名、role_user 存 role_id，
 * 两张表必须指向同一行 role 记录，所以角色名一律回 role 表核对。
 * 返回库里真实的 role_name（写回 remark 保证逐字一致），空串表示普通用户（remark 写 NULL）。
 */
QString resolveRoleName(const QString& remark)
{
	const QString input = remark.trimmed();
	if (input.isEmpty()) {
		return QString();
	}
	auto role = RoleDao::instance()->search_by_name(input);
	if (!role || role->role_id <= 0) {
		throw std::runtime_error(QStringLiteral("角色「%1」不存在，请先在角色管理里创建").arg(input).toStdString());
	}
	if (role->user_state == 0) {
		throw std::runtime_error(QStringLiteral("角色「%1」已停用，无法分配").arg(input).toStdString());
	}
	return role->role_name;
}

}   // namespace

int UserService::maxCount()
{
	if (!ContextHolder::isLoggedIn())return 0;
	// 超级管理员不再有 5000 条上限；普通用户仍限制 500 条
	return ContextHolder::isSuperAdmin() ? INT_MAX : 500;
}

bool UserService::insertUser(const std::shared_ptr<User>& user)
{
	// 管理端新增是超管专属。UI 闸门只管体验，业务层必须再兜一道防绕过，
	// 与 updateUser / RoleService::insertRole / MenuService::insertMenu 同一策略。
	if (!ContextHolder::isSuperAdmin()) {
		return false;
	}
	if (!user) {
		throw std::runtime_error("user is null");
	}

	user->userName = user->userName.trimmed();
	user->nickName = user->nickName.trimmed();
	user->phoneNumber = user->phoneNumber.trimmed();
	if (user->nickName.isEmpty()) {
		throw std::runtime_error("昵称不能为空");
	}

	/*
	 * 账号不由人填：登录账号是 12 位随机数字，统一在这里生成，
	 * 界面（单条新增）和批量导入都只传昵称/密码/其余字段。
	 * 放在业务层而不是界面层，是为了让「从 Excel 导入」这类绕过界面的入口
	 * 也拿得到同样的账号，不会出现一批空账号。
	 * 12 位数字碰撞概率极低，但仍要查重后重试，理论失败才抛错。
	 */
	if (user->userName.isEmpty()) {
		static constexpr int kMaxTries = 20;
		for (int i = 0; i < kMaxTries; ++i) {
			const QString candidate = CaptchaMaker::RandomAccount();
			if (!userService->searchUser_name(candidate)) {
				user->userName = candidate;
				break;
			}
		}
		if (user->userName.isEmpty()) {
			throw std::runtime_error("账号生成失败，请重试");
		}
	}
	// 账号和昵称都是对外展示的用户名，都不允许带敏感词
	if (auto hit = SensitiveWords::firstMatch(user->userName); !hit.isEmpty()) {
		throw std::runtime_error(QStringLiteral("账号包含敏感词：%1").arg(hit).toStdString());
	}
	if (auto hit = SensitiveWords::firstMatch(user->nickName); !hit.isEmpty()) {
		throw std::runtime_error(QStringLiteral("昵称包含敏感词：%1").arg(hit).toStdString());
	}
	if (user->password.size() < 8) {
		throw std::runtime_error("密码不能少于 8 位");
	}

	// 账号唯一性直接查 Dao：UserService::searchUser_name 有「随机账号必须 12 位」的
	// 登录页约束，这里走 Dao 是为了连历史数据里非 12 位的账号也能判重。
	if (userService->searchUser_name(user->userName)) {
		throw std::runtime_error("账号已被占用");
	}
	if (userService->searchNick_name(user->nickName)) {
		throw std::runtime_error("昵称已被占用");
	}
	if (!user->phoneNumber.isEmpty()) {
		static const QRegularExpression phoneRe(QStringLiteral("^1[3-9]\\d{9}$"));
		if (!phoneRe.match(user->phoneNumber).hasMatch()) {
			throw std::runtime_error("手机号格式不正确");
		}
		if (userService->searchPhone(user->phoneNumber)) {
			throw std::runtime_error("手机号已被其他用户绑定");
		}
	}

	// 系统字段在这里填，别让界面伪造创建时间/创建者
	user->creationTime = QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd"));
	const auto self = ContextHolder::instance()->getSelf();
	user->creator = self ? (self->nickName.isEmpty() ? self->userName : self->nickName)
		: QString();
	// 角色必须是 role 表里真实存在且启用的行：remark 与 role_user 由同一份数据决定
	const QString roleName = resolveRoleName(user->remark);
	user->remark = roleName;   // 规范化：库里 remark 必须与 role.role_name 逐字一致
	// user 表与 role_user 同事务写入，避免「remark 说是管理员、绑定表里却没有他」
	const bool ok = RoleUserDao::instance()->insertUserWithRole(user, roleName);
	if (ok) RedisCache::instance()->invalidateUsers();
	return ok;
}

bool UserService::updateUser(const std::shared_ptr<User>& user)
{
	// 管理页的用户编辑是超级管理员专属。UI 闸门只负责体验，业务层必须再兜一道：
	// UserAddDlg（新增/修改共用）会把角色下拉直接写回 remark，这里不拦的话，
	// 普通用户绕过界面直接调用就能把自己提成超管，前面所有闸门随之失效。
	if (!ContextHolder::isSuperAdmin()) {
		return false;
	}
	if (!user) {
		throw std::runtime_error("user is null");
	}
	if (user->nickName.isEmpty()) {
		throw std::runtime_error("昵称不能为空");
	}
	// 编辑昵称也得过一遍敏感词，否则新增时拦住、编辑时又能改回去
	if (auto hit = SensitiveWords::firstMatch(user->nickName); !hit.isEmpty()) {
		throw std::runtime_error(QStringLiteral("昵称包含敏感词：%1").arg(hit).toStdString());
	}
	//昵称不能被其他用户占用
	if (auto same = userService->searchNick_name(user->nickName); same && same->id != user->id) {
		throw std::runtime_error("昵称已被占用");
	}
	if (!user->phoneNumber.isEmpty()) {
		static const QRegularExpression phoneRe(QStringLiteral("^1[3-9]\\d{9}$"));
		if (!phoneRe.match(user->phoneNumber).hasMatch()) {
			throw std::runtime_error("手机号格式不正确");
		}
		//手机号有唯一索引，不能被其他用户占用
		if (auto same = userService->searchPhone(user->phoneNumber); same && same->id != user->id) {
			throw std::runtime_error("手机号已被其他用户绑定");
		}
	}
	// 角色可能被改过：先核对 role 表，再随 user 表一起写 role_user（同一事务）
	const QString roleName = resolveRoleName(user->remark);
	user->remark = roleName;
	const bool ok = RoleUserDao::instance()->updateUserWithRole(user, roleName);
	if (ok) RedisCache::instance()->invalidateUsers();
	return ok;
}

namespace {

// 读路径统一封装：命中缓存直接反序列化，miss 才查库并回填。
// 缓存失败（Redis 挂/解析失败）一律当 miss，绝不把失败抛给业务层。
QList<std::shared_ptr<User>> cachedUsers(const QString& key,
	std::function<QList<std::shared_ptr<User>>()> load)
{
	QJsonDocument doc;
	if (RedisCache::instance()->getJson(key, doc) && doc.isArray()) {
		return CacheCodec::usersFromJson(doc.array());
	}
	auto users = load();
	RedisCache::instance()->setJson(key, QJsonDocument(CacheCodec::usersToJson(users)));
	return users;
}

QString userQueryKey(const QString& kind, int maxCount, const QString& keyword,
	const QString& gender, const QString& remark)
{
	return CacheCodec::keyUserPage(CacheCodec::joinParams({
		kind, QString::number(maxCount), keyword, gender, remark }));
}

}   // namespace

QList<std::shared_ptr<User>> UserService::UserList()
{
	return cachedUsers(CacheCodec::keyUsersAll(), [this] { return userService->search_users(maxCount()); });
}

QList<std::shared_ptr<User>> UserService::search_users(const QString& keyword, const QString& gender, const QString& remark)
{
	return cachedUsers(userQueryKey(QStringLiteral("list"), maxCount(), keyword, gender, remark),
		[this, keyword, gender, remark] { return userService->search_users(maxCount(), keyword, gender, remark); });
}

QList<std::shared_ptr<User>> UserService::search_users_page(int page, int pageSize,
	const QString& keyword, const QString& gender, const QString& remark, bool desc)
{
	const QString key = CacheCodec::keyUserPage(CacheCodec::joinParams({
		QStringLiteral("page"), QString::number(maxCount()),
		QString::number(page), QString::number(pageSize),
		keyword, gender, remark, desc ? QStringLiteral("1") : QStringLiteral("0") }));
	return cachedUsers(key, [this, page, pageSize, keyword, gender, remark, desc] {
		return userService->search_users_page(page, pageSize, maxCount(), keyword, gender, remark, desc);
	});
}

qint64 UserService::search_users_count(const QString& keyword, const QString& gender, const QString& remark)
{
	const QString key = CacheCodec::keyUserPage(CacheCodec::joinParams({
		QStringLiteral("count"), QString::number(maxCount()), keyword, gender, remark }));
	QJsonDocument doc;
	if (RedisCache::instance()->getJson(key, doc) && doc.isObject()) {
		return static_cast<qint64>(doc.object().value(QStringLiteral("count")).toDouble());
	}
	const qint64 count = userService->search_users_count(maxCount(), keyword, gender, remark);
	QJsonObject obj;
	obj[QStringLiteral("count")] = static_cast<qint64>(count);
	RedisCache::instance()->setJson(key, QJsonDocument(obj));
	return count;
}

std::shared_ptr<User> UserService::searchUser_name(const QString& name )
{
	if (name.size() != 12)return nullptr;

	return userService->searchUser_name(name);
}

std::shared_ptr<User> UserService::searchNick_name(const QString& nick_name )
{
	if (nick_name.size() > 36) {
		throw std::runtime_error("昵称过长");
		return nullptr;
	}
	else if (nick_name.size() == 0) {
		throw std::runtime_error("昵称为空");
		return nullptr;
	}

	return userService->searchNick_name(nick_name);
}


// 以下接口属于「账号自身流程」，不走管理页的超管闸门：
// register_user / modify_password 在登录页调用（此时还没登录，谈不上超管），
// modify_xxx 只允许改当前登录用户本人（isLoggedIn / isSelf 已校验），
// unsubscribe_self 是用户注销自己（id 从 ContextHolder 取 + 密码校验）。
bool UserService::register_user(const QString& account, const QString& password )
{
	if (account.size() == 0 || account.size() > 36)return false;
	// 登录页传进来的 account 就是昵称（账号由 CaptchaMaker 随机生成），昵称走同一套约束
	if (SensitiveWords::contains(account))return false;
	// 注册也要落 role_user（普通用户），否则该用户只有 remark 没绑定，权限系统表里是残缺的
	const bool ok = RoleUserDao::instance()->registerUserWithRole(account, password);
	if (ok) RedisCache::instance()->invalidateUsers();
	return ok;
}

bool UserService::modify_password(const QString& account, const QString& new_password )
{
	if (account.size() == 0 || account.size() > 36|| new_password.size()<8)return false;
	const bool ok = userService->modify_password(account, new_password);
	if (ok) RedisCache::instance()->invalidateUsers();
	return ok;
}

bool UserService::modify_nickName(const QString& nick_name )
{
	if (nick_name.size() == 0 || nick_name.size() > 36)return false;
	// 个人资料改昵称是账号自身流程，同样受敏感词约束
	if (SensitiveWords::contains(nick_name))return false;
	if (!ContextHolder::isLoggedIn())return false;
	const bool ok = userService->modify_nickName(ContextHolder::selfId(), nick_name);
	if (ok) RedisCache::instance()->invalidateUsers();
	return ok;
}

bool UserService::modify_avatar(qint32 id, const QByteArray& data, const QString& format)
{
    if (data.size() == 0)return false;
	// 只允许改自己的头像，判断收口在 ContextHolder
	if (!ContextHolder::isSelf(id))return false;
	auto path = Config::instance()->profilePath();
	auto filename= QString::number(id) + "." + format;
	QFile file(path +"/"+ filename);

	if (!file.open(QIODevice::WriteOnly)) {
		qDebug()<<file.errorString();
        		return false;
	}
	file.write(data);
	const bool ok = userService->modify_avatar(id, filename);
	if (ok) RedisCache::instance()->invalidateUsers();
	return ok;
}

bool UserService::modify_dateBirth(const QString& date_birth )
{
	if (!ContextHolder::isLoggedIn())return false;
	const bool ok = userService->modify_dateBirth(ContextHolder::selfId(), date_birth);
	if (ok) RedisCache::instance()->invalidateUsers();
	return ok;
}

bool UserService::modify_gender(const QString& gender )
{
	if (!ContextHolder::isLoggedIn())return false;
	const bool ok = userService->modify_gender(ContextHolder::selfId(), gender);
	if (ok) RedisCache::instance()->invalidateUsers();
	return ok;
}

bool UserService::modify_phoneNumber(const QString& phone_number )
{
	if( phone_number.size() != 11)return false;
	if (!ContextHolder::isLoggedIn())return false;
	const bool ok = userService->modify_phoneNumber(ContextHolder::selfId(), phone_number);
	if (ok) RedisCache::instance()->invalidateUsers();
	return ok;
}

bool UserService::unsubscribe_self(const QString& password)
{
	// 用户自己的功能：必须已登录，且 id 强制取当前登录用户，绝不接受外部传入，
	// 否则拿到别人的密码就能注销别人。密码本身由 Dao 在更新语句里校验。
	if (!ContextHolder::isLoggedIn() || password.isEmpty()) {
		return false;
	}
	// 注销是跨表写：user_state + role_user + remark 必须同事务，不能只改一张表
	const bool ok = userService && userService->unsubscribeUserWithRole(ContextHolder::selfId(), password);
	if (ok) RedisCache::instance()->invalidateUsers();
	return ok;
}

bool UserService::delete_user_by_id(qint32 id)
{
	// 删除用户是超级管理员专属权限。UI 层的拦截只负责体验，
	// 业务层必须再兜一道：即使别处直接调用、绕过界面也删不掉。
	if (!ContextHolder::isSuperAdmin()) {
		return false;
	}
	// 删除用户是跨表写：user_state + role_user + remark 必须同事务
	const bool ok = userService && userService->deleteUserWithRole(id);
	if (ok) RedisCache::instance()->invalidateUsers();
	return ok;
}
