#pragma once

#include "ui_DeptMgrPage.h"
#include "Common/Utils/AsyncDbTask.hpp"
#include "Common/Widgets/ListStateOverlay/ListStateOverlay.h"
#include <QHash>
#include <QList>
#include <QPointer>
#include <QSet>
#include <QStandardItemModel>
#include <QTimer>
#include <QWidget>
#include <memory>

struct Dept;
class DeptAddDlg;
class MsgBox;

QT_BEGIN_NAMESPACE
namespace Ui { class DeptMgrPageClass; };
QT_END_NAMESPACE

class DeptMgrPage : public QWidget
{
	Q_OBJECT

public:
	explicit DeptMgrPage(QWidget* parent = nullptr);
	~DeptMgrPage();

public slots:
	void on_ResetBtn_clicked();
	void on_searchBtn_clicked();
	void on_Exploded_clicked(bool checked);
	void on_Add_clicked();
	void on_Renovate_clicked();
	// 「批量删除」：进入/退出勾选模式（只允许超管进入）
	void on_delete_batch_clicked();

protected:
	void showEvent(QShowEvent* event) override;

private:
	std::unique_ptr<Ui::DeptMgrPageClass> ui;
	QStandardItemModel* m_model{};
	ListStateOverlay* m_stateOverlay{};
	// 全量部门树常驻内存：搜索/筛选/查重/下拉都在这里做，只有进页面和增删改后才查库
	QList<std::shared_ptr<Dept>> m_allDepts;
	// 每个父节点各自的「同级最大显示顺序」，随全量树一起取；
	// 新增弹窗靠它在打开瞬间显示「这条会排第几」，不额外查库
	QHash<quint32, quint16> m_maxOrderNums;
	AsyncDb::Serial m_querySerial;
	QTimer m_searchTimer;
	QPointer<DeptAddDlg> m_addDlg{};
	QPointer<MsgBox> m_msgBox{};
	QPointer<MsgBox> m_batchDeleteBox{};
	bool m_batchSelectMode{false};

	QSet<QString> existingDeptNames() const;
	void reloadAllDepts();
	void openAddDlg(const std::shared_ptr<Dept>& parent);
	void openEditDlg(const std::shared_ptr<Dept>& dept);

	// 批量删除：勾选能力挂在首列（树列）上，原生复选框跟着缩进走
	void setBatchSelectMode(bool enabled);
	void setRowCheckable(QStandardItem* item, bool enabled);
	QList<quint32> checkedDeptIds() const;
	// 在全量树（m_allDepts，未过滤）里按 ID 找节点，用来判断「有没有下级」
	std::shared_ptr<Dept> findDeptInAll(quint32 id) const;
	void confirmBatchDelete();
};
