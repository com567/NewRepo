#pragma once

#include <QStyledItemDelegate>

class QHeaderView;

class ButtonDelegate : public QStyledItemDelegate
{
	Q_OBJECT

public:
	struct Data {
		QPixmap icon;
		QString text;
		QColor color;
		QRect rect;
		int icon_size{10};
		int text_size{20};
	};

	ButtonDelegate(QObject* parent = nullptr);
	~ButtonDelegate() override;

	// 添加一个按钮（颜色可选，不传则使用默认色）
	void addData(const QPixmap& icon,const QString& text, const QColor& color = QColor(18, 150, 219));
	void addButton(std::shared_ptr<Data> data);

signals:
	// index 为单元格索引，buttonIndex 为按钮序号（从0开始）
	void clicked(const QModelIndex& index, int buttonIndex);

protected:
	void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override;
	bool editorEvent(QEvent* event, QAbstractItemModel* model, const QStyleOptionViewItem& option, const QModelIndex& index) override;
	bool eventFilter(QObject* object,QEvent* event) override;
private:
	QList<std::shared_ptr<Data>> m_buttons;
	QColor m_defaultColor;
	int m_spacing;
	int m_index;
	QHeaderView* headerView()const;
	void updateButton(const QRect&rect);

};
