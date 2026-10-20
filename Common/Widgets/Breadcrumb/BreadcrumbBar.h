#pragma once

#include <QList>
#include <QStringList>
#include <QWidget>

class QHBoxLayout;

/**
 * 顶部路径面包屑。
 *
 * 每个节点都是一个可点击的标签，最后一个节点代表"当前所在页面"（不可点、加粗）。
 * 点击第 i 个节点时发出 activated(i)，具体跳到哪个界面由外层（HomePage）决定。
 */
class BreadcrumbBar : public QWidget
{
	Q_OBJECT

public:
	explicit BreadcrumbBar(QWidget* parent = nullptr);
	~BreadcrumbBar() override;

	/** 设置路径，例如 {"首页", "系统管理", "菜单管理"} */
	void setCrumbs(const QStringList& titles);
	void clear();

signals:
	/** 第 index 个节点被点击（0 为根节点） */
	void activated(int index);

private:
	void rebuild();

	QHBoxLayout* m_layout{};
	QStringList m_titles;
	QList<QWidget*> m_items;	// 用于重建时清理
};
