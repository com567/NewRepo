#pragma once

#include <QComboBox>
#include <QList>
#include <QModelIndex>
#include <QPair>
#include <QSet>
#include <QString>
#include <QStringList>

class QStandardItemModel;

class ComboBox  : public QComboBox
{
	Q_OBJECT

public:
	ComboBox(QWidget *parent=nullptr);
	~ComboBox();

protected:
	bool eventFilter(QObject *watched, QEvent *event) override;
	void showPopup() override;
	void hidePopup() override;
private:
	bool m_isAllowedToHidePopup;
};

/*
 * 多选下拉筛选框（复用 ComboBox 的 QTreeView popup 与「点选不关闭」行为）。
 *
 * 用途：管理页的多维筛选，例如用户页同时勾选「正常 + 男 + 教职员工」。
 * 约定：
 *  - 第 0 行是「全部」代理项：点击它 = 清空所有勾选；它的显示文本会动态
 *    变成选中摘要（无勾选=全部 / 选中 1 项=该项文本 / 多项=已选 N 项），
 *    且 currentIndex 始终锁在 0，所以显示区永远显示摘要。
 *  - 第 1..N 行是勾选项，每项带 UserRole+1 的 value（写库/过滤用的库值或枚举值）。
 *  - checkedValues() 返回勾选的 value 集合；空集合 = 不过滤 = 全部。
 *  - 勾选变化发 checkedChanged()；不清空 currentIndex 语义，页面只连这个信号。
 *  - 鼠标事件在 viewport 上被吞掉，QComboBox 不会把点击项设为 currentIndex，
 *    popup 也不会被点掉，方便连续勾选。
 */
class MultiSelectComboBox : public ComboBox
{
	Q_OBJECT

public:
	explicit MultiSelectComboBox(QWidget* parent = nullptr);
	~MultiSelectComboBox();

	// items: {显示文本, value}。value 空串的项不会被计入 checkedValues。
	void setCheckableItems(const QList<QPair<QString, QString>>& items);

	QSet<QString> checkedValues() const;
	QStringList checkedTexts() const;
	int checkedCount() const;
	// 没有任何勾选 = 不过滤 = 全部
	bool isCheckedAll() const;

	void setCheckedValues(const QSet<QString>& values);
	void clearChecked();

signals:
	void checkedChanged();

protected:
	bool eventFilter(QObject* watched, QEvent* event) override;

private:
	void refreshDisplay();
	void toggleAt(const QModelIndex& index);

	QStandardItemModel* m_checkModel{ nullptr };
};
