#include "UserDao.h"
#include "ContextHolder.h"
#include "DatabaseMap.h"
#include "Common/Utils/CaptchaMaker.h"
#include "SqlBuilder.hpp"
#include <QDateTime>
#include <QSqlError>

namespace {
	//三个 search 入口共用的条件拼装：值全部走占位符，防注入
	void applyFilters(SqlSelectBuilder& sb, const QString& keyword, const QString& gender, const QString& remark)
	{
		if (!keyword.isEmpty()) {
			sb.whereLikeAny({ "user_name", "nick_name" }, keyword);
		}
		if (!gender.isEmpty()) {
			sb.whereEq("gender", gender);
		}
		if (!remark.isEmpty()) {
			sb.whereEq("remark", remark);
		}
	}
}

UserDao::UserDao()
{}

UserDao::~UserDao()
{}


QList<std::shared_ptr<User>> UserDao::UserList(int max_size,const QSqlDatabase& con)
{
    SqlSelectBuilder sb("Taoist_temple_user");
    if (!sb.exec(con)) {
        qDebug() << "UserDao::UserList error";
        return {};
    }

    QList<std::shared_ptr<User>> userList;
    while (sb.query().next() && userList.size() < max_size) {
        auto user = orm::mysql::user::from(sb.query());
        userList.append(user);
    }
    return userList;
}

QList<std::shared_ptr<User>> UserDao::search_users(int max_size,
	const QString& keyword,
	const QString& gender,
	const QString& remark,
	const QSqlDatabase& con)
{
    //按"传了哪个条件"组合查询，值全部走占位符，防注入
    SqlSelectBuilder sb("Taoist_temple_user");
    applyFilters(sb, keyword, gender, remark);

    if (!sb.exec(con)) {
        qDebug() << "UserDao::search_users error";
        return {};
    }

    QList<std::shared_ptr<User>> userList;
    while (sb.query().next() && userList.size() < max_size) {
        auto user = orm::mysql::user::from(sb.query());
        userList.append(user);
    }
    return userList;
}

QList<std::shared_ptr<User>> UserDao::search_users_page(int page, int pageSize, int max_size,
    const QString& keyword,
    const QString& gender,
    const QString& remark,
    bool desc,
    const QSqlDatabase& con)
{
    const int size = qMax(1, pageSize);
    const int offset = (qMax(1, page) - 1) * size;

    SqlSelectBuilder sb("Taoist_temple_user");
    applyFilters(sb, keyword, gender, remark);
    //排序必须走 SQL：分页后每页只取一段，客户端排序会把页间顺序打乱
    sb.orderBy("id", !desc)
        .limit(size)
        .offset(offset);

    if (!sb.exec(con)) {
        qDebug() << "UserDao::search_users_page error";
        return {};
    }

    QList<std::shared_ptr<User>> userList;
    //max_size 是"最多可见多少条"的窗口，最后一页超出窗口的部分要截掉
    const int remain = qMax(0, max_size - offset);
    while (sb.query().next() && userList.size() < remain) {
        userList.append(orm::mysql::user::from(sb.query()));
    }
    return userList;
}

qint64 UserDao::search_users_count(int max_size,
    const QString& keyword,
    const QString& gender,
    const QString& remark,
    const QSqlDatabase& con)
{
    SqlSelectBuilder sb("Taoist_temple_user");
    applyFilters(sb, keyword, gender, remark);

    //口径和分页查询一致：可见窗口外的记录不算进总条数
    return qMin(sb.count(con), static_cast<qint64>(max_size));
}

std::shared_ptr<User> UserDao::searchUser_name(const QString& name, const QSqlDatabase& con)
{
    SqlSelectBuilder sb("Taoist_temple_user");
    sb.whereEq("user_name", name);
    if (!sb.exec(con)) {
        qDebug() << "UserDao::searchUser_name error";
        return {};
    }

    if (!sb.query().next()) {
        return {};
    }
    return orm::mysql::user::from(sb.query());
}

