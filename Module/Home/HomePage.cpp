#include "HomePage.h"
#include "Module/FunctionMenu/Manage/UserMgrPage/UserMgrPage.h"
#include "Module/FunctionMenu/Replenishing/Replenishing.h"
#include "Module/FunctionMenu/Manage/MenuMgrPage/MenuMgrPage.h"
#include "Module/FunctionMenu/Manage/RoleMgrPage/RoleMgrPage.h"
#include "Module/FunctionMenu/Manage/DeptMgrPage/DeptMgrPage.h"
#include "Common/Widgets/NavigationMenu/Navigation.h"
#include "Common/Widgets/Breadcrumb/BreadcrumbBar.h"
#include "Module/Home/HelpCenter/HelpCenter.h"
#include "Personallnfo/PersonallnfoPage.h"
#include "Common/Utils/StringUtils.h"
#include "Common/Utils/AsyncDbTask.hpp"
#include "Service/MenuService.h"
#include "Common/Utils/Utils.h"
#include "MainWindow.h"

#include <QDesktopServices>
#include <QVBoxLayout>
#include <QMenu>
#include <QSet>
#include <QUrl>


namespace {

	const QString& homeTitle()
	{
		static const QString title = QStringLiteral("首页");
		return title;
	}

	// 去掉 query/hash 和末尾的 '/'，让 "/system/user/" 和 "/system/user" 落到同一个 key
	QString normalizeRoute(const QString& path)
	{
		QString result = path.trimmed();

		int cut = result.indexOf(QLatin1Char('?'));
		const int cutHash = result.indexOf(QLatin1Char('#'));
		if (cut < 0 || (cutHash >= 0 && cutHash < cut)) {
			cut = cutHash;
		}
		if (cut >= 0) {
			result.truncate(cut);
		}

		while (result.size() > 1 && result.endsWith(QLatin1Char('/'))) {
			result.chop(1);
		}
		return result;
	}

	// 首页在数据库里可能被配成 /index、/home、/homepage ……，统一识别
	bool isHomeRoute(const QString& path)
	{
		static const QSet<QString> homeRoutes{
			QString(),
			QStringLiteral("/"),
			QStringLiteral("/index"),
			QStringLiteral("/home"),
			QStringLiteral("/homepage"),
			QStringLiteral("/main"),
			QStringLiteral("/mainpage"),
			QStringLiteral("/dashboard")
		};
		return homeRoutes.contains(normalizeRoute(path).toLower());
	}

}	// namespace

HomePage::HomePage(QWidget *parent)
	: QWidget(parent)
	, ui(std::make_unique<Ui::HomePageClass>())
{
	ui->setupUi(this);
	setAttribute(Qt::WA_StyledBackground);

	NotifyTipManager::instance()->setViewPort(this);
	initBreadcrumb();
	initPersonalMenu();
	initNavigation();

	connect(ui->Head_portrait, &ClickLabel::enter, this, [this]() {
		if(m_personalMenu->isHidden())
		{
			QPoint pos(ui->Head_portrait->x() - ui->Head_portrait->width() - 20, ui->Head_portrait->y() + ui->Head_portrait->height());
			pos = ui->RightBar->mapToGlobal(pos);
			m_personalMenu->popup(pos);
		}
		});

	showHome();
}

HomePage::~HomePage()
{
}

void HomePage::initBreadcrumb()
{
	m_breadcrumb = ui->navBreadcrumb;
	if (m_breadcrumb) {
		connect(m_breadcrumb, &BreadcrumbBar::activated, this, &HomePage::onCrumbActivated);
	}

	// 菜单表里不一定有"首页"这一条，这里合成一个根路由，保证面包屑永远有"首页"可点
	m_homeRouter = std::make_shared<RouterVo>();
	m_homeRouter->name = QStringLiteral("Home");
	m_homeRouter->path = normalizeRoute("/");
	m_homeRouter->hidden = false;
	m_homeRouter->meta = std::make_shared<MetaVo>(homeTitle(), QString());
}

