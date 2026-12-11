#include "MainWindow.h"
#include "Common/Redis/RedisCache.h"
#include "ContextHolder.h"
#include "Module/Home/HomePage.h"

#include <QCloseEvent>
#include <QSettings>

MainWindow::MainWindow(QWidget *parent)
	: QWidget(parent)
	, ui(std::make_unique<Ui::MainWindowClass>())
{
	ui->setupUi(this);
	setAttribute(Qt::WA_StyledBackground);
	NotifyTipManager::instance()->setViewPort(this);
	ui->stackedWidget->setCurrentWidget(ui->LoginPageContainer);

	// 登录页在 setSelf(user) 之后才发这个信号，所以这里创建主页时
	// ContextHolder 已经是本次登录的用户，导航路由会按他的权限生成。
	connect(ui->Loginpage, &LoginPage::sig_login_finished, this,
		[this] { enterHomePage(); });

	QSettings settings(QStringLiteral("HdyStudentManager"), QStringLiteral("MainWindow"));
	const QByteArray geometry = settings.value(QStringLiteral("geometry")).toByteArray();
	if (!geometry.isEmpty()) {
		restoreGeometry(geometry);
	}
}

void MainWindow::closeEvent(QCloseEvent* event)
{
	QSettings settings(QStringLiteral("HdyStudentManager"), QStringLiteral("MainWindow"));
	settings.setValue(QStringLiteral("geometry"), saveGeometry());
	QWidget::closeEvent(event);
}

MainWindow::~MainWindow()
{
	// HomePage 挂在 ui->HomePageContainer 的布局里，必须比 ui 先销毁；
	// unique_ptr 析构时会把它从布局/父控件中摘掉，不存在 double free。
	m_homePage.reset();
	NotifyTipManager::instance()->setViewPort(this);
}

void MainWindow::enterHomePage()
{
	// 每次登录都重建：HomePage 的构造函数里就加载路由，
	// 复用旧实例会残留上一次登录（可能是另一个账号）的菜单。
	m_homePage.reset();
	m_homePage = std::make_unique<HomePage>(ui->HomePageContainer);
	ui->horizontalLayout_3->addWidget(m_homePage.get());

	// HomePage 构造里会把提示框视口设成自己；这里改回 MainWindow，
	// 否则退出登录销毁主页后提示框会持有悬空指针。
	NotifyTipManager::instance()->setViewPort(this);

	connect(m_homePage.get(), &HomePage::sig_quit_login, this, [this] {
		// 先记 id 再清内存用户，然后删 Redis 会话：
		// 原来退出只切页面、ContextHolder 里还留着上个账号（权限判定会串）。
		const qint32 userId = ContextHolder::selfId();
		ContextHolder::instance()->clearSelf();
		RedisCache::instance()->clearSession(userId);
		ui->stackedWidget->setCurrentWidget(ui->LoginPageContainer);
		NotifyTipManager::instance()->addNotifyTip(
			NotifyTipBox::IconType::Success, QStringLiteral("退出成功"));
		});

	m_homePage->AvatarChanged();
	ui->stackedWidget->setCurrentWidget(ui->HomePageContainer);
	NotifyTipManager::instance()->addNotifyTip(
		NotifyTipBox::Message_type::Login_successfully);
}
