#pragma once
#include "Common/Base/Singleton.hpp"
#include <QList>
#include <QPointer>
#include <QWidget>

/*
 * 遮罩层（内嵌模态的方案）：popup 一个弹窗时铺一层半透明遮罩盖住界面，
 * 期间挡住鼠标、把键盘焦点锁在弹窗内，收起弹窗后自动解除。
 *
 * 承载窗口用的是「视口的顶层窗口」而不是视口本身。页面（比如用户管理页）
 * 只占主窗口右侧的内容区，左侧导航栏和顶栏在它外面；遮罩挂在页面上时，
 * 用户点导航栏就能切页，新页面 showEvent 又会 setViewPort 把遮罩连弹窗一起
 * 隐藏掉 —— 模态形同虚设。挂在顶层窗口上才真正盖住整窗。
 *
 * 支持叠放：允许在一个弹窗之上再弹一个（例如「新增用户」里点保存后再弹身份验证）。
 * 上层收起时回退到下层那个还可见的弹窗，遮罩不闪断；下层自己关掉了就直接收遮罩。
 *
 * 已知边界：遮罩拦不住系统级窗口操作（标题栏拖动、窗口按钮）和应用级
 * QShortcut（菜单快捷键），这两类不走 widget 事件链。
 */
class Coating : public QWidget, public Singleton<Coating>
{
	Q_OBJECT

	friend class Singleton<Coating>;
public:
	Coating(QWidget* parent = nullptr);
	~Coating();

	void setViewPort(QWidget* view);
	QWidget* getViewPort() const;

	/* 当前最上层弹窗；没有弹窗返回 nullptr。
	 * 给「先弹一个框、收起后要接着操作原弹窗」的场景用。 */
	QWidget* currentPopup() const;

	void setBackgroundColor(const QColor& color);
	QColor getBackgroundColor() const;

	void popup(QWidget* w);

	/* 若 w 正挂在遮罩上，先把遮罩与它解除绑定再交还调用方释放。
	 *
	 * 直接 delete popup 过的窗口是危险的：popup() 里 w 的 parent 被设成了 Coating，
	 * 而内部记录仍指着它。窗口一删，视口 Resize/Move 走到 onResize() 就会
	 * 解引用野指针。析构页面或换弹窗之前先调本函数，把三条线索一起断掉：
	 * 事件过滤器、parent 关系、内部记录。 */
	void dismiss(QWidget* w);

	/* 遮罩显示期间按 Esc 是否直接收起遮罩。默认 true，保持各页面原有的
	 * 「Esc 关弹窗」习惯；身份验证这种必须显式确认的弹窗设成 false，
	 * 否则 Esc 一按遮罩就没了，验证被绕过。 */
	void setEscapeCloses(bool on);
	bool escapeCloses() const;

protected:
	bool eventFilter(QObject* watched, QEvent* event) override;
	void paintEvent(QPaintEvent* event) override;
	void resizeEvent(QResizeEvent* event) override;
	void keyPressEvent(QKeyEvent* event) override;
private:
	void ensureHost();
	void releasePopup(QWidget* w);
	void onResize();
	void syncGeometry();

	QWidget* m_viewPort{};
	/* 当前遮罩实际挂载的顶层窗口；和 m_viewPort 可能不是同一个对象 */
	QWidget* m_coverWindow{};
	/* 挂在遮罩上的全部弹窗（按弹出顺序）。QPointer 观察：弹窗被调用方 delete 时自动置空，
	 * 避免 onResize() 解引用野指针。 */
	QList<QPointer<QWidget>> m_popups;
	/* 最上层弹窗：事件过滤器只认它的 Hide 事件来收遮罩 */
	QPointer<QWidget> m_popWidget;

	QColor m_backgroundColor{ 122, 122, 122, 120 };
	bool m_escapeCloses{ true };
	QMetaObject::Connection m_viewDestroyedConn;
};
