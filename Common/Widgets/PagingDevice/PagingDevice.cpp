#include "PagingDevice.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
#include <QPolygonF>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QComboBox>
#include <QToolButton>

namespace {
	//页码按钮统一尺寸，正方形更好点
	constexpr int kNavIconSize = 16;
	constexpr int kBtnSize = 28;
	//页码按钮最多同时显示的个数
	constexpr int kMaxPageButtons = 10;

	//导航按钮的四种形状（只在图标资源缺失时用于自绘兜底）
	enum class NavShape { Home, Prev, Next, End };

	QToolButton* makeNavButton(const QString& tip)
	{
		auto btn = new QToolButton;
		btn->setToolTip(tip);
		btn->setAccessibleName(tip);
		btn->setIconSize(QSize(kNavIconSize, kNavIconSize));
		btn->setFixedSize(kBtnSize, kBtnSize);
		btn->setCursor(Qt::PointingHandCursor);
		btn->setAutoRaise(true);
		btn->setToolButtonStyle(Qt::ToolButtonIconOnly);
		return btn;
	}

	//资源里拿不到图标时，用 QPainter 画一个箭头/首尾图标：
	//宁可画个图形，也不能把"首页""上页"这种文字怼在图标按钮上。
	QPixmap makeNavFallback(NavShape shape, int size)
	{
		QPixmap pm(size, size);
		pm.fill(Qt::transparent);

		QPainter p(&pm);
		p.setRenderHint(QPainter::Antialiasing, true);
		p.setPen(Qt::NoPen);
		p.setBrush(QColor(90, 90, 90));

		const qreal s = size;
		const qreal mid = s / 2.0;
		QPolygonF tri;

		switch (shape) {
		case NavShape::Prev:
			tri << QPointF(s * 0.62, s * 0.16) << QPointF(s * 0.28, mid) << QPointF(s * 0.62, s * 0.84);
			p.drawPolygon(tri);
			break;
		case NavShape::Next:
			tri << QPointF(s * 0.38, s * 0.16) << QPointF(s * 0.72, mid) << QPointF(s * 0.38, s * 0.84);
			p.drawPolygon(tri);
			break;
		case NavShape::Home:
			p.drawRect(QRectF(s * 0.24, s * 0.16, s * 0.10, s * 0.68));	//开头竖杠 + 左箭头 = 到首页
			tri << QPointF(s * 0.74, s * 0.16) << QPointF(s * 0.40, mid) << QPointF(s * 0.74, s * 0.84);
			p.drawPolygon(tri);
			break;
		case NavShape::End:
			tri << QPointF(s * 0.26, s * 0.16) << QPointF(s * 0.60, mid) << QPointF(s * 0.26, s * 0.84);
			p.drawPolygon(tri);
			p.drawRect(QRectF(s * 0.66, s * 0.16, s * 0.10, s * 0.68));	//右箭头 + 末尾竖杠 = 到尾页
			break;
		}

		return pm;
	}

	//给导航按钮套图标；拿不到就自绘同形状图标，按钮永远显示且永远是图形
	void applyNav(QToolButton* btn, const QIcon& ico, NavShape shape)
	{
		if (ico.isNull()) {
			btn->setIcon(QIcon(makeNavFallback(shape, kNavIconSize)));
		}
		else {
			btn->setIcon(ico);
		}
		btn->setText(QString());
		btn->setToolButtonStyle(Qt::ToolButtonIconOnly);
		btn->setFixedSize(kBtnSize, kBtnSize);
		btn->setVisible(true);
	}
}

