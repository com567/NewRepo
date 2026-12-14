#pragma once
#include "Common/Base/Singleton.hpp"
#include "SqlConnection.hpp"
#include "Domain/Entity/User.hpp"
#include <QSqlDatabase>
#include <QSqlQuery>

class UserDao : public Singleton<UserDao>
{
	friend class Singleton<UserDao>;
public:
	UserDao();
	~UserDao();

	QList<std::shared_ptr<User>> UserList(int max_size, const QSqlDatabase& con = getConnection());

	// keyword 模糊匹配 user_name / nick_name，gender / remark 精确匹配；
	// 空串表示不启用该条件，多条件 AND
	QList<std::shared_ptr<User>> search_users(int max_size,
		const QString& keyword = QString(),
		const QString& gender = QString(),
		const QString& remark = QString(),
		const QSqlDatabase& con = getConnection());

	// page 从 1 开始，按 id 排序（desc 降序）；页尾超出 max_size 窗口的部分截断。
	// count 口径与分页一致，同样封顶 max_size。
	QList<std::shared_ptr<User>> search_users_page(int page, int pageSize, int max_size,
		const QString& keyword = QString(),
		const QString& gender = QString(),
		const QString& remark = QString(),
		bool desc = false,
		const QSqlDatabase& con = getConnection());
	qint64 search_users_count(int max_size,
		const QString& keyword = QString(),
		const QString& gender = QString(),
		const QString& remark = QString(),
		const QSqlDatabase& con = getConnection());

	std::shared_ptr<User> searchUser_name(const QString& name, const QSqlDatabase& con = getConnection());
	std::shared_ptr<User> searchNick_name(const QString& phone, const QSqlDatabase& con = getConnection());
	std::shared_ptr<User> searchPhone(const QString& phone, const QSqlDatabase& con = getConnection());

	// 管理端新增/编辑：id 自增，字段校验由 Service 负责。
	// insert_user 成功后会把握到的自增 id 回填到 user->id（同事务写 role_user 必须用它）
	bool insert_user(const std::shared_ptr<User>& user, const QSqlDatabase& con = getConnection());
	bool update_user(const std::shared_ptr<User>& user, const QSqlDatabase& con = getConnection());
	bool is_admin(qint32 id, const QSqlDatabase& con = getConnection());

	// 自注册（登录页）：账号由 CaptchaMaker 随机生成，account 传的是昵称。
	// newId 非空时回填自增 id，供调用方在同一事务里绑默认角色（role_user）。
	bool register_user(const QString& account, const QString& password, const QSqlDatabase& con = getConnection(),
		qint32* newId = nullptr);
	bool modify_password(const QString& account, const QString& new_password, const QSqlDatabase& con = getConnection());
	bool modify_nickName(qint32 id, const QString& nick_name, const QSqlDatabase& con = getConnection());
	bool modify_avatar(qint32 id, const QString& avatar, const QSqlDatabase& con = getConnection());
	bool modify_dateBirth(qint32 id, const QString& date_birth, const QSqlDatabase& con = getConnection());
	bool modify_gender(qint32 id, const QString& gender, const QSqlDatabase& con = getConnection());
	bool modify_phoneNumber(qint32 id, const QString& phone_number, const QSqlDatabase& con = getConnection());

	// 角色分配用：只改 remark，空串写 SQL NULL（回落普通用户）。收显式 con 以便跨表事务
	bool modify_remark(qint32 id, const QString& remark, const QSqlDatabase& con = getConnection());

	// 伪删除：不删整行，只把 user_state 置 0（语义即「停用」）
	bool delete_user_by_id(qint32 id, const QSqlDatabase& con = getConnection());

	// 停用 / 注销的完整流程（同一事务）：user_state=0 + 清 role_user + 清 remark。
	// 注销额外校验本人密码；密码错/不存在/已注销都返回 false，不触碰关联表。
	bool deleteUserWithRole(qint32 id, const QSqlDatabase& con = getConnection());
	bool unsubscribe_user(qint32 id, const QString& password, const QSqlDatabase& con = getConnection());
	bool unsubscribeUserWithRole(qint32 id, const QString& password, const QSqlDatabase& con = getConnection());
};
