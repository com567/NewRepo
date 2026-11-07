#include "FloatingLayout.h"

#include <QLayout>
#include <QResizeEvent>

FloatingLayout::FloatingLayout(QWidget* parent)
	: QWidget(parent)
{
	//高度随宽度变化（换行数会变），外层布局必须走 heightForWidth 才能正确分配高度
	QSizePolicy policy(QSizePolicy::Expanding, QSizePolicy::Preferred);
	policy.setHeightForWidth(true);
	setSizePolicy(policy);
}

FloatingLayout::~FloatingLayout()
{
	//子控件的 parent 是本控件，Qt 对象树自动销毁
}

void FloatingLayout::addWidget(QWidget* widget, int stretch, bool keepWithPrev)
{
	if (!widget) {
		return;
	}

	//已经在管理列表里就不重复加
	for (const Item& item : m_items) {
		if (item.widget == widget) {
			return;
		}
	}

	//从原父布局里摘出来（有的话）。搬家统一在这里做，调用方不要再手动 setParent，
	//否则控件会被迁移两次，多触发一轮 Hide/Show 事件
	if (QWidget* oldParent = widget->parentWidget(); oldParent && oldParent != this) {
		if (QLayout* oldLayout = oldParent->layout()) {
			oldLayout->removeWidget(widget);
		}
	}

	//保留原有的显隐状态；已经在兜里的不再换爹，避免多余的 Hide/Show 事件
	const bool visible = widget->isVisibleTo(widget->parentWidget());
	if (widget->parentWidget() != this) {
		widget->setParent(this);
		widget->setVisible(visible);
	}

	m_items.append({ widget, stretch, keepWithPrev });
	relayout();
}

void FloatingLayout::setStretch(QWidget* widget, int stretch)
{
	for (Item& item : m_items) {
		if (item.widget == widget) {
			item.stretch = stretch;
			relayout();
			return;
		}
	}
}

int FloatingLayout::heightForWidth(int width) const
{
	const QMargins mg = contentsMargins();
	const int avail = qMax(0, width - mg.left() - mg.right());
	return wrappedHeight(avail);
}

QSize FloatingLayout::sizeHint() const
{
	if (m_items.isEmpty()) {
		return QSize(0, 0);
	}

	const QMargins mg = contentsMargins();

	//自然宽度 = 所有控件按期望宽度排成一行
	int natural = 0;
	int count = 0;
	for (const Item& item : m_items) {
		const ItemMetric m = metricFor(item.widget);
		natural += qMax(1, m.hintWidth);
		++count;
	}
	natural += m_hSpace * qMax(0, count - 1) + mg.left() + mg.right();

	//在自然宽度下恰好单行，高度即单行高
	return QSize(natural, heightForWidth(natural));
}

QSize FloatingLayout::minimumSizeHint() const
{
	if (m_items.isEmpty()) {
		return QSize(0, 0);
	}

	const QMargins mg = contentsMargins();

	//最小尺寸 = 最宽/最高的单个控件（允许被外层压缩到极限再换行）
	int maxW = 0;
	int maxH = 0;
	for (const Item& item : m_items) {
		const ItemMetric m = metricFor(item.widget);
		maxW = qMax(maxW, qMax(1, m.minWidth));
		maxH = qMax(maxH, m.height);
	}

	return QSize(maxW + mg.left() + mg.right(), maxH + mg.top() + mg.bottom());
}

void FloatingLayout::resizeEvent(QResizeEvent* event)
{
	QWidget::resizeEvent(event);
	relayout();
}

FloatingLayout::ItemMetric FloatingLayout::metricFor(QWidget* widget) const
{
	ItemMetric m;

	const QSize hint = widget->sizeHint();
	const QSize minHint = widget->minimumSizeHint();

	//期望宽度：sizeHint 优先，取不到就用当前宽度兜底
	m.hintWidth = hint.width() > 0 ? hint.width() : qMax(0, widget->width());

	//可压缩下限：minimumSizeHint 与显式 minimumSize/minimumWidth 取最大
	m.minWidth = qMax(qMax(minHint.width(), widget->minimumSize().width()), widget->minimumWidth());

	//宽度被锁死（min == max）的控件不许压缩也不许拉伸
	if (widget->minimumWidth() > 0 && widget->minimumWidth() == widget->maximumWidth()) {
		m.minWidth = widget->minimumWidth();
		m.hintWidth = widget->minimumWidth();
	}

	//高度：sizeHint 优先，再用显式 min/max 高度夹一刀
	int h = hint.height() > 0 ? hint.height() : qMax(0, widget->height());
	h = qBound(widget->minimumHeight(), h, widget->maximumHeight());
	m.height = h;

	return m;
}