PagingDevice::PagingDevice(QWidget* parent)
	: QWidget(parent)
{
	setObjectName(QStringLiteral("PagingDevice"));
	//分页条自身有固定高度，避免被上层布局压扁到看不见
	setMinimumHeight(kBtnSize + 8);

	//页码按钮区：单独一个布局，rebuild 时整体清空重建
	auto pagesBox = new QWidget(this);
	m_pagesLayout = new QHBoxLayout(pagesBox);
	m_pagesLayout->setContentsMargins(0, 0, 0, 0);
	m_pagesLayout->setSpacing(4);

	m_totalLabel = new QLabel(this);
	m_homeBtn = makeNavButton(QStringLiteral("首页"));
	m_prevBtn = makeNavButton(QStringLiteral("上一页"));
	m_nextBtn = makeNavButton(QStringLiteral("下一页"));
	m_endBtn = makeNavButton(QStringLiteral("尾页"));

	//先给自绘的默认图标：调用方没配 setNavIcon 时按钮也不会是空白方块
	applyNav(m_homeBtn, QIcon(), NavShape::Home);
	applyNav(m_prevBtn, QIcon(), NavShape::Prev);
	applyNav(m_nextBtn, QIcon(), NavShape::Next);
	applyNav(m_endBtn, QIcon(), NavShape::End);

	auto lay = new QHBoxLayout(this);
	lay->setContentsMargins(8, 2, 8, 2);
	lay->setSpacing(8);
	//两侧 stretch 让内容始终水平居中
	lay->addStretch(1);
	lay->addWidget(m_totalLabel);
	lay->addWidget(m_homeBtn);
	lay->addWidget(m_prevBtn);
	lay->addWidget(pagesBox);
	lay->addWidget(m_nextBtn);
	lay->addWidget(m_endBtn);

	// 跳页框 + 每页条数：都在同一条分页栏上，不额外占一行
	m_jumpBox = new QSpinBox(this);
	m_jumpBox->setRange(1, 1);
	m_jumpBox->setFixedWidth(76);
	m_jumpBox->setSuffix(QStringLiteral(" 页"));
	m_jumpBox->setToolTip(QStringLiteral("输入页码后按回车跳转"));
	m_jumpBox->setAccessibleName(QStringLiteral("跳至指定页"));

	m_pageSizeBox = new QComboBox(this);
	m_pageSizeBox->addItem(QStringLiteral("10 条"), 10);
	m_pageSizeBox->addItem(QStringLiteral("20 条"), 20);
	m_pageSizeBox->addItem(QStringLiteral("50 条"), 50);
	m_pageSizeBox->setFixedWidth(80);
	m_pageSizeBox->setToolTip(QStringLiteral("每页显示条数"));
	m_pageSizeBox->setAccessibleName(QStringLiteral("每页显示条数"));

	lay->addWidget(m_jumpBox);
	lay->addWidget(m_pageSizeBox);
	lay->addStretch(1);

	//按钮样式：作用域限定在本控件内，不污染全局 QSS
	QStringList qss;
	qss << QStringLiteral("#PagingDevice QLabel{ color: rgb(120, 120, 120); }");
	qss << QStringLiteral(
		"#PagingDevice QToolButton{"
		" border: none; border-radius: 4px; padding: 0px;"
		" font: 10pt; color: rgb(60, 60, 60); background: transparent;"
		"}");
	qss << QStringLiteral(
		"#PagingDevice QToolButton:hover{"
		" color: rgb(24, 144, 255); background: rgb(230, 240, 255);"
		"}");
	qss << QStringLiteral(
		"#PagingDevice QToolButton:checked{"
		" color: rgb(255, 255, 255); background: rgb(24, 144, 255);"
		"}");
	qss << QStringLiteral(
		"#PagingDevice QToolButton:disabled{"
		" color: rgb(190, 190, 190); background: transparent;"
		"}");
	qss << QStringLiteral(
		"#PagingDevice QSpinBox,#PagingDevice QComboBox{"
		" border: 1px solid rgb(220,223,230); border-radius: 4px;"
		" height: 22px; font: 10pt; color: rgb(96,98,102); background: white;"
		"}");
	setStyleSheet(qss.join(QLatin1Char(' ')));

	// 页码按钮池：只创建一次，翻页时复用，避免每次重建 + deleteLater 造成短暂重叠
	for (int i = 0; i < kMaxPageButtons; ++i) {
		auto btn = new QToolButton(this);
		btn->setCheckable(true);
		btn->setFixedSize(kBtnSize, kBtnSize);
		btn->setCursor(Qt::PointingHandCursor);
		connect(btn, &QToolButton::clicked, this, [this, btn] {
			gotoPage(btn->property("page").toInt(), true);
		});
		m_pagesLayout->addWidget(btn);
		m_pageButtons.append(btn);
	}

	connect(m_homeBtn, &QToolButton::clicked, this, [this] { gotoPage(1, true); });
	connect(m_prevBtn, &QToolButton::clicked, this, [this] { gotoPage(m_page - 1, true); });
	connect(m_nextBtn, &QToolButton::clicked, this, [this] { gotoPage(m_page + 1, true); });
	connect(m_endBtn, &QToolButton::clicked, this, [this] { gotoPage(pageCount(), true); });
	connect(m_jumpBox, &QSpinBox::editingFinished, this, &PagingDevice::onJumpFinished);
	connect(m_pageSizeBox, QOverload<int>::of(&QComboBox::currentIndexChanged),
		this, &PagingDevice::onPageSizeChanged);

	rebuild();
}