void HomePage::initNavigation()
{
	// 只接这一条信号：点击左侧菜单 / 程序内激活导航，都从这里进页面切换
	connect(ui->NavBar, &Navigation::routeChanged, this, &HomePage::slot_route_changed);
	// 路由按当前账号过滤，查询放后台；结果回 GUI 线程后再填充左侧导航
	AsyncDb::query<QList<std::shared_ptr<RouterVo>>>(this,
		[]() { return MenuService::instance()->GetRouters(); },
		[this](const AsyncQueryResult<QList<std::shared_ptr<RouterVo>>>& result) {
			if (result.ok) {
				ui->NavBar->setRouterVo(result.value);
			}
		});
}

void HomePage::AvatarChanged()
{
	auto user=ContextHolder::instance()->getSelf();
	if(!user||user->avatar.isEmpty())
		ui->Head_portrait->setPixmap(QPixmap(":/Resources/man.jpg"));
	else {
		auto path=Config::instance()->profilePath()+"/"+user->avatar;
		ui->Head_portrait->setPixmap(QPixmap(path));
	}
	
	ui->Head_portrait->setScaledContents(true);
}

void HomePage::showHome()
{
	showPage(ui->home);
	updateBreadcrumb({});
}

void HomePage::showPage(QWidget* page)
{
	if (!page) {
		return;
	}

	/*
	 * QStackedWidget::setCurrentWidget 要求控件已经在栈里，否则内部 indexOf 得到 -1，
	 * 结果是"当前页被隐藏、新页没显示" —— 内容区整片空白，这就是之前点菜单会白屏的原因。
	 */
	if (ui->Content->indexOf(page) < 0) {
		ui->Content->addWidget(page);
	}
	ui->Content->setCurrentWidget(page);
}

QWidget* HomePage::pageForRoute(const QString& path,const QString& title)
{
	// 首页：路径认不出来时用标题兜底，避免数据库里首页 path 写法不统一导致回不了首页
	if (isHomeRoute(path) || title == homeTitle()) {
		return ui->home;
	}

	const QString key = normalizeRoute(path);
	if (key.isEmpty()) {
		return ui->home;
	}

	if (auto it = m_pages.find(key); it != m_pages.end() && *it) {
		return *it;
	}

	// 用 UTF-8 字节算哈希：和 OptionHash("/xxx") 字面量在 -utf-8 编译下保持一致
	const QByteArray routeBytes = key.toUtf8();
	switch (Utils::OptionHash(routeBytes.constData())) {
		case Utils::OptionHash("/system/Replenishing"):
			return addPage<Replenishing>(key);
		case Utils::OptionHash("/system/management/user"):
			return addPage<UserMgrPage>(key);
		case Utils::OptionHash("/system/management/menu"):
			return addPage<MenuMgrPage>(key);
		case Utils::OptionHash("/system/management/role"):
			return addPage<RoleMgrPage>(key);
		case Utils::OptionHash("/system/management/dept"):
			return addPage<DeptMgrPage>(key);
		case Utils::OptionHash("/system/role"):
		case Utils::OptionHash("/system/management/roles"):
			return addPage<RoleMgrPage>(key);
		default:
			// 菜单表里角色管理 path 的写法可能和上面都不完全一致，
			// 只要带 role 就交给角色管理页，别掉进「页面尚未实现」占位页。
			// 确认库里 Function_menu 的实际 path 后，建议把它补成一条精确 case。
			if (key.contains(QLatin1String("role"), Qt::CaseInsensitive)) {
				return addPage<RoleMgrPage>(key);
			}
			if (key.contains(QLatin1String("dept"), Qt::CaseInsensitive)) {
				return addPage<DeptMgrPage>(key);
			}
			// 没注册过页面的路由：给个占位页，别让内容区变空白
			return addPlaceholderPage(key, title);
	}
}

QWidget* HomePage::addPlaceholderPage(const QString& key,const QString& title)
{
	auto* page = new QWidget;
	auto* layout = new QVBoxLayout(page);
	layout->setContentsMargins(0, 0, 0, 0);

	auto* label = new QLabel(QStringLiteral("页面「%1」尚未实现").arg(title.isEmpty() ? key : title), page);
	label->setAlignment(Qt::AlignCenter);
	label->setStyleSheet(QStringLiteral("QLabel{color:#909399;font-size:16px;}"));
	layout->addWidget(label);

	m_pages.insert(key, page);
	ui->Content->addWidget(page);
	return page;
}

void HomePage::setCurrentPage(const QString& path, const QString& title)
{
	if (path.isEmpty() && title.isEmpty()) {
		return;
	}
	if (QWidget* page = pageForRoute(path, title)) {
		showPage(page);
	}
}

