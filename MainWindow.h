#pragma once
#include "ui_MainWindow.h"
#include "Service/UserService.h"

#include <memory>

class HomePage;
class QCloseEvent;

QT_BEGIN_NAMESPACE
namespace Ui { class MainWindowClass; };
QT_END_NAMESPACE

class MainWindow : public QWidget
{
	Q_OBJECT

public:
	MainWindow(QWidget *parent = nullptr);
	~MainWindow();

protected:
	void closeEvent(QCloseEvent* event) override;

private:
	/* 登录成功后才创建主页：路由在 HomePage 构造时按当前登录用户加载。 */
	void enterHomePage();

private:
	std::unique_ptr<Ui::MainWindowClass> ui;
	/* 无 parent 的顶层控件由 unique_ptr 独占；它会被 addWidget 进 ui 的容器布局。
	 * 每次登录都重建，避免退出后换账号仍显示上一个账号的菜单。 */
	std::unique_ptr<HomePage> m_homePage;
};
