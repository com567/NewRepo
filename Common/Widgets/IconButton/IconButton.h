#pragma once

#include <QPushButton>

/**
 
 * 用法（代码或 .ui 提升均可）：
 *   auto btn = new IconButton(this);
 *   btn->setText("搜索");
 *   btn->setIcon(QIcon(":/Resources/Search.svg"));
 *   btn->setIconSize(QSize(18, 18));
 *   btn->setSpacing(8);
 */
class IconButton : public QPushButton
{
	Q_OBJECT
	//图标与文字之间的间距（像素），可在 .ui 里直接改
	Q_PROPERTY(int spacing READ spacing WRITE setSpacing)

public:
	explicit IconButton(QWidget* parent = nullptr);

	int spacing() const;
	void setSpacing(int px);

protected:
	void paintEvent(QPaintEvent* event) override;

private:
	int m_spacing{ 6 };
};
