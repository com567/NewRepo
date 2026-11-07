#pragma once

#include <QWidget>
#include <QVector>


class FloatingLayout : public QWidget
{
	Q_OBJECT
	Q_DISABLE_COPY(FloatingLayout)

public:
	explicit FloatingLayout(QWidget* parent = nullptr);
	~FloatingLayout() override;

	//把控件纳入本布局管理（会自动 reparent 到本控件上）
	//keepWithPrev = true 时，本控件不允许与前面一个控件被换行拆开
	void addWidget(QWidget* widget, int stretch = 0, bool keepWithPrev = false);
	//修改已加入控件的拉伸系数
	void setStretch(QWidget* widget, int stretch);

	void setHSpacing(int spacing) { m_hSpace = qMax(0, spacing); relayout(); }
	void setVSpacing(int spacing) { m_vSpace = qMax(0, spacing); relayout(); }
	int hSpacing() const { return m_hSpace; }
	int vSpacing() const { return m_vSpace; }

	//宽度给定为 w 时，按换行规则算出需要多少高度（父布局靠它自适应）
	int heightForWidth(int width) const override;
	QSize sizeHint() const override;
	QSize minimumSizeHint() const override;

protected:
	void resizeEvent(QResizeEvent* event) override;

private:
	struct Item
	{
		QWidget* widget = nullptr;
		int stretch = 0;
		bool keepWithPrev = false;	//true：不许和前一个控件被换行拆开
	};

	//单项在布局里的尺寸信息
	struct ItemMetric
	{
		int minWidth = 0;	//可压缩下限
		int hintWidth = 0;	//期望宽度（sizeHint）
		int height = 0;		//行内使用的高度
	};

	//行内临时数据
	struct RowItem
	{
		QWidget* w = nullptr;
		int minW = 0;
		int hintW = 0;
		int h = 0;
		int stretch = 0;
		bool fixedW = false;	//宽度锁死（min == max）
		bool glue = false;		//粘附前一项
	};

	ItemMetric metricFor(QWidget* widget) const;
	//按最小宽度贪心分行（粘附链整组挪行），relayout 与 wrappedHeight 共用
	QVector<QVector<RowItem>> packRows(int availWidth) const;
	int wrappedHeight(int availWidth) const;
	void relayout();

	QVector<Item> m_items;
	int m_hSpace = 12;	//水平间距
	int m_vSpace = 8;	//行距
};