QVector<QVector<FloatingLayout::RowItem>> FloatingLayout::packRows(int availWidth) const
{
	QVector<QVector<RowItem>> rows;
	QVector<RowItem> row;
	int x = 0;

	for (const Item& it : m_items) {
		const ItemMetric m = metricFor(it.widget);

		RowItem ri;
		ri.w = it.widget;
		ri.minW = qMax(1, m.minWidth);
		ri.hintW = qMax(1, m.hintWidth);
		ri.h = m.height;
		ri.stretch = it.stretch;
		ri.fixedW = (it.widget->minimumWidth() > 0 && it.widget->minimumWidth() == it.widget->maximumWidth());
		ri.glue = it.keepWithPrev;

		//行里已有控件且放不下（按最小宽度算）
		if (!row.isEmpty() && x + m_hSpace + ri.minW > availWidth) {
			if (ri.glue) {
				//粘附项不许和前一项拆开：把包含前一项的整条粘附链挪到新行
				int s = row.size() - 1;
				while (s > 0 && row[s].glue) {
					--s;
				}
				//row[s] 是链头（glue == false），row[s..end] + 本项组成新行
				QVector<RowItem> moved = row.mid(s);
				moved.append(ri);
				rows.append(row.mid(0, s));
				row = moved;
			}
			else {
				rows.append(row);
				row.clear();
				row.append(ri);
			}
			//重算当前行占用宽度
			x = 0;
			for (int i = 0; i < row.size(); ++i) {
				if (i > 0) {
					x += m_hSpace;
				}
				x += row[i].minW;
			}
		}
		else {
			if (!row.isEmpty()) {
				x += m_hSpace;
			}
			x += ri.minW;
			row.append(ri);
		}
	}
	if (!row.isEmpty()) {
		rows.append(row);
	}

	return rows;
}

int FloatingLayout::wrappedHeight(int availWidth) const
{
	if (m_items.isEmpty()) {
		return 0;
	}

	const QMargins mg = contentsMargins();
	const auto rows = packRows(availWidth);

	int total = 0;
	for (const auto& row : rows) {
		int rowH = 0;
		for (const auto& ri : row) {
			rowH = qMax(rowH, ri.h);
		}
		total += rowH;
	}

	return mg.top() + total + qMax(0, rows.size() - 1) * m_vSpace + mg.bottom();
}

void FloatingLayout::relayout()
{
	if (m_items.isEmpty() || width() <= 0) {
		return;
	}

	const QMargins mg = contentsMargins();
	const int avail = qMax(0, width() - mg.left() - mg.right());
	const auto rows = packRows(avail);

	int y = mg.top();
	for (const auto& r : rows) {
		//行高取本行最高
		int rowH = 0;
		for (const auto& ri : r) {
			rowH = qMax(rowH, ri.h);
		}

		//剩余空间 = 行宽 - 所有最小宽度 - 间距
		int used = m_hSpace * qMax(0, r.size() - 1);
		for (const auto& ri : r) {
			used += ri.minW;
		}
		int extra = qMax(0, avail - used);

		QVector<int> widths(r.size());
		for (int i = 0; i < r.size(); ++i) {
			widths[i] = r[i].minW;
		}

		//1. 先把每项从最小宽度补到期望宽度（放得下就先恢复）
		for (int i = 0; i < r.size() && extra > 0; ++i) {
			if (r[i].fixedW) {
				continue;
			}
			const int want = r[i].hintW - widths[i];
			if (want > 0) {
				const int take = qMin(want, extra);
				widths[i] += take;
				extra -= take;
			}
		}

		//2. 还有剩余就按 stretch 比例摊给可拉伸项
		if (extra > 0) {
			int totalStretch = 0;
			int lastStretchIdx = -1;
			for (int i = 0; i < r.size(); ++i) {
				if (r[i].fixedW || r[i].stretch <= 0) {
					continue;
				}
				totalStretch += r[i].stretch;
				lastStretchIdx = i;
			}

			if (totalStretch > 0) {
				int given = 0;
				for (int i = 0; i < r.size(); ++i) {
					if (r[i].fixedW || r[i].stretch <= 0) {
						continue;
					}
					const int share = extra * r[i].stretch / totalStretch;
					widths[i] += share;
					given += share;
				}
				//整除的余数塞给最后一个可拉伸项，不留白
				widths[lastStretchIdx] += extra - given;
			}
		}

		//3. 摆放：垂直居中
		int cx = mg.left();
		for (int i = 0; i < r.size(); ++i) {
			r[i].w->setGeometry(cx, y + (rowH - r[i].h) / 2, widths[i], r[i].h);
			cx += widths[i] + m_hSpace;
		}

		y += rowH + m_vSpace;
	}
}
