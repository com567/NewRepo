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

