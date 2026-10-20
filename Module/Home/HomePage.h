#pragma once
#include "Domain/Vo/RouterVo.hpp"
#include "ui_HomePage.h"
#include "Home.h"


#include <QPointer>
#include <QWidget>



class PersonallnfoPage;
class BreadcrumbBar;

class NotifyTipManager;
QT_BEGIN_NAMESPACE
namespace Ui { class HomePageClass; };
QT_END_NAMESPACE

class HomePage : public QWidget
{
	Q_OBJECT

public:
	HomePage(QWidget *parent = nullptr);
	~HomePage();
	void AvatarChanged();

	/* 按路由路径切换页面（外部可直接调用）。路径为首页时回到首页。 */
	void setCurrentPage(const QString& path,const QString& title);
	/* 回到首页 */
	void showHome();

protected:
	void resizeEvent(QResizeEvent *event) override;
signals:
	void sig_quit_login();

public slots:
	/* 左侧导航 / 面包屑跳转后发来的完整路由链（根 -> 目标） */
	void slot_route_changed(const QList<std::shared_ptr<RouterVo>>& chain);

private:
	Ui::HomePageClass *ui;
	//储存所有页面实例：key = 路由路径
	QMap<QString,QPointer<QWidget>> m_pages;
	QPointer<PersonallnfoPage> m_personalInfoPage{};

	//顶部路径面包屑
	BreadcrumbBar* m_breadcrumb{};
	//面包屑节点对应的路由（下标与面包屑一一对应，0 号是"首页"）
	QList<std::shared_ptr<RouterVo>> m_crumbChain;
	//合成的"首页"根路由，用于面包屑根节点
	std::shared_ptr<RouterVo> m_homeRouter{};

	void initBreadcrumb();
	void initNavigation();
	void updateBreadcrumb(const QList<std::shared_ptr<RouterVo>>& chain);
	void onCrumbActivated(int index);
	//路径 -> 页面实例（找不到就创建一个占位页并缓存）
	QWidget* pageForRoute(const QString& path,const QString& title);
	QWidget* addPlaceholderPage(const QString& key,const QString& title);
	//统一切换页面，保证不会切到不在栈里的控件（否则内容区会整片空白）
	void showPage(QWidget* page);

	template<typename T>
	inline QWidget* addPage(const QString& key);

	QMenu* m_personalMenu{};
	void initPersonalMenu();
};

template<typename T>
	inline QWidget* HomePage::addPage(const QString& key) {
		auto it=m_pages.find(key);
		if (it != m_pages.end() && *it)return *it;
		auto page = new T;
		m_pages.insert(key, page);
		ui->Content->addWidget(page);
		return page;
	}
