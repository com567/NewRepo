#include "BreadcrumbBar.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QMouseEvent>

#include <functional>

namespace {

	/*
	 * 单个路径节点。
	 * 这里用回调而不是自定义信号，是为了避免 moc 处理 .cpp 内部类（Q_OBJECT 需要 moc 生成代码）。
	 */
	class CrumbLabel : public QLabel
	{
	public:
		CrumbLabel(const QString& text, int index, bool clickable, const QFont& font, QWidget* parent)
			: QLabel(text, parent)
			, m_index(index)
			, m_clickable(clickable)
		{
			setFont(font);
			setAttribute(Qt::WA_Hover, true);					// 不设置的话 :hover 样式不生效
			setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Preferred);

			if (m_clickable) {
				setCursor(Qt::PointingHandCursor);
				setToolTip(QStringLiteral("点击跳转到「%1」").arg(text));
				setStyleSheet(QStringLiteral(
					"QLabel{color:#57606a;background:transparent;padding:2px 6px;border-radius:4px;}"
					"QLabel:hover{color:#0055ff;background:#eaf2ff;}"));
			}
			else {
				setStyleSheet(QStringLiteral(
					"QLabel{color:#1f2328;background:transparent;padding:2px 6px;}"));
			}
		}

		std::function<void(int)> onClick;

	protected:
		void mouseReleaseEvent(QMouseEvent* event) override
		{
			if (m_clickable && onClick && event->button() == Qt::LeftButton
				&& rect().contains(event->position().toPoint())) {
				onClick(m_index);
				return;		// 命中后不再往父控件传，避免误触其它控件
			}
			QLabel::mouseReleaseEvent(event);
		}

	private:
		int m_index{ -1 };
		bool m_clickable{ false };
	};

}	// namespace

BreadcrumbBar::BreadcrumbBar(QWidget* parent)
	: QWidget(parent)
{
	m_layout = new QHBoxLayout(this);
	m_layout->setContentsMargins(0, 0, 0, 0);
	m_layout->setSpacing(0);
	m_layout->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);

	setSizePolicy(QSizePolicy::Minimum, QSizePolicy::Preferred);
}

BreadcrumbBar::~BreadcrumbBar()
{
}

void BreadcrumbBar::setCrumbs(const QStringList& titles)
{
	if (m_titles == titles && !m_items.isEmpty())
		return;
	m_titles = titles;
	rebuild();
}

void BreadcrumbBar::clear()
{
	setCrumbs(QStringList());
}

void BreadcrumbBar::rebuild()
{
	for (QWidget* item : m_items) {
		m_layout->removeWidget(item);
		item->deleteLater();
	}
	m_items.clear();

	const QFont base = font();
	const int last = m_titles.size() - 1;

	for (int i = 0; i <= last; ++i) {
		if (i > 0) {
			auto* separator = new QLabel(QStringLiteral("/"), this);
			separator->setFont(base);
			separator->setStyleSheet(QStringLiteral(
				"QLabel{color:#c3c9d1;background:transparent;padding:0 2px;}"));
			m_items.append(separator);
			m_layout->addWidget(separator);
		}

		QFont crumbFont = base;
		if (i == last) {
			crumbFont.setBold(true);
		}

		auto* crumb = new CrumbLabel(m_titles.at(i), i, i != last, crumbFont, this);
		crumb->onClick = [this](int index) { emit activated(index); };
		m_items.append(crumb);
		m_layout->addWidget(crumb);
	}
}
