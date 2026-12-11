#pragma once

#include <QStyledItemDelegate>
#include <QMouseEvent>

/*
 * 树形表格（菜单 / 部门）的批量勾选委托。
 *
 * 不自己画复选框：复选框交给 QStyledItemDelegate 按 Qt::CheckStateRole 处理，
 * 位置会跟着树的缩进走；如果像扁平的表格那样单独开一列居中画，深度大于 1
 * 的行会和展开箭头叠在一起。
 *
 * 只做一件事——把点击热区从「复选框那 13px」扩大到整格：
 * 勾选模式下点单元格任意位置都能切换勾选，和用户管理页的手感一致。
 * 只有带 ItemIsUserCheckable（也就是我们允许勾选的叶子节点）才会响应，
 * 父节点即使被点到也不会冒出复选框。
 */
class TreeCheckDelegate : public QStyledItemDelegate
{
public:
	explicit TreeCheckDelegate(QObject* parent)
		: QStyledItemDelegate(parent)
	{}

	void setCheckable(bool on) { m_checkable = on; }

	bool editorEvent(QEvent* event, QAbstractItemModel* model,
		const QStyleOptionViewItem& option, const QModelIndex& index) override
	{
		const bool hit = m_checkable
			&& event->type() == QEvent::MouseButtonRelease
			&& (index.flags() & Qt::ItemIsUserCheckable);
		if (!hit) {
			return QStyledItemDelegate::editorEvent(event, model, option, index);
		}

		auto* ev = static_cast<QMouseEvent*>(event);
		if (ev->button() != Qt::LeftButton || !option.rect.contains(ev->pos())) {
			return QStyledItemDelegate::editorEvent(event, model, option, index);
		}

		const bool checked = index.data(Qt::CheckStateRole).toInt() == Qt::Checked;
		return model->setData(index, checked ? Qt::Unchecked : Qt::Checked, Qt::CheckStateRole);
	}

private:
	bool m_checkable{ false };
};
