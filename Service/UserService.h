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
	/*bool delete_user(const QString& password );*/
	bool delete_user_by_id(qint32 id);

	//管理员编辑用户：整行更新，昵称/手机号占用和格式校验失败会抛 std::runtime_error
	bool updateUser(const std::shared_ptr<User>& user);


private:
	// 能看到多少条数据：超级管理员 5000，其他人 500
	int maxCount();
	std::shared_ptr<UserDao> userService{ UserDao::instance() };
};
