#pragma once

#include "ui_DeptAddDlg.h"
#include <QHash>
#include <QSet>
#include <QWidget>
#include <memory>

struct Dept;

QT_BEGIN_NAMESPACE
namespace Ui { class DeptAddDlgClass; };
QT_END_NAMESPACE

/*
 * 部门新增 / 修改共用同一个弹窗：
 *   setDepts(全量树)     → 新增，下拉列出所有可作上级的节点（一级、二级）
 *   setCreateUnder(dept) → 在指定节点下新增，下拉锁死为该节点
 *   setEditDept(dept)    → 修改态，上级下拉禁用（不级联重写子树 ancestors）
 */
class DeptAddDlg : public QWidget
{
	Q_OBJECT

public:
	explicit DeptAddDlg(QWidget* parent = nullptr);
	~DeptAddDlg();

	void setDepts(const QList<std::shared_ptr<Dept>>& depts);
	/*
	 * 各父节点的「同级最大显示顺序」（来自 DeptMgrPage 首屏那次查询）。
	 * 新增态切上级时靠它即时算出「这条会排第几」，不额外发 query。
	 */
	void setMaxOrderNums(const QHash<quint32, quint16>& maxOrderNums);
	void setCreateUnder(const std::shared_ptr<Dept>& parent);
	void setEditDept(const std::shared_ptr<Dept>& dept);
	bool isCreate() const { return !m_editDept; }
	// 查重用：页面把内存全量树里的名字传进来，保存前直接比对，不查库
	void setExistingNames(const QSet<QString>& names);

signals:
	void sig_saved();

public slots:
	void on_define_clicked();
	void on_remove_clicked();

private:
	std::unique_ptr<Ui::DeptAddDlgClass> ui;
	std::shared_ptr<Dept> m_editDept{};
	QSet<QString> m_existingNames;
	QHash<quint32, quint16> m_maxOrderNums;

	void clearFields();
	void refreshLevelHint();
	static QString titleHtml(const QString& text);
};
