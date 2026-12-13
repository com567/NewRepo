#pragma once

#include "Common/Base/Singleton.hpp"
#include "Dao/DeptDao.h"
#include <QHash>

/*
 * 部门业务层：
 * - 只在首次加载 / 增删改成功后查库，搜索筛选由页面在内存树里做；
 * - ID 段严格按三级规则分配：1 / [2,50] / [51,UINT32_MAX]；
 * - order_num（显示顺序）不允许外部指定：插入时按「同级已有最大序号 + 1」
 *   自动推导，同级没有部门则从 1 开始；
 * - 删除是伪删除，但只允许删叶子节点：有下级的一律拒绝（超管也不例外），
 *   避免一次删除带走整棵子树这种不可撤销的大动作。
 */

// 页面首屏一次取齐：部门树 + 每个父节点各自的「同级最大显示顺序」。
// 后者用来在新增弹窗里预览「这条会排第几」，不用为了一个数字再发一次 queru。
struct DeptTreeData {
	QList<std::shared_ptr<Dept>> roots;
	QHash<quint32, quint16> maxOrderNums;
};

class DeptService : public Singleton<DeptService>
{
	friend class Singleton<DeptService>;
public:
	// con 可显式传入：正式调用走 getConnection()，测试传 QSQLITE :memory: 独立连接
	QList<std::shared_ptr<Dept>> GetAllDepts(const QSqlDatabase& con = getConnection());
	// 平铺结果拼成树；父节点缺失的孤儿节点提升为根，避免数据显示丢失
	QList<std::shared_ptr<Dept>> GetDeptTree(const QSqlDatabase& con = getConnection());
	// 树 + 各级最大显示顺序（两条 SQL，同一次后台任务里跑完）
	DeptTreeData GetDeptTreeWithOrders(const QSqlDatabase& con = getConnection());
	std::shared_ptr<Dept> GetDeptById(quint32 id, const QSqlDatabase& con = getConnection());
	std::shared_ptr<Dept> NameSearch(const QString& name, const QSqlDatabase& con = getConnection());

	bool insertDept(const std::shared_ptr<Dept>& dept, const QSqlDatabase& con = getConnection());
	bool updateDept(const std::shared_ptr<Dept>& dept, const QSqlDatabase& con = getConnection());
	bool deleteDept(const std::shared_ptr<Dept>& dept, const QSqlDatabase& con = getConnection());
	/*
	 * 批量删除（仅叶子节点）：先整批校验，任一选中项有下级就整批拒绝，超管也不例外。
	 * 一次事务把整批置 is_deleted=1；message 带回提示文案。
	 */
	bool deleteDepts(const QList<quint32>& ids, QString* message = nullptr,
		const QSqlDatabase& con = getConnection());

	// 父节点对应的合法 ID 段；返回 false 表示该父节点不能再挂子节点
	static bool idSegmentForParent(quint32 parentId, quint32& lo, quint32& hi);
	// 1=总公司 2=分公司 3=大型部门
	static int levelOf(quint32 deptId);
	static QString levelName(quint32 deptId);
	// 显示顺序推导规则（新增弹窗预览和插入共用同一套）：同级最大序号 + 1
	static quint16 nextOrderNum(quint16 currentMax);
};