std::shared_ptr<User> UserDao::searchNick_name(const QString& nickname, const QSqlDatabase& con)
{
    SqlSelectBuilder sb("Taoist_temple_user");
    sb.whereEq("nick_name", nickname);
    if (!sb.exec(con)) {
        qDebug() << "UserDao::searchNick_name error";
        return {};
    }

    if (!sb.query().next()) {
        return {};
    }
    return orm::mysql::user::from(sb.query());
}

std::shared_ptr<User> UserDao::searchPhone(const QString& phone, const QSqlDatabase& con)
{
    SqlSelectBuilder sb("Taoist_temple_user");
    sb.whereEq("phone_number", phone);
    if (!sb.exec(con)) {
        qDebug() << "UserDao::searchPhone error";
        return {};
    }

    if (!sb.query().next()) {
        return {};
    }
    return orm::mysql::user::from(sb.query());
}

bool UserDao::insert_user(const std::shared_ptr<User>& user, const QSqlDatabase& con)
{
    if (!user)
        return false;

    //实体 gender 是 qint8(0空/1男/2女)，库里存字符串，和 update_user 保持同一口径
    QString genderStr;
    if (user->gender == 1) genderStr = QStringLiteral("男");
    else if (user->gender == 2) genderStr = QStringLiteral("女");

    //手机号 / 生日 / 备注是唯一索引或 DATE 列，空值写 SQL NULL 而不是空串
    QVariant phone = user->phoneNumber.isEmpty() ? QVariant() : QVariant(user->phoneNumber);
    QVariant birth = user->dateBirth.isEmpty() ? QVariant() : QVariant(user->dateBirth);
    QVariant remark = user->remark.isEmpty() ? QVariant() : QVariant(user->remark);

    SqlInsertBuilder ins("Taoist_temple_user");
    ins.set("user_name", user->userName)
        .set("nick_name", user->nickName)
        .set("password", user->password)
        .set("gender", genderStr)
        .set("date_birth", birth)
        .set("phone_number", phone)
        .set("creation_time", user->creationTime)
        .set("creator", user->creator)
        .set("online_time", QDateTime::currentDateTime().toString("yyyy-MM-dd HH时"))
        .set("remark", remark)
        .set("user_state", user->user_state)
        .set("is_unsubscribe", 1);
    if (!ins.exec(con)) {
        qDebug() << "UserDao::insert_user error";
        return false;
    }
    // 自增 id 回填：新增用户后要立刻写 role_user（权限绑定），拿不到主键就没法绑
    const QVariant newId = ins.lastInsertId();
    if (newId.isValid()) {
        user->id = newId.toInt();
    }
    return true;
}

bool UserDao::update_user(const std::shared_ptr<User>& user, const QSqlDatabase& con)
{
    if (!user)
        return false;

    //实体 gender 是 qint8(0空/1男/2女)，库里存字符串，写回要做映射
    QString genderStr;
    if (user->gender == 1) genderStr = QStringLiteral("男");
    else if (user->gender == 2) genderStr = QStringLiteral("女");

    //手机号有唯一索引：清空要写 SQL NULL 而不是空串（多个 NULL 合法，多个 "" 会撞索引）
    QVariant phone = user->phoneNumber.isEmpty() ? QVariant() : QVariant(user->phoneNumber);
    //date_birth 是 DATE 列，空值同样写 NULL
    QVariant birth = user->dateBirth.isEmpty() ? QVariant() : QVariant(user->dateBirth);
    QVariant remark = user->remark.isEmpty() ? QVariant() : QVariant(user->remark);

    SqlUpdateBuilder up("Taoist_temple_user");
    up.set("nick_name", user->nickName)
        .set("gender", genderStr)
        .set("date_birth", birth)
        .set("phone_number", phone)
        .set("remark", remark)
        .set("user_state", user->user_state)
        .whereEq("id", user->id);
    if (!up.exec(con)) {
        qDebug() << "UserDao::update_user error";
        return false;
    }
    return true;
}

bool UserDao::is_admin(qint32 id, const QSqlDatabase& con)
{
	SqlSelectBuilder sb("Taoist_temple_user");
	sb.whereEq("id", id);
	if (!sb.exec(con) || !sb.query().next()) {
		qDebug() << "UserDao::is_admin error";
		return false;
	}
	auto user = orm::mysql::user::from(sb.query());
	return ContextHolder::isSuperAdminRole(user->remark);
}

