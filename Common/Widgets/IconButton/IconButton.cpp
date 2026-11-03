#include "IconButton.h"
#include <QStyleOptionButton>
#include <QStylePainter>
#include <QFontMetrics>

IconButton::IconButton(QWidget* parent)
	: QPushButton(parent)
{
	//悬停变手指：光标挂在控件上，进入即生效，不需要 enter/leave 来回切换
	setCursor(Qt::PointingHandCursor);
	//打开 hover 属性，QSS 的 :hover 才会在自定义 paintEvent 下刷新
	setAttribute(Qt::WA_Hover);
	if (iconSize().isEmpty()) {
		setIconSize(QSize(16, 16));
	}
}

int IconButton::spacing() const
{
	return m_spacing;
}

void IconButton::setSpacing(int px)
{
	m_spacing = px < 0 ? 0 : px;
	update();
}

void IconButton::paintEvent(QPaintEvent* event)
{
	Q_UNUSED(event);

	//先让样式引擎画背景/边框（QSS 的 QPushButton 样式、:hover、:pressed 都走这里），
	//文字和图标清空，由我们自己排布
	QStyleOptionButton opt;
	opt.initFrom(this);
	if (isDown()) {
		opt.state |= QStyle::State_Sunken;
	}
	if (isChecked()) {
		opt.state |= QStyle::State_On;
	}
	opt.text.clear();
	opt.icon = QIcon();

	QStylePainter p(this);
	p.drawControl(QStyle::CE_PushButton, opt);

	//整体居中：图标(左) + 间距 + 文字(右)
	const QString label = text();
	const QSize box = iconSize();
	//悬停时取 QIcon::Active 模式的图（addPixmap 第二参数传 Active 即可换 hover 图标）
	QIcon::Mode mode = QIcon::Normal;
	if (!isEnabled()) {
		mode = QIcon::Disabled;
	}
	else if (underMouse()) {
		mode = QIcon::Active;
	}
	const QPixmap pix = icon().pixmap(box, mode);

	const QFontMetrics fm(font());
	const int textW = label.isEmpty() ? 0 : fm.horizontalAdvance(label);
	const int iconW = pix.isNull() ? 0 : box.width();
	const int gap = (iconW > 0 && textW > 0) ? m_spacing : 0;
	const int totalW = iconW + gap + textW;

	int x = (width() - totalW) / 2;
	if (iconW > 0) {
		p.drawPixmap(x, (height() - pix.height()) / 2, pix);
		x += iconW + gap;
	}
	if (textW > 0) {
		p.setPen(palette().color(QPalette::ButtonText));
		p.setFont(font());
		p.drawText(QRect(x, 0, textW, height()), Qt::AlignVCenter | Qt::AlignLeft, label);
	}
}
