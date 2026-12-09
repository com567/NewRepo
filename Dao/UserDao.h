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
	
	QList<std::shared_ptr<User>> UserList(int max_size,const QSqlDatabase& con = getConnection());
	/*
	 * 组合查询：keyword 模糊匹配 user_name / nick_name，gender / remark 精确匹配。
	 * 传空串表示该条件不生效，多个条件之间是 AND 关系（搜索栏 + 筛选栏联合使用就靠它）。
	 */
	QList<std::shared_ptr<User>> search_users(int max_size,
		const QString& keyword = QString(),
		const QString& gender = QString(),
		const QString& remark = QString(),
		const QSqlDatabase& con = getConnection());

	/*
	 * 分页查询：page 从 1 开始，按 id 升序（desc = true 时降序）。
	 * 返回第 page 页的数据；页尾超出 max_size 可见窗口的部分会被截断。
	 */
	QList<std::shared_ptr<User>> search_users_page(int page, int pageSize, int max_size,
		const QString& keyword = QString(),
		const QString& gender = QString(),
		const QString& remark = QString(),
		bool desc = false,
		const QSqlDatabase& con = getConnection());

	//同条件下的总条数（同样封顶在 max_size，和 search_users_page 口径一致）
	qint64 search_users_count(int max_size,
		const QString& keyword = QString(),
		const QString& gender = QString(),
		const QString& remark = QString(),
		const QSqlDatabase& con = getConnection());

	std::shared_ptr<User> searchUser_name(const QString&name,const QSqlDatabase&con = getConnection());
    std::shared_ptr<User> searchNick_name(const QString&phone, const QSqlDatabase& con = getConnection());
	std::shared_ptr<User> searchPhone(const QString& phone, const QSqlDatabase& con = getConnection());

	//管理员新增用户：全字段写入，id 由库自增；账号/昵称/密码等校验由 Service 层负责
	bool insert_user(const std::shared_ptr<User>& user, const QSqlDatabase& con = getConnection());

	//管理员编辑用户：一次更新可修改字段（昵称/性别/生日/手机号/身份/状态），按 id 定位
	bool update_user(const std::shared_ptr<User>& user, const QSqlDatabase& con = getConnection());

	bool is_admin(qint32 id, const QSqlDatabase& con = getConnection());

	bool register_user(const QString& account,const QString& password,const QSqlDatabase& con = getConnection());
	bool modify_password(const QString& account, const QString& new_password, const QSqlDatabase& con = getConnection());
	bool modify_nickName(qint32 id,const QString& nick_name, const QSqlDatabase& con = getConnection());
	bool modify_avatar(qint32 id,const QString& avatar, const QSqlDatabase& con = getConnection());
	bool modify_dateBirth(qint32 id,const QString& date_birth, const QSqlDatabase& con = getConnection());
	bool modify_gender(qint32 id,const QString& gender, const QSqlDatabase& con = getConnection());
	bool modify_phoneNumber(qint32 id,const QString& phone_number, const QSqlDatabase& con = getConnection());
	//角色分配用：只改 remark；空串写 SQL NULL（回落普通用户）。接受显式 con 以便跨表事务
	bool modify_remark(qint32 id, const QString& remark, const QSqlDatabase& con = getConnection());
	//伪删除：不 DELETE 整行，只把 user_state 置 0。函数名沿用上层接口，语义已是「停用」
	bool delete_user_by_id(qint32 id, const QSqlDatabase& con = getConnection());

	/*
	 * 停用用户的完整流程（同一事务）：
	 *   1. Taoist_temple_user.user_state = 0
	 *   2. DELETE FROM role_user WHERE user_id = ?（清掉角色绑定）
	 *   3. 清空 remark（回落普通用户，保证「分配」弹窗反映真实状态）
	 * 任一步失败全回滚。上层 delete_user_by_id 应改调本方法，避免只改一张表。
	 */
	bool deleteUserWithRole(qint32 id, const QSqlDatabase& con = getConnection());

	/*
	 * 注销用户（用户自己的功能）：必须输入本人密码验证身份，通过后同样伪删除（user_state 置 0）。
	 */
	bool unsubscribe_user(qint32 id, const QString& password, const QSqlDatabase& con = getConnection());

	/*
	 * 注销完整流程（同一事务）：验密码 + user_state = 0 + 清 role_user + 清 remark。
	 * 密码错 / 用户不存在 / 已注销都返回 false，不触碰关联表。
	 */
	bool unsubscribeUserWithRole(qint32 id, const QString& password, const QSqlDatabase& con = getConnection());

};

