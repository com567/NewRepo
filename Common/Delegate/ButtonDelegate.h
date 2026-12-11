#pragma once

#include <QStyledItemDelegate>
#include <QPersistentModelIndex>
#include <QColor>
#include <QIcon>
#include <QPixmap>

/*
 * 表格操作列的行内按钮组。
 *
 * 一个单元格就是一个盒子：往里加几个按钮都行（1/2/3/...），整列宽度按按钮数
 * 平均分配，每个按钮在自己的格子里居中画图标，四周留 kIconMargin 的边距，
 * 所以图标不会顶满格子。
 *
 * 按钮文字不画出来（格子里放不下），作为鼠标悬停提示和无障碍名称使用。
 * 每个按钮样式独立：常态色、悬停色、悬停底色各一套，所以"删除"可以常态蓝、
 * 悬停整块转红，而其它按钮保持蓝。
 */
class ButtonDelegate : public QStyledItemDelegate
{
	Q_OBJECT

public:
	struct Data {
		QIcon source;              // 原始图标（QIcon 才能按格子尺寸渲染清晰）
		QString text;              // 悬停提示 + 无障碍名称
		QColor color;              // 常态图标色
		QColor hoverColor;         // 悬停图标色
		QColor hoverBackground;    // 悬停底色；无效表示不画底色块
		QRect rect;                // 均分后在本单元格内的矩形（视口坐标）

		// 按当前格子尺寸着色后的渲染缓存，尺寸变了才重建
		mutable QPixmap iconCache;
		mutable QPixmap hoverIconCache;
		mutable int cacheSide{ -1 };
		mutable qreal cacheDpr{ -1.0 };
	};

	ButtonDelegate(QObject* parent = nullptr);
	~ButtonDelegate() override;

	// 往里加一个按钮。color / hoverColor 无效时用默认蓝；hoverBackground 无效则不画底色。
	void addData(const QIcon& icon, const QString& text,
		const QColor& color = QColor(18, 150, 219),
		const QColor& hoverColor = QColor(10, 110, 185),
		const QColor& hoverBackground = QColor());

	void addButton(std::shared_ptr<Data> data);

	// 常用预设：普通操作（蓝图标，悬停深蓝 + 淡蓝底）
	void addDefaultData(const QIcon& icon, const QString& text);
	// 危险操作（常态蓝，悬停整块变红 rgb(255,0,0) + 淡红底，起警示作用）
	void addDangerData(const QIcon& icon, const QString& text);

	// 操作列宽度 = 按钮数 × kDefaultButtonWidth，配合 QHeaderView::ResizeToContents
	QSize sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const override;

	// 把单色图标的 alpha 蒙版整体填成指定颜色，用于让图标跟随状态变色。
	// color 无效时直接返回原图。
	static QPixmap tintedPixmap(const QPixmap& source, const QColor& color);

signals:
	// index 为单元格索引，buttonIndex 为按钮序号（从0开始）
	void clicked(const QModelIndex& index, int buttonIndex);

protected:
	void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override;
	bool editorEvent(QEvent* event, QAbstractItemModel* model, const QStyleOptionViewItem& option, const QModelIndex& index) override;
	bool helpEvent(QHelpEvent* event, QAbstractItemView* view, const QStyleOptionViewItem& option, const QModelIndex& index) override;
private:
	QList<std::shared_ptr<Data>> m_buttons;
	int m_index;
	int m_hoverIndex{ -1 };             // 当前单元格内被悬停的按钮序号（-1 表示无）
	QPersistentModelIndex m_hoverModel; // 当前被悬停的单元格（持久索引）

	// 按按钮数均分单元格宽度；余数补给最后一个，保证右边不留缝
	void layoutRects(const QRect& cellRect) const;
	// 图标边长：格子短边减去两侧各 kIconMargin，且不超过 kMaxIconSide
	static int iconSide(const QRect& buttonRect);
	// 按 side/dpr 取图标位图并着色，尺寸不变时复用缓存
	void ensureCache(Data& data, int side, qreal dpr) const;
};
