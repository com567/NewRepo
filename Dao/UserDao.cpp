#include "UserDao.h"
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

bool UserDao::register_user(const QString& account, const QString& password, const QSqlDatabase& con)
{
    SqlInsertBuilder ins("Taoist_temple_user");
    ins.set("user_name", CaptchaMaker::RandomAccount())
        .set("nick_name", account)
        .set("password", password)
        .set("creation_time", QDateTime::currentDateTime().toString("yyyy-MM-dd"))
        .set("creator", account)
        .set("online_time", QDateTime::currentDateTime().toString("yyyy-MM-dd HH时"));

    if (!ins.exec(con)) {
        qDebug() << "UserDao::register_user error";
        return false;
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

bool UserDao::delete_user_by_id(qint32 id, const QSqlDatabase& con)
{
	SqlDeleteBuilder del("Taoist_temple_user");
	return del.whereEq("id", id).exec(con);
}
