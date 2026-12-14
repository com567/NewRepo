#include "Coating.h"
#include <QApplication>
#include <QEvent>
#include <QKeyEvent>
#include <QPainter>
#include <QResizeEvent>


Coating::Coating(QWidget* parent)
	: QWidget(parent)
{
	setFocusPolicy(Qt::StrongFocus);
	setAttribute(Qt::WA_StyledBackground);
}

Coating::~Coating()
{}

void Coating::setViewPort(QWidget* view)
{
	if (!view) return;
	if (m_viewPort == view) return;	// 页面 showEvent 每次都调，重复挂载直接返回

	// 换视口：先把旧视口上的钩子摘干净，否则旧页面 resize 还会回调到这里
	if (m_viewPort) {
		m_viewPort->removeEventFilter(this);
	}
	QObject::disconnect(m_viewDestroyedConn);

	m_viewPort = view;
	m_viewPort->installEventFilter(this);

	/* 视口析构时先把遮罩摘出 Qt 对象树：Coating 由 Singleton 的静态裸指针持有，
	 * 若被父对象的 children 列表 delete，instance() 就会留下野指针。
	 * destroyed 信号在父对象删除 children 之前发出，此时摘钩才有效。 */
	m_viewDestroyedConn = connect(view, &QObject::destroyed, this, [this, view]() {
		if (m_viewPort != view) {
			return;	// 期间已切到别的视口，不要误摘
		}
		if (m_coverWindow) {
			m_coverWindow->removeEventFilter(this);
			m_coverWindow = nullptr;
		}
		qApp->removeEventFilter(this);
		m_popups.clear();
		m_popWidget = nullptr;
		this->setParent(nullptr);
		m_viewPort = nullptr;
	});

	// 遮罩正在显示时不搬动它：等本次弹窗收起后，下一次 popup 会重新挂到新窗口
	if (!m_popWidget) {
		this->setParent(view);
		this->setGeometry(QRect(QPoint(0, 0), view->size()));
		this->hide();
	}
}

QWidget* Coating::getViewPort() const
{
	return m_viewPort;
}

QWidget* Coating::currentPopup() const
{
	return m_popWidget;
}

void Coating::setBackgroundColor(const QColor& color)
{
	m_backgroundColor = color;
}

QColor Coating::getBackgroundColor() const
{
	return m_backgroundColor;
}

void Coating::setEscapeCloses(bool on)
{
	m_escapeCloses = on;
}

bool Coating::escapeCloses() const
{
	return m_escapeCloses;
}

void Coating::ensureHost()
{
	QWidget* host = m_viewPort ? m_viewPort->window() : nullptr;
	if (!host) host = m_viewPort;
	if (!host || m_coverWindow == host) return;

	if (m_coverWindow) {
		m_coverWindow->removeEventFilter(this);
	}
	m_coverWindow = host;
	this->setParent(host);
	host->installEventFilter(this);
}

void Coating::popup(QWidget* w)
{
	if (!m_viewPort || !w) return;

	ensureHost();

	// 同一个窗口再弹一次（MsgBox 这类复用实例）：唤醒并重新居中，不重复入栈
	if (m_popups.contains(w)) {
		m_popWidget = w;
		w->show();
		w->raise();
		this->show();
		syncGeometry();
		onResize();
		return;
	}

	w->installEventFilter(this);
	w->setParent(this);

	m_popups.append(w);
	m_popWidget = w;

	syncGeometry();
	this->raise();
	this->show();
	w->show();
	w->raise();
	onResize();

	/* 焦点锁：遮罩挡得住鼠标，挡不住 Tab —— 焦点链是窗口级的，
	 * 会从弹窗最后一个控件跳到遮罩外的按钮上。挂全局过滤器把焦点拽回来。 */
	qApp->installEventFilter(this);

	this->setFocus();
}

void Coating::dismiss(QWidget* w)
{
	if (!w) return;

	if (m_popWidget == w) {
		releasePopup(w);
		return;
	}

	// 不是最上层：只摘它自己的钩子，当前遮罩和上层弹窗都不受影响
	if (m_popups.removeAll(w) > 0) {
		w->removeEventFilter(this);
		w->setParent(nullptr);
	}
}

