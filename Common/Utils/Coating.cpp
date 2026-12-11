#include "Coating.h"
#include <QPainter>
#include <QEvent>
#include <QResizeEvent>


Coating::Coating(QWidget *parent)
	: QWidget(parent)
{
	setFocusPolicy(Qt::StrongFocus);
	setAttribute(Qt::WA_StyledBackground);
}

Coating::~Coating()
{}

void Coating::setViewPort(QWidget * view)
{
	if(!view)return;


	m_viewPort = view;
	this->setParent(m_viewPort);
	this->hide();
	m_viewPort->installEventFilter(this);

	// 视口析构时先把遮罩摘出 Qt 对象树：Coating 由 Singleton 的静态裸指针持有，
	// 若被父对象的 children 列表 delete，instance() 就会留下野指针。
	// destroyed 信号在父对象删除 children 之前发出，此时摘钩才有效。
	connect(view, &QObject::destroyed, this, [this, view]() {
		if (m_viewPort != view) {
			return;	// 期间已切到别的视口，不要误摘
		}
		this->setParent(nullptr);
		m_viewPort = nullptr;
	});
}

QWidget* Coating::getViewPort() const
{
	return m_viewPort;
}

void Coating::setBackgroundColor(const QColor& color)
{
    m_backgroundColor = color;
}

QColor Coating::getBackgroundColor() const
{
	return m_backgroundColor;
}

void Coating::popup(QWidget* w)
{
	if(!m_viewPort||!w)
        return;

	w->installEventFilter(this);
	w->setParent(this);

	m_popWidget = w;

	this->setFocus();
	this->show();
	w->show();
}

void Coating::dismiss(QWidget* w)
{
	if (!w) return;

	// 只处理当前弹窗；不是它的话不动，避免误摘别的窗口的钩子
	if (m_popWidget == w) {
		m_popWidget->installEventFilter(nullptr);
		m_popWidget->setParent(nullptr);
		m_popWidget = nullptr;
		this->hide();
	}
}

bool Coating::eventFilter(QObject* watched, QEvent* event)
{
	if (watched == m_viewPort) {
		//根据视口的大小调整当前覆盖窗口的大小
		if (event->type() == QEvent::Resize) {
			auto resizeEvent = dynamic_cast<QResizeEvent*>(event);
			this->setGeometry(QRect(QPoint(0, 0), resizeEvent->size()));
		}
		else if (event->type() == QEvent::Close) {
			this->setParent(nullptr);
		}

	}
	else if (watched == m_popWidget)
	{
		if (!m_popWidget)
			return false;
		// 仅在 Hide 时收走遮罩：Close 事件先于弹窗自身的 closeEvent 送达，
		// 若 closeEvent 忽略关闭（如支付界面离开确认框点"否"），遮罩不应提前摘除
		if (event->type() == QEvent::Hide) {
			m_popWidget->installEventFilter(nullptr);
			m_popWidget->setParent(nullptr);
			m_popWidget = nullptr;
			this->hide();
		}
		else if (event->type() == QEvent::Show) {
			onResize();
		}
	}
	return false;
}

void Coating::paintEvent(QPaintEvent* event)
{
	   QPainter painter(this);
       painter.fillRect(rect(),m_backgroundColor);
}

void Coating::resizeEvent(QResizeEvent* event)
{
	onResize();
}

void Coating::keyPressEvent(QKeyEvent* event)
{
	  if(event->key() == Qt::Key_Escape)
      {
          this->close();
      }
}

void Coating::onResize()
{
	if (!m_popWidget)
		return;
	int x= (this->width()-m_popWidget->width())/2;
    int y= (this->height()-m_popWidget->height())/2;
    m_popWidget->move(x,y);
	

}

