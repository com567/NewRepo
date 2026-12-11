#include "ComboBox.h"
#include <QHeaderView>
#include <QMouseEvent>
#include <QStyledItemDelegate>
#include <QTreeView>
#include <memory>

namespace {
	// 下拉项高度固定 35px。仅在 showPopup 里累加总高不会改变每行实际高度，
	// 必须由 delegate 的 sizeHint 固定，QTreeView 才会按 35px 排布每一行。
	class FixedHeightItemDelegate : public QStyledItemDelegate
	{
	public:
		explicit FixedHeightItemDelegate(QObject* parent = nullptr)
			: QStyledItemDelegate(parent) {}

		QSize sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const override
		{
			QSize hint = QStyledItemDelegate::sizeHint(option, index);
			hint.setHeight(35);
			return hint;
		}
	};
}


ComboBox::ComboBox(QWidget *parent)
	: QComboBox(parent)
	,m_isAllowedToHidePopup(true)
{
	// QComboBox::setView 会接管 view 的所有权，所以这里最后 release 交给 Qt；
	// 中途任何一步失败 unique_ptr 仍能把 view 收走，不会漏。
	auto view = std::make_unique<QTreeView>();
	QTreeView* viewPtr = view.get();
	view->header()->hide();
	view->setUniformRowHeights(true);
	// 固定每个下拉项高度 35px（含多选筛选框的勾选行）
	view->setItemDelegate(new FixedHeightItemDelegate(viewPtr));
	QComboBox::setView(view.release());
	if (viewPtr)
		viewPtr->viewport()->installEventFilter(this);
	auto frame=findChild<QFrame*>();
	if (frame) {
		frame->installEventFilter(this);
	}
}

ComboBox::~ComboBox()
{}

static int countAllNodes(const QAbstractItemModel* m, const QModelIndex& parent = QModelIndex())
{
	int cnt = m->rowCount(parent);
	for (int r = 0; r < m->rowCount(parent); ++r) {
		cnt += countAllNodes(m, m->index(r, 0, parent));
	}
	return cnt;
}

bool ComboBox::eventFilter(QObject * watched, QEvent * event)
{
	auto frame = findChild<QFrame*>();
	if (watched == view()->viewport()) {
		// 只处理鼠标事件
		if (event->type() == QEvent::MouseButtonRelease) {
			
			auto mouseEvent = static_cast<QMouseEvent*>(event);
			if (!mouseEvent) return false;

			auto tv = qobject_cast<QTreeView*>(view());
			if (!tv) {
				// 回退：若不是树视图，按原逻辑
				m_isAllowedToHidePopup = false;
				return false;
			}

			// 如果点击命中某个索引（包含展开/折叠箭头区域），则不允许隐藏 popup
			QModelIndex idx = tv->indexAt(mouseEvent->pos());
			if (idx.isValid()) {
				m_isAllowedToHidePopup = false;
				return false; // 允许 view 继续处理事件（关键）
			}

			// 点击在 viewport 的空白区域：允许隐藏
			m_isAllowedToHidePopup = true;
			return false;
		}
		return false;
	} else if (watched == frame) {
		if (event->type() == QEvent::MouseButtonRelease) {
			auto mouseEvent = static_cast<QMouseEvent*>(event);
			if (mouseEvent && !frame->geometry().contains(mouseEvent->pos()))
				m_isAllowedToHidePopup = true;
		}
	}
	return false;
}

void ComboBox::showPopup()
{
	QComboBox::showPopup();
	m_isAllowedToHidePopup = false;

	auto tv = qobject_cast<QTreeView*>(view());
	if (!tv) return;

	// 展开所有项（或按需要展开）
	tv->expandAll();

	auto model = tv->model();
	if (!model) return;

	// 计算所需行数（展开后为 model 的所有节点数）
	int totalNodes = countAllNodes(model, QModelIndex());
	if (totalNodes <= 0) return;

	// 每行高度固定 35px（与 FixedHeightItemDelegate 一致）
	const int rowH = 35;

	int headerH = tv->isHeaderHidden() ? 0 : tv->header()->height();
	int desiredHeight = headerH + totalNodes * rowH;

	// 限制最大高度（可按需要调整）
	const int maxHeight = 400;
	if (desiredHeight > maxHeight) desiredHeight = maxHeight;

	// 应用到 view 与 popup frame
	tv->setMinimumHeight(desiredHeight);
	if (auto frame = findChild<QFrame*>()) {
		frame->setMinimumHeight(desiredHeight);
	}

	// 下拉列表最小宽度 180px：在水平布局里 combobox 会被压窄，
	// popup 默认跟着控件宽度走，导致「教职员工/超级管理员」等选项文本显示不全。
	// 与高度同口径在 showPopup 里统一设，三个页面的筛选框一次生效。
	constexpr int minPopupWidth = 180;
	tv->setMinimumWidth(minPopupWidth);
	if (auto frame = findChild<QFrame*>()) {
		frame->setMinimumWidth(minPopupWidth);
		// Qt 定位 popup 时可能只按 sizeHint 给宽度，这里兜底拉宽到 180
		if (frame->width() < minPopupWidth) {
			frame->resize(minPopupWidth, frame->height());
		}
	}
}