bool UserDao::register_user(const QString& account, const QString& password, const QSqlDatabase& con, qint32* newId)
{
    // 账号随机生成（自注册不让人填账号），昵称才是登录页传进来的 account
    const QString generated = CaptchaMaker::RandomAccount();
    SqlInsertBuilder ins("Taoist_temple_user");
    ins.set("user_name", generated)
        .set("nick_name", account)
        .set("password", password)
        .set("creation_time", QDateTime::currentDateTime().toString("yyyy-MM-dd"))
        .set("creator", account)
        .set("online_time", QDateTime::currentDateTime().toString("yyyy-MM-dd HH时"));

    if (!ins.exec(con)) {
        qDebug() << "UserDao::register_user error";
        return false;
    }
    // 注册后要绑默认角色（role_user），把自增 id 交回调用方在同一事务里写
    if (newId) {
        const QVariant id = ins.lastInsertId();
        *newId = id.isValid() ? id.toInt() : 0;
    }
    return true;
}

bool UserDao::modify_password(const QString& account, const QString& new_password, const QSqlDatabase& con)
{
    SqlUpdateBuilder up("Taoist_temple_user");
    up.set("password", new_password).whereEq("user_name", account);
    if (!up.exec(con)) {
        qDebug() << "UserDao::modify_password error";
        return false;
    }
    return true;
}

bool UserDao::modify_nickName(qint32 id, const QString& nick_name, const QSqlDatabase& con)
{
    SqlUpdateBuilder up("Taoist_temple_user");
    up.set("nick_name", nick_name).whereEq("id", id);
    if (!up.exec(con)) {
        qDebug() << "UserDao::modify_nickName error";
        return false;
    }
    return true;
}

bool UserDao::modify_avatar(qint32 id, const QString& avatar, const QSqlDatabase& con)
{
    SqlUpdateBuilder up("Taoist_temple_user");
    up.set("avatar", avatar).whereEq("id", id);
    if (!up.exec(con)) {
        qDebug() << "UserDao::modify_avatar error";
        return false;
    }
    return true;
}

bool UserDao::modify_dateBirth(qint32 id, const QString& date_birth, const QSqlDatabase& con)
{
    SqlUpdateBuilder up("Taoist_temple_user");
    up.set("date_birth", date_birth).whereEq("id", id);
    if (!up.exec(con)) {
        qDebug() << "UserDao::modify_dateBirth error";
        return false;
    }
    return true;
}

bool UserDao::modify_gender(qint32 id, const QString& gender, const QSqlDatabase& con)
{
    SqlUpdateBuilder up("Taoist_temple_user");
    up.set("gender", gender).whereEq("id", id);
    if (!up.exec(con)) {
        qDebug() << "UserDao::modify_gender error";
        return false;
    }
    return true;
}

bool UserDao::modify_phoneNumber(qint32 id, const QString& phone_number, const QSqlDatabase& con)
{
    SqlUpdateBuilder up("Taoist_temple_user");
    up.set("phone_number", phone_number).whereEq("id", id);
    if (!up.exec(con)) {
        qDebug() << "UserDao::modify_phoneNumber error";
        return false;
    }
    return true;
}

bool UserDao::modify_remark(qint32 id, const QString& remark, const QSqlDatabase& con)
{
    // remark 是 NULL 表示没有特殊角色；多个 NULL 合法，别写空串
    QVariant value = remark.isEmpty() ? QVariant() : QVariant(remark);
    SqlUpdateBuilder up("Taoist_temple_user");
    up.set("remark", value).whereEq("id", id);
    if (!up.exec(con)) {
        qDebug() << "UserDao::modify_remark error";
        return false;
    }
    return true;
}

bool UserDao::delete_user_by_id(qint32 id, const QSqlDatabase& con)
{
	// 伪删除：不再 DELETE 整行，只把状态置 0（= 禁用）。
	// 保留用户行是为了能追溯创建记录/头像等关联数据，也留了恢复余地；
	// 上层接口名沿用 delete_*，但语义已经变成「停用」。
	SqlUpdateBuilder up("Taoist_temple_user");
	up.set("user_state", 0).whereEq("id", id);
	if (!up.exec(con)) {
		qDebug() << "UserDao::delete_user_by_id error";
		return false;
	}
	return true;
}

