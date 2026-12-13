#include "DeptService.h"
#include "Common/Base/SensitiveWords.hpp"
#include "Common/Utils/EmailValidator.hpp"
#include "ContextHolder.h"
#include "Domain/Entity/User.hpp"
#include <QHash>
#include <limits>
#include <stdexcept>

namespace {

	QString currentUserName()
	{
		const auto self = ContextHolder::instance()->getSelf();
		if (self && !self->nickName.isEmpty()) {
			return self->nickName;
		}
		if (self && !self->userName.isEmpty()) {
			return self->userName;
		}
		return QStringLiteral("system");
	}

}   // namespace

bool DeptService::idSegmentForParent(quint32 parentId, quint32& lo, quint32& hi)
{
	if (parentId == 0) {          // 新建总公司（仅当表里还没有根节点时允许）
		lo = 1;
		hi = 1;
		return true;
	}
	if (parentId == 1) {          // 总公司的子节点 = 分公司
		lo = 2;
		hi = 50;
		return true;
	}
	if (parentId <= 50) {         // 分公司的子节点 = 大型部门
		lo = 51;
		hi = std::numeric_limits<quint32>::max();
		return true;
	}
	return false;                 // 三级以下由分公司自行管理，不入库
}

int DeptService::levelOf(quint32 deptId)
{
	if (deptId == 1) {
		return 1;
	}
	if (deptId >= 2 && deptId <= 50) {
		return 2;
	}
	return 3;
}

QString DeptService::levelName(quint32 deptId)
{
	switch (levelOf(deptId)) {
	case 1: return QStringLiteral("总公司");
	case 2: return QStringLiteral("分公司");
	default: return QStringLiteral("部门");
	}
}

quint16 DeptService::nextOrderNum(quint16 currentMax)
{
	constexpr quint16 kMax = std::numeric_limits<quint16>::max();
	return currentMax >= kMax ? kMax : static_cast<quint16>(currentMax + 1);
}

QList<std::shared_ptr<Dept>> DeptService::GetAllDepts(const QSqlDatabase& con)
{
	return DeptDao::instance()->GetAllDepts(con);
}

QList<std::shared_ptr<Dept>> DeptService::GetDeptTree(const QSqlDatabase& con)
{
	const auto flat = GetAllDepts(con);
	QHash<quint32, std::shared_ptr<Dept>> index;
	for (const auto& dept : flat) {
		if (dept) {
			index.insert(dept->dept_id, dept);
		}
	}

	QList<std::shared_ptr<Dept>> roots;
	for (const auto& dept : flat) {
		if (!dept) {
			continue;
		}
		const auto parentIt = index.constFind(dept->parent_id);
		if (dept->parent_id == 0 || parentIt == index.constEnd()) {
			roots.append(dept);
		}
		else {
			parentIt.value()->children.append(dept);
		}
	}
	return roots;
}

DeptTreeData DeptService::GetDeptTreeWithOrders(const QSqlDatabase& con)
{
	DeptTreeData data;
	data.roots = GetDeptTree(con);
	data.maxOrderNums = DeptDao::instance()->GetMaxOrderNums(con);
	return data;
}

std::shared_ptr<Dept> DeptService::GetDeptById(quint32 id, const QSqlDatabase& con)
{
	return DeptDao::instance()->GetDeptById(id, con);
}

std::shared_ptr<Dept> DeptService::NameSearch(const QString& name, const QSqlDatabase& con)
{
	return DeptDao::instance()->NameSearch(name, con);
}

bool DeptService::insertDept(const std::shared_ptr<Dept>& dept, const QSqlDatabase& con)
{
	if (!dept || dept->dept_name.trimmed().isEmpty()) {
		return false;
	}

	auto* dao = DeptDao::instance();
	quint32 lo = 0;
	quint32 hi = 0;
	if (!idSegmentForParent(dept->parent_id, lo, hi)) {
		return false;
	}
	if (dept->parent_id != 0) {
		const auto parent = dao->GetDeptById(dept->parent_id, con);
		if (!parent) {
			return false;
		}
		dept->ancestors = parent->ancestors.isEmpty()
			? QString::number(parent->dept_id)
			: parent->ancestors + QStringLiteral(",") + QString::number(parent->dept_id);
	}
	else {
		// 总公司只能有一个：ID 1 已存在就不再新建根
		if (dao->GetDeptById(1, con)) {
			return false;
		}
		dept->ancestors.clear();
	}

	dept->create_by = currentUserName();
	dept->dept_name = dept->dept_name.trimmed();
	// 邮箱兜底：界面已经拦过一遍，这里再判一次，防止别的调用路径绕过 UI 写进不合规地址
	if (!EmailValidator::isValid(dept->email)) {
		return false;
	}
	dept->email = EmailValidator::normalized(dept->email);
	/*
	 * 敏感词兜底（与 MenuService / RoleService 同口径，抛异常是为了让界面拿到
	 * 具体原因：DeptAddDlg 的写入任务会把异常文本直接当提示显示）。
	 * 部门名、负责人、备注都是展示字段，电话是纯数字不必过词库。
	 */
	if (const QString hit = SensitiveWords::firstMatch(dept->dept_name); !hit.isEmpty()) {
		throw std::runtime_error(QStringLiteral("部门名称包含敏感词：%1").arg(hit).toStdString());
	}
	if (const QString hit = SensitiveWords::firstMatch(dept->leader); !hit.isEmpty()) {
		throw std::runtime_error(QStringLiteral("负责人包含敏感词：%1").arg(hit).toStdString());
	}
	if (const QString hit = SensitiveWords::firstMatch(dept->remark); !hit.isEmpty()) {
		throw std::runtime_error(QStringLiteral("备注包含敏感词：%1").arg(hit).toStdString());
	}

	/*
	 * 显示顺序一律由服务端推导，忽略调用方传进来的值：
	 *   分公司/部门 = 同级（同 parent_id）已用的最大 order_num + 1；
	 *   总公司固定 1。
	 * MaxOrderNum 不过滤 is_deleted，所以删掉中间某个部门后新增仍排末尾，
	 * 不会去补它腾出来的号——和主键不复用是同一套口径。
	 */
	if (dept->parent_id == 0) {
		dept->order_num = 1;
	}
	else {
		const quint16 maxOrder = dao->MaxOrderNum(dept->parent_id, con);
		if (maxOrder >= std::numeric_limits<quint16>::max()) {
			return false;   // 同级显示顺序用尽（65535 已经是上限）
		}
		dept->order_num = nextOrderNum(maxOrder);
	}

	if (dept->parent_id == 0) {
		dept->dept_id = 1;
		return dao->insertDept(dept, con);
	}
	return dao->insertDeptWithId(dept, lo, hi, con);
}