void ComboBox::hidePopup()
{
	if(m_isAllowedToHidePopup)
		QComboBox::hidePopup();
}


// ==================== MultiSelectComboBox ====================

#include <QStandardItemModel>
#include <QMouseEvent>
#include <QTreeView>

MultiSelectComboBox::MultiSelectComboBox(QWidget* parent)
	: ComboBox(parent)
	, m_checkModel(new QStandardItemModel(this))
{
	setModel(m_checkModel);
	// 显示区永远跟着第 0 行（摘要行），不让勾选操作改变它
	setCurrentIndex(0);
}

MultiSelectComboBox::~MultiSelectComboBox() = default;

void MultiSelectComboBox::setCheckableItems(const QList<QPair<QString, QString>>& items)
{
	m_checkModel->clear();

	// 第 0 行：全部代理项。不可勾选，点它清空全部选择。
	auto* allItem = new QStandardItem(QStringLiteral("全部"));
	allItem->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable);
	allItem->setData(QString(), Qt::UserRole + 1);
	m_checkModel->appendRow(allItem);

	for (const auto& item : items) {
		auto* checkItem = new QStandardItem(item.first);
		checkItem->setFlags(Qt::ItemIsEnabled | Qt::ItemIsUserCheckable);
		checkItem->setCheckState(Qt::Unchecked);
		checkItem->setData(item.second, Qt::UserRole + 1);
		m_checkModel->appendRow(checkItem);
	}
	refreshDisplay();
}

QSet<QString> MultiSelectComboBox::checkedValues() const
{
	QSet<QString> values;
	for (int row = 1; row < m_checkModel->rowCount(); ++row) {
		QStandardItem* item = m_checkModel->item(row);
		if (item && item->checkState() == Qt::Checked) {
			const QString value = item->data(Qt::UserRole + 1).toString();
			if (!value.isEmpty()) {
				values.insert(value);
			}
		}
	}
	return values;
}

QStringList MultiSelectComboBox::checkedTexts() const
{
	QStringList texts;
	for (int row = 1; row < m_checkModel->rowCount(); ++row) {
		QStandardItem* item = m_checkModel->item(row);
		if (item && item->checkState() == Qt::Checked) {
			texts.append(item->text());
		}
	}
	return texts;
}

int MultiSelectComboBox::checkedCount() const
{
	return checkedValues().size();
}

bool MultiSelectComboBox::isCheckedAll() const
{
	return checkedCount() == 0;
}

void MultiSelectComboBox::setCheckedValues(const QSet<QString>& values)
{
	for (int row = 1; row < m_checkModel->rowCount(); ++row) {
		QStandardItem* item = m_checkModel->item(row);
		if (!item) {
			continue;
		}
		const QString value = item->data(Qt::UserRole + 1).toString();
		item->setCheckState(values.contains(value) ? Qt::Checked : Qt::Unchecked);
	}
	refreshDisplay();
}

void MultiSelectComboBox::clearChecked()
{
	setCheckedValues({});
}

void MultiSelectComboBox::refreshDisplay()
{
	QStandardItem* allItem = m_checkModel->item(0);
	if (!allItem) {
		return;
	}
	const QStringList texts = checkedTexts();
	if (texts.isEmpty()) {
		allItem->setText(QStringLiteral("全部"));
	}
	else if (texts.size() == 1) {
		allItem->setText(texts.first());
	}
	else {
		allItem->setText(QStringLiteral("已选%1项").arg(texts.size()));
	}
	// 显示区锁回第 0 行；用 blockSignals 防止 currentIndexChanged 误触发页面重查
	const bool blocked = blockSignals(true);
	setCurrentIndex(0);
	blockSignals(blocked);
}

void MultiSelectComboBox::toggleAt(const QModelIndex& index)
{
	if (!index.isValid() || index.row() <= 0) {
		// 点「全部」行 = 清空
		clearChecked();
		emit checkedChanged();
		return;
	}
	QStandardItem* item = m_checkModel->item(index.row(), 0);
	if (!item) {
		return;
	}
	item->setCheckState(item->checkState() == Qt::Checked ? Qt::Unchecked : Qt::Checked);
	refreshDisplay();
	emit checkedChanged();
}

bool MultiSelectComboBox::eventFilter(QObject* watched, QEvent* event)
{
	// 只接管 popup 里 view 的鼠标释放：切换勾选后吞掉事件，
	// 防止 QComboBox 默认行为把该行设为 currentIndex 并关闭 popup。
	if (watched == view()->viewport() && event->type() == QEvent::MouseButtonRelease) {
		auto* tv = qobject_cast<QTreeView*>(view());
		auto* mouseEvent = static_cast<QMouseEvent*>(event);
		if (tv && mouseEvent && mouseEvent->button() == Qt::LeftButton) {
			QModelIndex idx = tv->indexAt(mouseEvent->pos());
			if (idx.isValid()) {
				toggleAt(idx);
			}
		}
		// 不调基类：基类会依据点击位置放开 m_isAllowedToHidePopup。
		// 多选场景需要 popup 一直开着，保持隐藏状态。
		return true;
	}
	return ComboBox::eventFilter(watched, event);
}
