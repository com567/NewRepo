#include "Common/Utils/Coating.h"
#include "PayDlg.h"
#include "Replenishing.h"

#include <QAbstractButton>
#include <QButtonGroup>
#include <QGridLayout>
#include <QMessageBox>

Replenishing::Replenishing(QWidget *parent)
	: QWidget(parent)
	, ui(std::make_unique<Ui::ReplenishingClass>())
{
	ui->setupUi(this);

	Coating::instance()->setViewPort(this);

	// 金额网格3行4列均分可用空间
	if (auto* grid = qobject_cast<QGridLayout*>(ui->AmountGrid->layout())) {
		for (int row = 0; row < 3; ++row)
			grid->setRowStretch(row, 1);
		for (int col = 0; col < 4; ++col)
			grid->setColumnStretch(col, 1);
	}

	// 12个金额按钮互斥
	m_group = new QButtonGroup(this);
	m_group->setExclusive(true);
	const QList<QPushButton*> amountBtns = {
		ui->Amount_10, ui->Amount_20, ui->Amount_30, ui->Amount_50,
		ui->Amount_100, ui->Amount_150, ui->Amount_200, ui->Amount_300,
		ui->Amount_500, ui->Amount_1000, ui->Amount_2000, ui->Amount_3000
	};
	for (auto* btn : amountBtns) {
		m_group->addButton(btn);
	}
	connect(m_group, &QButtonGroup::buttonClicked, this, &Replenishing::onAmountClicked);
}

Replenishing::~Replenishing()
{
	// 支付窗可能还挂在 Coating 上（用户在前台切页时不一定已经关掉），
	// 先摘掉遮罩持有的指针再释放，避免 Coating 之后 onResize() 解引用野指针。
	if (m_payDlg) {
		Coating::instance()->dismiss(m_payDlg);
		delete m_payDlg.data();
	}
}

void Replenishing::clearSelection()
{
	// 注意：互斥按钮组中直接 setChecked(false) 不生效（Qt 会强制保持选中），
	// 需先临时解除互斥再取消选中
	if (auto* checkedBtn = m_group->checkedButton()) {
		m_group->setExclusive(false);
		checkedBtn->setChecked(false);
		m_group->setExclusive(true);
	}
	m_selectedAmount = 0;
	ui->SelectedAmount->setText(QStringLiteral("已选金额：--"));
}

void Replenishing::showEvent(QShowEvent* event)
{
	QWidget::showEvent(event);
	// Coating 单例可能已被其他页面 setViewPort 重新挂载，切回本页时重新挂载，
	// 否则支付弹窗会显示在其他页面上
	Coating::instance()->setViewPort(this);
	// 每次进入页面清除残留的金额选中态
	clearSelection();
}

void Replenishing::onAmountClicked(QAbstractButton* button)
{
	const quint32 amount = button->property("amount").toUInt();
	if (amount == 0)
		return;

	m_selectedAmount = amount;
	ui->SelectedAmount->setText(QString("已选金额：%1元").arg(amount));

	// 大额警告
	if (amount >= 1000) {
		QMessageBox::warning(this, QStringLiteral("支付提醒"),
			QStringLiteral("金额较大，请慎重考虑！"));
	}

	// 弹出支付弹窗（选择支付方式 -> 支付界面）
	if (m_payDlg) {
		// 上一单还没关就被点了新金额：直接 delete 会留下 Coating::m_popWidget 悬空，
		// 遮罩随窗口 resize 时 onResize() 就会访问已释放内存。
		Coating::instance()->dismiss(m_payDlg);
		delete m_payDlg.data();
	}
	m_payDlg = new PayDlg(amount);
	connect(m_payDlg, &PayDlg::finished, this, [this] {
		// 弹窗关闭后清除金额高亮，避免一直保持选中态
		clearSelection();
		});
	Coating::instance()->popup(m_payDlg);
}
