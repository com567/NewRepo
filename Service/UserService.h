#pragma once
#include "Dao/UserDao.h"
class UserService :public Singleton<UserService>
{
	friend class Singleton<UserService>;
public:
	UserService();
	~UserService();


	QList<std::shared_ptr<User>> UserList();
	/*
	 * 组合查询（搜索栏 + 筛选栏联合使用）：
	 * keyword 模糊匹配账号/昵称，gender / remark 精确匹配，空串表示不过滤。
	 */
	QList<std::shared_ptr<User>> search_users(const QString& keyword,
		const QString& gender = QString(),
		const QString& remark = QString());

	//分页查询：page 从 1 开始，desc = true 时按 id 降序
	QList<std::shared_ptr<User>> search_users_page(int page, int pageSize,
		const QString& keyword = QString(),
		const QString& gender = QString(),
		const QString& remark = QString(),
		bool desc = false);

	//同条件下的总条数（已封顶在 maxCount）
	qint64 search_users_count(const QString& keyword = QString(),
		const QString& gender = QString(),
		const QString& remark = QString());
	std::shared_ptr<User> searchUser_name(const QString& name );
	std::shared_ptr<User> searchNick_name(const QString& nick_name);
	bool register_user(const QString& account, const QString& password );
	bool modify_password(const QString& account, const QString& new_password );
	bool modify_nickName(const QString& nick_name );
	bool modify_avatar(qint32 id, const QByteArray& data, const QString& format = "jpg");
	bool modify_dateBirth(const QString& date_birth );
	bool modify_gender(const QString& gender );
	bool modify_phoneNumber(const QString& phone_number );
	/*
	 * 注销当前登录用户自己的账号：UI 只传密码，id 从 ContextHolder 取，
	 * 接口层面就杜绝「传别人 id 去注销别人」。底层调 UserDao::unsubscribe_user
	 * 验密码 + 伪删除。这是账号自身流程，不归管理模块的超管闸门管。
	 */
	bool unsubscribe_self(const QString& password);
	bool delete_user_by_id(qint32 id);

	//管理员新增用户（超管专属）：全字段写入，账号/昵称/手机号占用及格式校验失败抛 std::runtime_error
	bool insertUser(const std::shared_ptr<User>& user);

	//管理员编辑用户：整行更新，昵称/手机号占用和格式校验失败会抛 std::runtime_error
	bool updateUser(const std::shared_ptr<User>& user);


private:
	// 能看到多少条数据：超级管理员不限（INT_MAX），普通用户 500
	int maxCount();
	std::shared_ptr<UserDao> userService{ UserDao::instance() };
};