void HomePage::slot_route_changed(const QList<std::shared_ptr<RouterVo>>& chain)
{
	// 过滤空节点：链路里混进 meta 为空的条目，后面直接解引用就崩了
	QList<std::shared_ptr<RouterVo>> path;
	for (const auto& router : chain) {
		if (router && router->meta) {
			path.append(router);
		}
	}

	if (path.isEmpty()) {			// 空链 = 首页
		showHome();
		return;
	}

	const QString link = path.last()->meta->link;
	const QString title = path.last()->meta->title;

	// 外链菜单：交给系统浏览器，内容区保持不动
	if (StringUtils::is_HttpUrl(link)) {
		if (!QDesktopServices::openUrl(QUrl(link))) {
			NotifyTipManager::instance()->addNotifyTip(NotifyTipBox::IconType::Warning, "打开链接失败");
		}
		return;
	}

	if (QWidget* page = pageForRoute(link, title)) {
		showPage(page);
	}
	updateBreadcrumb(path);
}

void HomePage::updateBreadcrumb(const QList<std::shared_ptr<RouterVo>>& chain)
{
	if (!m_breadcrumb) {
		return;
	}

	QStringList titles;
	m_crumbChain.clear();

	// 根节点固定"首页"
	m_crumbChain.append(m_homeRouter);
	titles.append(homeTitle());

	for (const auto& router : chain) {
		if (!router || !router->meta) {
			continue;
		}
		// 菜单表里本身就有"首页"这一条，别在面包屑里重复显示
		if (isHomeRoute(router->meta->link) || router->meta->title == homeTitle()) {
			continue;
		}
		m_crumbChain.append(router);
		titles.append(router->meta->title);
	}

	m_breadcrumb->setCrumbs(titles);
}

void HomePage::onCrumbActivated(int index)
{
	if (index < 0 || index >= m_crumbChain.size()) {
		return;
	}
	if (index == m_crumbChain.size() - 1) {		// 点的是当前页，不用跳
		return;
	}

	const auto& router = m_crumbChain.at(index);

	// 首页：左侧菜单里有"首页"节点就同步选中，没有就直接切页面
	if (router == m_homeRouter) {
		if (!ui->NavBar->activateByTitle(homeTitle())) {
			showHome();
		}
		return;
	}

	// 其它节点交给导航栏统一处理：展开父节点 -> 选中（目录会下钻到第一个子页面）-> 回发 routeChanged
	if (!ui->NavBar->activateRouter(router)) {
		QList<std::shared_ptr<RouterVo>> subChain(m_crumbChain.mid(1, index));
		slot_route_changed(subChain);
	}
}

void HomePage::resizeEvent(QResizeEvent* event)
{
	ui->Head_portrait->setFixedSize(80, 80);
}



void HomePage::initPersonalMenu()
{
	
	m_personalMenu=new QMenu(this);
	m_personalMenu->setFixedSize(250, 135);
	m_personalMenu->addSeparator();
	// 每个板块只要一行：模板负责创建/复用/销毁，专属的信号连接通过回调传入。
	// 以后新增板块（如「实名认证」「安全设置」），写好界面类后照抄这一行即可，
	// 不用再加 m_xxxPage 之类的成员变量。
	m_personalMenu->addAction("个人中心", [this] {
		showPersonalPage<PersonallnfoPage>([this](PersonallnfoPage* page) {
			connect(page, &PersonallnfoPage::sig_avatar_update, this,
				[this](const QPixmap& pixmap) {
					ui->Head_portrait->setPixmap(pixmap);
					ui->Head_portrait->setScaledContents(true);
				});
		});
	});
	m_personalMenu->addSeparator();
	m_personalMenu->addAction("实名认证", [this] {
		NotifyTipManager::instance()->addNotifyTip(NotifyTipBox::IconType::Warning, "实名认证功能暂未开放");
		});
    m_personalMenu->addSeparator();
	m_personalMenu->addAction("安全设置");
	m_personalMenu->addSeparator();
	m_personalMenu->addAction("帮助与反馈", [this] {
		showPersonalPage<HelpCenter>();
		});
    m_personalMenu->addSeparator();
	m_personalMenu->addAction("退出登录", [this] {emit sig_quit_login(); });
	
}