bool DeptService::updateDept(const std::shared_ptr<Dept>& dept, const QSqlDatabase& con)
{
	if (!dept || dept->dept_name.trimmed().isEmpty()) {
		return false;
	}
	// 同 insertDept：邮箱必须落在 @91.com 域内，改也不许改成别的域名
	if (!EmailValidator::isValid(dept->email)) {
		return false;
	}
	auto* dao = DeptDao::instance();
	const auto origin = dao->GetDeptById(dept->dept_id, con);
	if (!origin) {
		return false;
	}
	// 上级不允许在修改态变更：子树 ancestors 需要级联重写，当前 UI 也锁住了下拉
	if (origin->parent_id != dept->parent_id) {
		return false;
	}
	dept->ancestors = origin->ancestors;
	dept->dept_name = dept->dept_name.trimmed();
	dept->email = EmailValidator::normalized(dept->email);
	if (const QString hit = SensitiveWords::firstMatch(dept->dept_name); !hit.isEmpty()) {
		throw std::runtime_error(QStringLiteral("部门名称包含敏感词：%1").arg(hit).toStdString());
	}
	if (const QString hit = SensitiveWords::firstMatch(dept->leader); !hit.isEmpty()) {
		throw std::runtime_error(QStringLiteral("负责人包含敏感词：%1").arg(hit).toStdString());
	}
	if (const QString hit = SensitiveWords::firstMatch(dept->remark); !hit.isEmpty()) {
		throw std::runtime_error(QStringLiteral("备注包含敏感词：%1").arg(hit).toStdString());
	}
	dept->update_by = currentUserName();
	return dao->updateDept(dept, con);
}

bool DeptService::deleteDept(const std::shared_ptr<Dept>& dept, const QSqlDatabase& con)
{
	if (!dept) {
		return false;
	}
	return deleteDepts({ dept->dept_id }, nullptr, con);
}

bool DeptService::deleteDepts(const QList<quint32>& ids, QString* message, const QSqlDatabase& con)
{
	auto setMessage = [message](const QString& text) {
		if (message) {
			*message = text;
		}
	};
	if (ids.isEmpty()) {
		setMessage(QStringLiteral("请先勾选要删除的部门"));
		return false;
	}

	// 从内存全量平铺表建索引，一次查询判完整批，不再逐个递归查库
	const auto flat = GetAllDepts(con);
	QHash<quint32, QString> names;
	QHash<quint32, int> childCount;
	for (const auto& item : flat) {
		if (!item) {
			continue;
		}
		names.insert(item->dept_id, item->dept_name);
		if (item->parent_id != 0) {
			childCount[item->parent_id] += 1;
		}
	}

	// 严格限制：只允许删叶子节点，有下级就整批拒绝（超管也不例外）。
	// 级联删整棵子树会让「删除」变成一个不可撤销的大动作，这里宁可不删。
	for (const quint32 id : ids) {
		if (id == 1) {
			setMessage(QStringLiteral("总公司不允许删除，否则整棵树会失去根节点"));
			return false;
		}
		const int kids = childCount.value(id);
		if (kids > 0) {
			setMessage(QStringLiteral("「%1」下还有 %2 个下级部门，请先删除下级部门")
				.arg(names.value(id, QString::number(id))).arg(kids));
			return false;
		}
	}

	const bool ok = DeptDao::instance()->softDeleteDepts(ids, currentUserName(), con);
	if (ok) {
		setMessage(ids.size() == 1
			? QStringLiteral("删除成功")
			: QStringLiteral("成功删除 %1 个部门").arg(ids.size()));
	}
	else {
		setMessage(QStringLiteral("删除失败"));
	}
	return ok;
}