int PagingDevice::pageCount() const
{
	const qint64 pages = (m_total + m_pageSize - 1) / m_pageSize;
	return static_cast<int>(qMax<qint64>(1, pages));
}

void PagingDevice::setTotalCount(qint64 total)
{
	if (total < 0) {
		total = 0;
	}
	if (m_total == total) {
		return;
	}
	m_total = total;
	//总页数变少时当前页可能越界，钳回最后一页（不发信号：这是数据侧的变化）
	gotoPage(m_page, false);
}

void PagingDevice::setPageSize(int size)
{
	const int safeSize = qMax(1, size);
	if (m_pageSize == safeSize) {
		return;
	}
	m_pageSize = safeSize;
	const int index = m_pageSizeBox->findData(safeSize);
	if (index >= 0 && index != m_pageSizeBox->currentIndex()) {
		// 阻塞的是下拉框自身的信号，不是 view 监听的 model 信号，安全
		const QSignalBlocker blocker(m_pageSizeBox);
		m_pageSizeBox->setCurrentIndex(index);
	}
	gotoPage(m_page, false);
}

void PagingDevice::onJumpFinished()
{
	gotoPage(m_jumpBox->value(), true);
}

void PagingDevice::onPageSizeChanged(int)
{
	const int size = m_pageSizeBox->currentData().toInt();
	if (size <= 0 || size == m_pageSize) {
		return;
	}
	m_pageSize = size;
	// 改每页条数后旧页码没有意义，统一回第一页
	m_page = 1;
	rebuild();
	emit pageSizeChanged(size);
}

void PagingDevice::setCurrentPage(int page)
{
	gotoPage(page, false);
}

void PagingDevice::setNavIcon(const QIcon& home, const QIcon& prev, const QIcon& next, const QIcon& end)
{
	//图标只是资源，缺失时自绘同形状图标兜底；四个按钮始终显示、始终是图形
	applyNav(m_homeBtn, home, NavShape::Home);
	applyNav(m_prevBtn, prev, NavShape::Prev);
	applyNav(m_nextBtn, next, NavShape::Next);
	applyNav(m_endBtn, end, NavShape::End);
	rebuild();
}

void PagingDevice::gotoPage(int page, bool emitSignal)
{
	const int clamped = qBound(1, page, pageCount());
	const bool changed = clamped != m_page;
	m_page = clamped;
	rebuild();
	if (emitSignal && changed) {
		emit pageChanged(m_page);
	}
}

void PagingDevice::rebuild()
{
	const int pages = pageCount();

	//总记录数 + 当前页/总页数始终显示（哪怕只有 1 页也照样显示）
	m_totalLabel->setText(QStringLiteral("共 %1 条   第 %2/%3 页")
		.arg(m_total)
		.arg(m_page)
		.arg(pages));

	//跳页框始终跟当前页/总页数一致；setValue 不会触发 editingFinished
	m_jumpBox->setRange(1, pages);
	m_jumpBox->setValue(m_page);

	//滑动窗口：最多显示 10 个页码，当前页尽量居中，靠边时不越界
	const int count = qMin(kMaxPageButtons, pages);
	int start = qMin(m_page - count / 2, pages - count + 1);
	start = qMax(1, start);

	//复用按钮池：只改文本/状态，不再逐个 new + deleteLater
	for (int i = 0; i < m_pageButtons.size(); ++i) {
		QToolButton* btn = m_pageButtons.at(i);
		if (i >= count) {
			btn->hide();
			continue;
		}
		const int n = start + i;
		btn->setProperty("page", n);
		btn->setText(QString::number(n));
		btn->setAccessibleName(QStringLiteral("第 %1 页").arg(n));
		btn->setChecked(n == m_page);
		btn->show();
	}

	//导航按钮的可用边界：首页/上一页卡在第 1 页，下一页/尾页卡在最后一页
	const bool onFirst = (m_page <= 1);
	const bool onLast = (m_page >= pages);
	m_homeBtn->setEnabled(!onFirst);
	m_prevBtn->setEnabled(!onFirst);
	m_nextBtn->setEnabled(!onLast);
	m_endBtn->setEnabled(!onLast);
}
