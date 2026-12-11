#pragma once
#include "Common/Base/Singleton.hpp"
#include <QWidget>
#include <QPointer>

//遮蔽层
class Coating  : public QWidget,public Singleton<Coating>
{
	Q_OBJECT

	friend class Singleton<Coating>;
public:
	Coating(QWidget *parent=nullptr);
	~Coating();

	void setViewPort(QWidget* view);
	QWidget* getViewPort()const;

    void setBackgroundColor(const QColor&color);
    QColor getBackgroundColor()const;

	void popup(QWidget*w);

	/* 若 w 是当前正在显示的弹窗，先把遮罩与它解除绑定再交还调用方释放。
	 *
	 * 直接 delete popup 过的窗口是危险的：popup() 里 w 的 parent 被设成了 Coating，
	 * 而 m_popWidget 仍指着它。窗口一删，视口 Resize/Move 走到 onResize() 就会
	 * 解引用野指针。析构页面或换弹窗之前先调本函数，把三条线索一起断掉：
	 * 事件过滤器、parent 关系、m_popWidget。 */
	void dismiss(QWidget* w);
protected:
	bool eventFilter(QObject *watched, QEvent *event)override;
    void paintEvent(QPaintEvent *event)override;
	void resizeEvent(QResizeEvent *event)override;
	void keyPressEvent(QKeyEvent *event)override;
private:
	QWidget* m_viewPort{};
	/* 当前弹窗：它可能被调用方直接 delete（页面析构、换弹窗），
	 * 裸指针会在视口 resize 时被 onResize() 解引用。QPointer 在对象
	 * 销毁时自动置空，配合 dismiss() 构成双保险。 */
	QPointer<QWidget> m_popWidget;
	
	QColor m_backgroundColor{122,122,122,120};
	void onResize();
};

