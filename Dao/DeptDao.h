#pragma once

#include "Common/Base/Singleton.hpp"
#include "SqlConnection.hpp"
#include "Domain/Entity/Dept.hpp"
#include <QHash>
#include <QList>
#include <QSqlDatabase>

/*
 * 部门表数据访问层。所有方法都接受显式连接，方便后台线程和测试用
 * 独立的 QSqlDatabase（QSQLITE :memory:）跑，不连远程 MySQL。
 */
class DeptDao : public Singleton<DeptDao>
{
	friend class Singleton<DeptDao>;
public:
	// 未删除的全部部门，按 parent_id / order_num / dept_id 排好序，树由 Service 内存拼装
	QList<std::shared_ptr<Dept>> GetAllDepts(const QSqlDatabase& con = getConnection());

	std::shared_ptr<Dept> GetDeptById(quint32 id, const QSqlDatabase& con = getConnection());
	std::shared_ptr<Dept> NameSearch(const QString& name, const QSqlDatabase& con = getConnection());

	// 在 [lo, hi] 段内找第一个空闲 ID；段满抛异常，由调用方回滚事务
	quint32 NextFreeId(quint32 lo, quint32 hi, const QSqlDatabase& con = getConnection());

	/*
	 * 同级已用的最大显示顺序（order_num）。**不过滤 is_deleted**：
	 * 显示顺序按「第几个添加」累计，删掉的部门仍然占着它的号，
	 * 新增一律排到末尾，不会因为中间删过一个就复用它的位置。
	 * 没有同级部门时返回 0，调用方 +1 即从 1 开始。
	 */
	quint16 MaxOrderNum(quint32 parentId, const QSqlDatabase& con = getConnection());
	// 一次拿到所有父节点各自的 MaxOrderNum，供页面加载时随全量树一起取（一条 SQL）
	QHash<quint32, quint16> GetMaxOrderNums(const QSqlDatabase& con = getConnection());

	bool insertDept(const std::shared_ptr<Dept>& dept, const QSqlDatabase& con = getConnection());
	// 同一事务里算 ID 并插入，成功后 dept_id 回填；避免并发重号
	bool insertDeptWithId(const std::shared_ptr<Dept>& dept, quint32 lo, quint32 hi,
		const QSqlDatabase& con = getConnection());
	bool updateDept(const std::shared_ptr<Dept>& dept, const QSqlDatabase& con = getConnection());

	// 伪删除：整批置 is_deleted=1，同一事务完成；整行保留便于审计
	bool softDeleteDepts(const QList<quint32>& ids, const QString& updateBy,
		const QSqlDatabase& con = getConnection());
};