void Coating::releasePopup(QWidget* w)
{
	if (!w) return;

	w->removeEventFilter(this);
	w->setParent(nullptr);
	m_popups.removeAll(w);

	/* 回退到还可见的下层弹窗：「新增用户」里点保存弹出的身份验证框收起后，
	 * 底下那个新增弹窗要接着能用；如果下层已经被调用方关掉了（isVisible 为假）
	 * 就继续往下找，全都没有才真正收遮罩。 */
	m_popWidget = nullptr;
	for (int i = m_popups.size() - 1; i >= 0; --i) {
		QWidget* prev = m_popups.at(i).data();
		if (!prev) {
			m_popups.removeAt(i);
			continue;
		}
		if (prev->isVisible()) {
			m_popWidget = prev;
			break;
		}
	}

	if (m_popWidget) {
		onResize();
		return;	// 遮罩继续留着
	}

	qApp->removeEventFilter(this);
	m_escapeCloses = true;	// 复位，别把「Esc 无效」留给下一个弹窗
	this->hide();
}

bool Coating::eventFilter(QObject* watched, QEvent* event)
{
	if (watched == m_viewPort || watched == m_coverWindow) {
		// 承载窗口或视口尺寸变化时，遮罩跟着铺满，弹窗重新居中
		if (event->type() == QEvent::Resize) {
			syncGeometry();
			onResize();
		}
		else if (event->type() == QEvent::Close && watched == m_viewPort) {
			this->setParent(nullptr);
		}
		return false;
	}

	if (watched == m_popWidget) {
		// 仅在 Hide 时收走遮罩：Close 事件先于弹窗自身的 closeEvent 送达，
		// 若 closeEvent 忽略关闭（如支付界面离开确认框点"否"），遮罩不应提前摘除
		if (event->type() == QEvent::Hide) {
			releasePopup(qobject_cast<QWidget*>(watched));
		}
		else if (event->type() == QEvent::Show) {
			onResize();
		}
		return false;
	}

	/* 全局焦点拦截（只在遮罩显示期间装着这个过滤器）：
	 * 焦点想跑到遮罩子树外面就把它拽回弹窗，防止用户用 Tab 摸到被盖住的控件。 */
	if (m_popWidget && event->type() == QEvent::FocusIn) {
		auto* target = qobject_cast<QWidget*>(watched);
		if (target && target != this && !this->isAncestorOf(target)) {
			// 只拦同一个承载窗口内的焦点，别去动系统对话框之类的外部窗口
			QWidget* host = m_coverWindow ? m_coverWindow : m_viewPort;
			if (host && target->window() == host) {
				QWidget* back = m_popWidget->focusWidget();
				if (!back || !this->isAncestorOf(back)) {
					back = m_popWidget;
				}
				if (back) {
					back->setFocus(Qt::OtherFocusReason);
				}
				return true;
			}
		}
	}
	return false;
}

void Coating::paintEvent(QPaintEvent* event)
{
	Q_UNUSED(event);
	QPainter painter(this);
	painter.fillRect(rect(), m_backgroundColor);
}

void Coating::resizeEvent(QResizeEvent* event)
{
	Q_UNUSED(event);
	onResize();
}

void Coating::keyPressEvent(QKeyEvent* event)
{
	if (event->key() == Qt::Key_Escape) {
		if (m_escapeCloses) {
			this->close();
		}
		// 关闭被禁用的场景（身份验证）：Esc 交给弹窗自己决定，
		// 焦点在遮罩上时这里直接吞掉，不让它一路冒到主窗口去
		event->accept();
		return;
	}
	QWidget::keyPressEvent(event);
}

void Coating::syncGeometry()
{
	QWidget* host = m_coverWindow ? m_coverWindow : m_viewPort;
	if (!host) return;
	this->setGeometry(QRect(QPoint(0, 0), host->size()));
}

void Coating::onResize()
{
	if (!m_popWidget)
		return;
	int x = (this->width() - m_popWidget->width()) / 2;
	int y = (this->height() - m_popWidget->height()) / 2;
	m_popWidget->move(x, y);
}
