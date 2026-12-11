#include "NotifyTipManager.h"
#include <QWidget>
#include <QDebug>
#include <QEvent>

NotifyTipManager::NotifyTipManager(QObject *parent)
	: QObject(parent)
	,m_holder(2000)
	,m_notifyTipSize(420,60)
{
connect(this, &NotifyTipManager::newNotifyTip, this, &NotifyTipManager::slot_newNotifyTip);
}

NotifyTipManager::~NotifyTipManager()
{
	
}


//parent==loginpage
void NotifyTipManager::setViewPort(QWidget* parent)
{
	if (!parent)return;
	// 如果已有视口，先移除旧的事件过滤器
	if (m_viewPort && m_viewPort != parent) {
		m_viewPort->removeEventFilter(this);
		if (auto oldWin = m_viewPort->window()) oldWin->removeEventFilter(this);
	}

	if (m_viewPort != parent) {
	  m_viewPort = parent;
	  m_viewPort->installEventFilter(this);
	}
	
}

QWidget* NotifyTipManager::ViewPort() const
{
	return m_viewPort;
}

NotifyTipBox* NotifyTipManager::addNotifyTip(NotifyTipBox::Message_type type)
{
	auto T=m_notifyTips.emplaceBack(new NotifyTipBox(type));
	// 在 addNotifyTip(...) 开头加
	qDebug() << "addNotifyTip called, type=" << type << " viewport=" << (void*)m_viewPort << " tipptr=" << T;
	emit newNotifyTip(T,m_notifyTips.size()-1);
	return T;
}

NotifyTipBox* NotifyTipManager::addNotifyTip(NotifyTipBox::IconType type, QString call_word)
{
    auto T=m_notifyTips.emplaceBack(new NotifyTipBox(type,call_word));
    emit newNotifyTip(T,m_notifyTips.size()-1);
	return T;
}

NotifyTipBox* NotifyTipManager::addNotifyTip(qint32 delay, NotifyTipBox::Message_type type)
{
	auto T = m_notifyTips.emplaceBack(new NotifyTipBox(type,delay));
	emit newNotifyTip(T, m_notifyTips.size() - 1);
	return T;
}


NotifyTipBox* NotifyTipManager::addNotifyTip(NotifyTipBox& tip)
{	   
	auto T=m_notifyTips.emplaceBack(&tip);
    emit newNotifyTip(T,m_notifyTips.size()-1);
	return T;
}



void NotifyTipManager::setHolder(qint32 ms)
{
    	m_holder = ms;
}

qint32 NotifyTipManager::holder() const
{
	return m_holder;
}



bool NotifyTipManager::eventFilter(QObject* obj, QEvent* event)
{
	if (!m_viewPort) return false;

	// 处理视口自身的 Resize，或顶层窗口/视口的 Move（窗口移动时需要重新定位提示）
	if (obj == m_viewPort || obj == m_viewPort->window()) {
		if (event->type() == QEvent::Resize || event->type() == QEvent::Move) {
			// 重新计算居中位置
			m_notifyTipPos.rx() = (m_viewPort->width() - m_notifyTipSize.width()) / 2;
			m_notifyTipPos.ry() = 40;

			// 将所有已创建且可见的提示框移动到新的位置
			for (auto tip : m_notifyTips) {
				if (!tip) continue;
				// 仅移动当前属于视口的并且可见的提示框
				if (tip->parent() == m_viewPort && tip->isVisible()) {
					tip->move(m_notifyPos());
				}
			}
		}
	}
	return false;
}


QPoint NotifyTipManager::m_notifyPos() const
{
	return QPoint(m_notifyTipPos.x(), m_notifyTipPos.y());
}


void NotifyTipManager::slot_newNotifyTip(NotifyTipBox* tip, int index) {
	if (!tip) {
		return;
	}
	if (!ViewPort())
	{
		// 还没挂视口：这条提示永远不会显示。容器里是 new 出来的对象，
		// 不收走就成了无 parent 的孤儿（QPointer 之外没人再持有它）。
		// 注意只在此分支释放，且必须先从容器摘掉，避免之后按悬空指针遍历。
		m_notifyTips.removeOne(tip);
		tip->deleteLater();
		return;
	}
		tip->setParent(m_viewPort);
		tip->setFixedSize(m_notifyTipSize);
		tip->move(m_notifyPos());
		tip->show();
			
	connect(tip, &NotifyTipBox::disappeared, this, [this, tip]() {
		m_notifyTips.removeOne(tip);
		tip->deleteLater();
		},Qt::QueuedConnection);
		tip->Begin_animate(); 
}

