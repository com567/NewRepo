#pragma once
#include<QSqlDatabase>
#include<QSqlError>
#include<QSqlQuery>
#include<QThread>

/*
 * 每个线程用自己的连接名：Qt 的 QSqlDatabase 只能在创建它的线程里使用，
 * 后台写库任务（QThreadPool）必须自带连接，不能复用 GUI 线程那条。
 * 同一个线程内复用已打开的连接，避免每次 addDatabase 同名都重建连接。
 */

inline QSqlDatabase getConnection(const QString& con_name = "我是牢大")
{
	const QString name = con_name + QStringLiteral("@")
		+ QString::number(quintptr(QThread::currentThreadId()), 16);
	if (QSqlDatabase::contains(name)) {
		auto existing = QSqlDatabase::database(name, false);
		if (existing.isValid() && existing.isOpen()) {
			return existing;
		}
	}

	auto con = QSqlDatabase::addDatabase("QMYSQL", name);
	con.setHostName("43.138.243.7");
	con.setPort(3306);
	con.setUserName("fu");
	con.setPassword("123456aA");
	con.setDatabaseName("hdy_student_manager");
	if (!con.open())
	{
		qDebug() << "Failed to connect to database:" << con.lastError().text()
			<< "connection:" << name;
	}
	return con;
}
