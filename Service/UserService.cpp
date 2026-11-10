#include "UserService.h"
#include "ContextHolder.h"
#include "Common/Config/Config.h"
#include <QFile>
#include <QRegularExpression>
#include <stdexcept>

UserService::UserService()
	:userService(UserDao::instance())
{
}

UserService::~UserService()
{
}

int UserService::maxCount()
{
	auto user = ContextHolder::instance()->getSelf();
	if (!user)return 0;
	return (user->remark == "超级管理员") ? 5000 : 500;
}

bool UserService::updateUser(const std::shared_ptr<User>& user)
{
	if (!user) {
		throw std::runtime_error("user is null");
	}
	if (user->nickName.isEmpty()) {
		throw std::runtime_error("昵称不能为空");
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
	return userService->update_user(user);
}

QList<std::shared_ptr<User>> UserService::UserList()
{
	return userService->search_users(maxCount());
}

QList<std::shared_ptr<User>> UserService::search_users(const QString& keyword, const QString& gender, const QString& remark)
{
	return userService->search_users(maxCount(), keyword, gender, remark);
}

QList<std::shared_ptr<User>> UserService::search_users_page(int page, int pageSize,
	const QString& keyword, const QString& gender, const QString& remark, bool desc)
{
	return userService->search_users_page(page, pageSize, maxCount(), keyword, gender, remark, desc);
}

qint64 UserService::search_users_count(const QString& keyword, const QString& gender, const QString& remark)
{
	return userService->search_users_count(maxCount(), keyword, gender, remark);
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


bool UserService::register_user(const QString& account, const QString& password )
{
	if (account.size() == 0 || account.size() > 36)return false;
	return userService->register_user(account, password);
}

bool UserService::modify_password(const QString& account, const QString& new_password )
{
	if (account.size() == 0 || account.size() > 36|| new_password.size()<8)return false;
	return userService->modify_password(account, new_password);
}

bool UserService::modify_nickName(const QString& nick_name )
{
	if (nick_name.size() == 0 || nick_name.size() > 36)return false;
	auto user=ContextHolder::instance()->getSelf();
	return userService->modify_nickName(user->id,nick_name);
}

bool UserService::modify_avatar(qint32 id, const QByteArray& data, const QString& format)
{
    if (data.size() == 0)return false;
	auto user = ContextHolder::instance()->getSelf();
    if (user->id != id)return false;
	auto path = Config::instance()->profilePath();
	auto filename= QString::number(id) + "." + format;
	QFile file(path +"/"+ filename);

	if (!file.open(QIODevice::WriteOnly)) {
		qDebug()<<file.errorString();
        		return false;
	}
	file.write(data);
	return userService->modify_avatar(id,filename);
}

bool UserService::modify_dateBirth(const QString& date_birth )
{
	auto user = ContextHolder::instance()->getSelf();
	return userService->modify_dateBirth(user->id,date_birth);
}

bool UserService::modify_gender(const QString& gender )
{
	auto user = ContextHolder::instance()->getSelf();
	return userService->modify_gender(user->id,gender);
}

bool UserService::modify_phoneNumber(const QString& phone_number )
{
	if( phone_number.size() != 11)return false;
	auto user = ContextHolder::instance()->getSelf();
	return userService->modify_phoneNumber(user->id,phone_number);
}

//bool UserService::delete_user(const QString& password )
//{
//	return userService->delete_user(password);
//}

bool UserService::delete_user_by_id(qint32 id)
{
	return userService && userService->delete_user_by_id(id);
}
