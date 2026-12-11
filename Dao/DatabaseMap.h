#pragma once
#include"Domain/Entity/User.hpp"
#include"Domain/Entity/Menu.hpp"
#include"Domain/Entity/Role.hpp"
#include"Domain/Entity/Dept.hpp"
#include<QSqlQuery>
#include<iostream>
#include<memory>

namespace orm {
		namespace mysql {
			namespace user {
				std::shared_ptr<User>from(const QSqlQuery& query);

			}
			namespace menu {
				std::shared_ptr<Menu>from(const QSqlQuery& query);
			}
			namespace role {
				std::shared_ptr<Role>from(const QSqlQuery& query);
			}
			namespace dept {
				std::shared_ptr<Dept>from(const QSqlQuery& query);
			}
		}

	}



