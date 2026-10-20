#pragma once
#include "Domain/Vo/RouterVo.hpp"
#include <QStandardItemModel>
#include <QTreeView>

class Navigation  : public QTreeView
{
	Q_OBJECT

public:
	Navigation(QWidget *parent=nullptr);
	~Navigation();

	//获取当前导航位置列表
	QStringList getNavigationList() const;
	//获取当前导航位置对应的路由链（根 -> 当前）
	QList<std::shared_ptr<RouterVo>> getNavigationRouters() const;

	void setCurrentNavigation(const QString& name);
	void setRouterVo(const QList<std::shared_ptr<RouterVo>>& routers);

	/*
	 * 下面三个都是"外部驱动导航"的入口，供面包屑点击、程序内跳转使用。
	 * 激活成功后都会发出 routeChanged，保证页面切换只有一条链路。
	 * 参数是目录节点时会自动下钻到它的第一个叶子节点（等价于前端路由的 redirect）。
	 */
	bool activateByTitle(const QString& title);
	bool activateRouter(const std::shared_ptr<RouterVo>& router);
	bool activateIndex(const QModelIndex& index);

signals:
	void navigationChanged(const QStringList& list);
	// 导航位置变化（点击左侧菜单或程序内激活），携带完整路由链
	void routeChanged(const QList<std::shared_ptr<RouterVo>>& routers);

public slots:
	void slot_clicked(const QModelIndex& index);

private:
	QStandardItemModel* m_model;
	void autoExpanded(const QModelIndex& index);

	// index -> 路由链（根在前）
	QList<std::shared_ptr<RouterVo>> routersOf(const QModelIndex& index) const;
	// 在模型里按路由指针查找节点
	QModelIndex indexOfRouter(const std::shared_ptr<RouterVo>& router) const;
};