bool UserDao::deleteUserWithRole(qint32 id, const QSqlDatabase& con)
{
	if (id <= 0) {
		return false;
	}
	QSqlDatabase db = con;
	if (!db.transaction()) {
		qDebug() << "UserDao::deleteUserWithRole transaction failed:" << db.lastError().text();
		return false;
	}

	// 1) 伪删除用户（保留行，便于追溯）
	if (!delete_user_by_id(id, db)) {
		db.rollback();
		return false;
	}
	// 2) 清掉 role_user 绑定；一个用户只允许一个角色，这里按 user_id 删全
	QSqlQuery del(db);
	if (!del.prepare(QStringLiteral("DELETE FROM role_user WHERE user_id = ?"))) {
		db.rollback();
		return false;
	}
	del.addBindValue(id);
	if (!del.exec()) {
		qDebug() << "UserDao::deleteUserWithRole del role_user failed:" << del.lastError().text();
		db.rollback();
		return false;
	}
	// 3) 清 remark，回落普通用户
	if (!modify_remark(id, QString(), db)) {
		db.rollback();
		return false;
	}

	if (!db.commit()) {
		db.rollback();
		return false;
	}
	return true;
}

bool UserDao::unsubscribe_user(qint32 id, const QString& password, const QSqlDatabase& con)
{
	if (id <= 0 || password.isEmpty()) {
		return false;
	}

	// 一条 SQL 同时完成「验密码 + 伪删除」：
	// - 密码放进 WHERE，比对在数据库里做，不把密码读回内存；项目现在就是明文存库
	//   （register_user / LoginPage 都直接等值比对），所以这里保持一致，不擅自引入哈希；
	// - user_state <> 0 保证只处理在册用户，重复注销不会再改一行；
	// - numRowsAffected() 是判定成败的关键：密码错 / 用户不存在 / 已注销都是 0 行 → false；
	// - 校验和更新原子完成，避免「先 SELECT 验密码、再 UPDATE」之间被改密码（TOCTOU）。
	// 没用 SqlUpdateBuilder 是因为它不暴露受影响行数，无法区分「密码错」和「成功」。
	QSqlQuery query(con);
	query.prepare(QStringLiteral(
		"UPDATE Taoist_temple_user SET user_state = 0 "
		"WHERE id = ? AND password = ? AND user_state <> 0"));
	query.addBindValue(id);
	query.addBindValue(password);
	if (!query.exec()) {
		qDebug() << "UserDao::unsubscribe_user error:" << query.lastError().text();
		return false;
	}
	return query.numRowsAffected() > 0;
}

bool UserDao::unsubscribeUserWithRole(qint32 id, const QString& password, const QSqlDatabase& con)
{
	if (id <= 0 || password.isEmpty()) {
		return false;
	}
	QSqlDatabase db = con;
	if (!db.transaction()) {
		qDebug() << "UserDao::unsubscribeUserWithRole transaction failed:" << db.lastError().text();
		return false;
	}

	// 1) 一条 SQL 完成「验密码 + 伪删除」，numRowsAffected=0 视为失败（密码错/已注销）
	QSqlQuery query(db);
	query.prepare(QStringLiteral(
		"UPDATE Taoist_temple_user SET user_state = 0 "
		"WHERE id = ? AND password = ? AND user_state <> 0"));
	query.addBindValue(id);
	query.addBindValue(password);
	if (!query.exec() || query.numRowsAffected() <= 0) {
		db.rollback();
		return false;
	}
	// 2) 清 role_user + remark
	QSqlQuery del(db);
	if (!del.prepare(QStringLiteral("DELETE FROM role_user WHERE user_id = ?"))) {
		db.rollback();
		return false;
	}
	del.addBindValue(id);
	if (!del.exec()) {
		db.rollback();
		return false;
	}
	if (!modify_remark(id, QString(), db)) {
		db.rollback();
		return false;
	}

	if (!db.commit()) {
		db.rollback();
		return false;
	}
	return true;
}
