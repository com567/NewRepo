#include "DatabaseMap.h"

#include <QDate>
#include <QVariant>

namespace {

	// creation_time 在库里可能是 DATE 也可能是 VARCHAR：
	// QVariant 里装 QDate 时直接 toString() 会受 locale 影响（可能变成「11月11日」），
	// 统一转成 yyyy-MM-dd 再交给界面显示。
	QString dateText(const QVariant& value)
	{
		const QDate date = value.toDate();
		if (date.isValid()) {
			return date.toString(QStringLiteral("yyyy-MM-dd"));
		}
		return value.toString();
	}

}   // namespace

namespace orm {
	namespace mysql {
		namespace user {
			std::shared_ptr<User>from(const QSqlQuery& query) {
				auto user = std::make_shared<User>();
				user->id = query.value("id").toInt();
				user->userName = query.value("user_name").toString();
				user->nickName = query.value("nick_name").toString();
				user->password = query.value("password").toString();
				if (query.value("gender").toString() == "男")
					user->gender = 1;
				else if (query.value("gender").toString() == "女")
					user->gender = 2;
				else
					user->gender = 0;
				user->dateBirth = query.value("date_birth").toString();
				user->avatar = query.value("avatar").toString();
				user->creationTime = query.value("creation_time").toString();
				user->creator = query.value("creator").toString();
				user->onlineTime = query.value("online_time").toString();
				user->remark = query.value("remark").toString();
				user->phoneNumber = query.value("phone_number").toString();
				user->user_state = query.value("user_state").toInt();
				user->is_unsubscribe = query.value("is_unsubscribe").toInt();
				return user;
			}

		}
		namespace menu {
			std::shared_ptr<Menu>from(const QSqlQuery& query) {
				auto menu = std::make_shared<Menu>();
				menu->function_id = query.value("function_id").toInt();
				menu->function_name = query.value("function_name").toString();
				menu->parent_id = query.value("parent_id").toInt();
				menu->order_num = query.value("order_num").toInt();
				menu->path = query.value("path").toString();
				menu->component = query.value("component").toString();
				menu->is_frame = query.value("is_frame").toInt();
				menu->menu_type = query.value("menu_type").toString();
				menu->is_visible = query.value("is_visible").toInt();
				menu->is_active = query.value("is_active").toInt();
				menu->perms = query.value("perms").toString();
				return menu;
			}
		}
		namespace dept {
			std::shared_ptr<Dept>from(const QSqlQuery& query) {
				auto dept = std::make_shared<Dept>();
				dept->dept_id = query.value("dept_id").toUInt();
				dept->dept_name = query.value("dept_name").toString();
				dept->order_num = static_cast<quint16>(query.value("order_num").toInt());
				dept->parent_id = query.value("parent_id").toUInt();
				dept->ancestors = query.value("ancestors").toString();
				dept->leader = query.value("leader").toString();
				dept->phone = query.value("phone").toString();
				dept->email = query.value("email").toString();
				dept->is_deleted = static_cast<quint8>(query.value("is_deleted").toInt());
				dept->is_active = static_cast<quint8>(query.value("is_active").toInt());
				dept->create_time = dateText(query.value("create_time"));
				dept->create_by = query.value("create_by").toString();
				dept->update_time = dateText(query.value("update_time"));
				dept->update_by = query.value("update_by").toString();
				dept->remark = query.value("remark").toString();
				return dept;
			}
		}
		namespace role {
			std::shared_ptr<Role>from(const QSqlQuery& query) {
				auto r = std::make_shared<Role>();
				r->role_id = query.value("role_id").toInt();
				r->role_name = query.value("role_name").toString();
				r->role_key = query.value("role_key").toString();
				r->role_sort = static_cast<quint8>(query.value("role_sort").toInt());
				r->creation_time = dateText(query.value("creation_time"));
				r->creator = query.value("creator").toString();
				r->update_by = query.value("update_by").toString();
				r->user_state = static_cast<quint8>(query.value("user_state").toInt());
				r->is_unsubscribe = static_cast<quint8>(query.value("is_unsubscribe").toInt());
				r->remark = query.value("remark").toString();
				return r;
			}
		}
	}
}
