#include "ListStateOverlay.h"

#include <QEvent>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QTimer>
#include <QTreeView>
#include <QVBoxLayout>

ListStateOverlay::ListStateOverlay(QTreeView* view)
	: QWidget(view)
	, m_view(view)
{
	setObjectName(QStringLiteral("ListStateOverlay"));
	// 顶层 QWidget 子类样式表背景默认不生效，必须开这个属性
	setAttribute(Qt::WA_StyledBackground, true);
	setStyleSheet(QStringLiteral(
		"#ListStateOverlay{background:rgba(255,255,255,228);}"
		"#ListStateOverlay QLabel{color:rgb(144,147,153);font-size:13px;}"
		"#ListStateOverlay QLabel#title{color:rgb(96,98,102);font-size:16px;font-weight:600;}"
		"#ListStateOverlay QPushButton{border:1px solid rgb(220,223,230);border-radius:4px;"
		"padding:6px 18px;color:rgb(96,98,102);background:white;}"
		"#ListStateOverlay QPushButton:hover{color:rgb(64,158,255);border-color:rgb(64,158,255);}"));

	auto* box = new QVBoxLayout(this);
	box->setContentsMargins(12, 12, 12, 12);
	box->setSpacing(10);

	m_title = new QLabel(this);
	m_title->setObjectName(QStringLiteral("title"));
	m_title->setAlignment(Qt::AlignCenter);
	m_detail = new QLabel(this);
	m_detail->setAlignment(Qt::AlignCenter);
	m_detail->setWordWrap(true);
	m_retry = new QPushButton(QStringLiteral("重试"), this);
	m_retry->setCursor(Qt::PointingHandCursor);

	box->addStretch(1);
	box->addWidget(m_title);
	box->addWidget(m_detail);
	box->addWidget(m_retry, 0, Qt::AlignCenter);
	box->addStretch(1);

	// 没有 gif 资源，用省略号动画做轻量忙碌指示，避免额外 IO
	m_animTimer = new QTimer(this);
	m_animTimer->setInterval(300);
	connect(m_animTimer, &QTimer::timeout, this, [this] {
		if (m_state != State::Loading) {
			return;
		}
		m_dots = (m_dots + 1) % 4;
		m_title->setText(QStringLiteral("正在加载%1")
			.arg(QString(m_dots, QLatin1Char('.'))));
	});

	connect(m_retry, &QPushButton::clicked, this, &ListStateOverlay::retryRequested);

	if (m_view) {
		m_view->installEventFilter(this);
		syncGeometry();
	}
	hide();
}

void ListStateOverlay::syncGeometry()
{
	if (!m_view) {
		return;
	}
	// viewport()->geometry() 已是相对 view 的坐标，覆盖数据区但不盖表头
	setGeometry(m_view->viewport()->geometry());
	raise();
}

bool ListStateOverlay::eventFilter(QObject* obj, QEvent* event)
{
	if (obj == m_view && event->type() == QEvent::Resize) {
		syncGeometry();
	}
	return QWidget::eventFilter(obj, event);
}

void ListStateOverlay::setState(State state, const QString& detail)
{
	m_state = state;
	m_detailText = detail;
	refreshContent();
	setVisible(state != State::Hidden);
	if (state == State::Loading) {
		m_animTimer->start();
	}
	else {
		m_animTimer->stop();
	}
	if (isVisible()) {
		syncGeometry();
		raise();
	}
}

void ListStateOverlay::refreshContent()
{
	m_dots = 0;
	switch (m_state) {
	case State::Loading:
		m_title->setText(QStringLiteral("正在加载..."));
		m_detail->setText(m_detailText);
		m_retry->hide();
		break;
	case State::Empty:
		m_title->setText(QStringLiteral("暂无数据"));
		m_detail->setText(m_detailText.isEmpty()
			? QStringLiteral("试试调整筛选条件") : m_detailText);
		m_retry->hide();
		break;
	case State::Error:
		m_title->setText(QStringLiteral("加载失败"));
		m_detail->setText(m_detailText.isEmpty()
			? QStringLiteral("请稍后重试") : m_detailText);
		m_retry->show();
		break;
	case State::Hidden:
		break;
	}
}
