#pragma once
#include "Domain/Vo/RouterVo.hpp"
#include "ui_HomePage.h"
#include "Home.h"


#include <QPointer>
#include <QWidget>
#include <functional>
#include <memory>
#include <type_traits>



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
	std::unique_ptr<Ui::HomePageClass> ui;
	//储存所有页面实例：key = 路由路径
	//注意：这些页面被 addWidget 挂进 QStackedWidget 的 Qt 对象树，由父对象负责销毁，
	//所以这里只能用 QPointer 做「弱引用观察」，不能用 unique_ptr 抢所有权。
	QMap<QString,QPointer<QWidget>> m_pages;

	/* 个人头像菜单弹出的界面：同一时刻只允许打开一个。 */
	std::unique_ptr<QWidget> m_personalPage;

	/* 模板：打开个人菜单里的某个界面 T。
	 *  - 当前是别的界面：reset 自动销毁旧窗口，再建新的（保证同时只有一个）
	 * onCreated 可选，用于该界面专属的信号连接等初始化，只在「首次创建」时调用。 */
	template<typename T>
	void showPersonalPage(std::function<void(T*)> onCreated = {});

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
		// 先由 unique_ptr 独占，交给 addWidget 时才释放：
		// addWidget 内部 setParent，所有权转到 Qt 对象树；中间若出异常也不会漏。
		auto owned = std::make_unique<T>();
		T* page = owned.get();
		m_pages.insert(key, QPointer<QWidget>(page));
		ui->Content->addWidget(owned.release());
		return page;
	}

/* 个人菜单界面的「单槽位」模板实现（模板定义必须放在头文件，否则其他 .cpp 看不到）。
 * 以后新增板块：只要写好界面类，在 initPersonalMenu 里加一行
 *     showPersonalPage<XxxPage>();
 * 不需要再加任何成员变量，也不会出现两个界面同时开着。 */
template<typename T>
inline void HomePage::showPersonalPage(std::function<void(T*)> onCreated)
{
	static_assert(std::is_base_of_v<QWidget, T>,
		"showPersonalPage<T>: T 必须继承自 QWidget");

	// 1) 槽位里正好是这个界面：激活复用，不重复创建
	if (auto* current = dynamic_cast<T*>(m_personalPage.get())) {
		if (current->isMinimized()) {
			current->showNormal();
		}
		current->show();          // 点过界面上的关闭按钮只是隐藏，重新显示即可
		current->raise();
		current->activateWindow();
		return;
	}

	// 2) 槽位里是别的界面（或为空）：reset 自动 delete 旧窗口。
	//    必须先销毁再重建 —— 旧界面析构时 Coating 会摘掉视口钩子，
	//    顺序反了会让新界面的遮罩挂到已经消失的窗口上。
	m_personalPage.reset();

	// 3) 创建新界面并交给 unique_ptr 独占。
	//    绝不能设 Qt::WA_DeleteOnClose：那是 Qt 在 close() 时自己 delete，
	//    和 unique_ptr 是两套所有权，退出时会 double free（堆破坏）。
	//    不设它之后，close() 只隐藏窗口，对象仍在槽位里，下次点击走上面的复用分支。
	auto owned = std::make_unique<T>();
	T* page = owned.get();
	m_personalPage = std::move(owned);   // unique_ptr<T> -> unique_ptr<QWidget>，QWidget 虚析构，安全

	if (onCreated) {
		onCreated(page);                  // 该界面专属的信号连接，只在首次创建时执行一次
	}
	page->show();
}
