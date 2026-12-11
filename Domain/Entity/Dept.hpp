#pragma once

#include <QList>
#include <QString>
#include <memory>

/*
 * 部门表 dept（三级结构）：
 *   一级 = 总公司，固定 ID 1；
 *   二级 = 分公司，ID 段 [2, 50]；
 *   三级 = 大型部门，ID 段 [51, UINT32_MAX]。
 * 三级以下（小型部门）由分公司自行管理，不入库。
 */
struct Dept {
	quint32 dept_id{ 0 };
	QString dept_name;
	quint16 order_num{ 0 };
	quint32 parent_id{ 0 };
	QString ancestors;
	QString leader;
	QString phone;
	QString email;
	quint8 is_deleted{ 0 };
	quint8 is_active{ 1 };
	QString create_time;
	QString create_by;
	QString update_time;
	QString update_by;
	QString remark;

	QList<std::shared_ptr<Dept>> children;
};
