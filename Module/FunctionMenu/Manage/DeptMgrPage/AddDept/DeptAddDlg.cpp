#include "Common/Notify/NotifyTipManager.h"
#include "Common/Utils/EmailValidator.hpp"
#include "Common/Utils/SensitiveGuard.hpp"
#include "ContextHolder.h"
#include "Domain/Entity/Dept.hpp"
#include "Service/DeptService.h"
#include "DeptAddDlg.h"
#include <QComboBox>
#include <QLabel>
#include <QLineEdit>
#include <QStandardItemModel>

/*
 * 同步邮箱输入框下方的红色提示，返回是否通过校验。
 * 空值放行：邮箱是选填项，只要填了就必须是 name@91.com。
 * 提示文案与规则都从 EmailValidator 取，界面和 Service 不会各说各话。
 */
static bool applyEmailValidation(QLineEdit* edit, QLabel* error)
{
	const bool ok = EmailValidator::isValid(edit->text());
	error->setText(ok ? QString() : EmailValidator::errorText());
	return ok;
}

DeptAddDlg::DeptAddDlg(QWidget* parent)
	: QWidget(parent)
	, ui(std::make_unique<Ui::DeptAddDlgClass>())
{
	ui->setupUi(this);
	setAttribute(Qt::WA_StyledBackground);

	connect(ui->PreviousDept, &QComboBox::currentIndexChanged,
		this, &DeptAddDlg::refreshLevelHint);
	// 边输边校验：但只打到第一个字符就红一片太吵，所以
	//   含 @ 之后才实时判（说明开始写域名了）
	//   失焦时无论如何补判一次（漏了 @ 的也能提示）
	//   清空时直接收掉红字
	connect(ui->email, &QLineEdit::textChanged, this, [this](const QString& text) {
		const QString value = text.trimmed();
		if (value.isEmpty() || !value.contains(QLatin1Char('@'))) {
			ui->emailError->clear();
			return;
		}
		applyEmailValidation(ui->email, ui->emailError);
	});
	connect(ui->email, &QLineEdit::editingFinished, this, [this]() {
		applyEmailValidation(ui->email, ui->emailError);
	});
	setEditDept(nullptr);
}

DeptAddDlg::~DeptAddDlg()
{
}

QString DeptAddDlg::titleHtml(const QString& text)
{
	return QStringLiteral("<html><head/><body><p><span style=\" font-size:18pt;\">%1</span></p></body></html>").arg(text);
}

void DeptAddDlg::clearFields()
{
	ui->DeptName->clear();
	ui->show_index->setValue(1);
	// 新增态随后由 refreshLevelHint() 按同级最大序号重算并锁成只读；
	// 修改态保持可编辑，让管理员能手工调整既有部门的顺序
	ui->show_index->setReadOnly(false);
	ui->show_index->setButtonSymbols(QAbstractSpinBox::UpDownArrows);
	ui->show_index->setToolTip(QString());
	ui->leader->clear();
	ui->phone->clear();
	ui->email->clear();
	ui->emailError->clear();   // clear() 在已是空串时不发 textChanged，这里兜底收掉红字
	ui->remark->clear();
	ui->ActiveYes->setChecked(true);
	ui->ActiveNo->setChecked(false);
	ui->PreviousDept->setEnabled(true);
}

void DeptAddDlg::setMaxOrderNums(const QHash<quint32, quint16>& maxOrderNums)
{
	m_maxOrderNums = maxOrderNums;
	// 数据晚于 setDepts/setCreateUnder 到达时补刷一次，保证显示的顺序是对的
	if (isCreate()) {
		refreshLevelHint();
	}
}

void DeptAddDlg::setExistingNames(const QSet<QString>& names)
{
	m_existingNames = names;
}

static void collectParents(const QList<std::shared_ptr<Dept>>& depts, QComboBox* box, int depth)
{
	for (const auto& dept : depts) {
		if (!dept || DeptService::levelOf(dept->dept_id) >= 3) {
			continue;   // 三级部门下面不允许再挂部门
		}
		QString indent;
		for (int i = 0; i < depth; ++i) {
			indent += QStringLiteral("    ");
		}
		box->addItem(indent + dept->dept_name
			+ QStringLiteral("（") + DeptService::levelName(dept->dept_id) + QStringLiteral("）"),
			QVariant::fromValue(dept));
		collectParents(dept->children, box, depth + 1);
	}
}

void DeptAddDlg::setDepts(const QList<std::shared_ptr<Dept>>& depts)
{
	setEditDept(nullptr);

	ui->PreviousDept->clear();
	if (depts.isEmpty()) {
		ui->PreviousDept->addItem(QStringLiteral("总公司（新建，ID 1）"), QVariant());
	}
	else {
		collectParents(depts, ui->PreviousDept, 0);
	}
	refreshLevelHint();
}

void DeptAddDlg::setCreateUnder(const std::shared_ptr<Dept>& parent)
{
	setEditDept(nullptr);

	ui->PreviousDept->clear();
	if (parent) {
		ui->PreviousDept->addItem(parent->dept_name
			+ QStringLiteral("（") + DeptService::levelName(parent->dept_id) + QStringLiteral("）"),
			QVariant::fromValue(parent));
		ui->PreviousDept->setEnabled(false);
	}
	refreshLevelHint();
}

void DeptAddDlg::setEditDept(const std::shared_ptr<Dept>& dept)
{
	m_editDept = dept;
	const bool create = isCreate();
	ui->titleLabel->setText(titleHtml(create
		? QStringLiteral("添加部门") : QStringLiteral("修改部门")));
	clearFields();

	if (create) {
		return;
	}

	ui->DeptName->setText(dept->dept_name);
	ui->show_index->setValue(static_cast<int>(dept->order_num));
	ui->leader->setText(dept->leader);
	ui->phone->setText(dept->phone);
	// setText 会发 textChanged，历史数据不合规时这里会直接把红字亮出来，
	// 提醒管理员顺手改掉，改不动就提交不了
	ui->email->setText(dept->email);
	ui->remark->setText(dept->remark);
	ui->ActiveYes->setChecked(dept->is_active != 0);
	ui->ActiveNo->setChecked(dept->is_active == 0);

	// 修改态沿用原上级：改父节点要级联重写子树 ancestors，当前不开放
	ui->PreviousDept->clear();
	ui->PreviousDept->addItem(QStringLiteral("ID %1（%2）")
		.arg(dept->parent_id)
		.arg(dept->parent_id == 0 ? QStringLiteral("无上级") : DeptService::levelName(dept->parent_id)),
		QVariant::fromValue(dept));
	ui->PreviousDept->setEnabled(false);
}

void DeptAddDlg::refreshLevelHint()
{
	const auto parent = ui->PreviousDept->currentData().value<std::shared_ptr<Dept>>();
	QString hint;
	QString defaultRemark;
	if (!parent) {
		hint = QStringLiteral("将创建：总公司（ID 1）");
		defaultRemark = QStringLiteral("总公司");
	}
	else if (parent->dept_id == 1) {
		hint = QStringLiteral("将创建：分公司（ID 2-50）");
		defaultRemark = QStringLiteral("分公司");
	}
	else {
		hint = QStringLiteral("将创建：大型部门（ID 51+，小型部门不入库）");
		defaultRemark = QStringLiteral("普通部门");
	}
	ui->levelHint->setText(hint);
	if (isCreate() && ui->remark->text().trimmed().isEmpty()) {
		ui->remark->setText(defaultRemark);
	}

	/*
	 * 显示顺序自动推导：同级（同 parent_id）已有最大序号 + 1。
	 * 分公司挂在总公司下、部门挂在分公司下，各自独立从 1 起算，
	 * 所以「第 4 个添加的分公司」就是 4，不需要用户手填。
	 * 这里只是预览；真正落库的值由 DeptService::insertDept 再算一次。
	 */
	if (isCreate()) {
		const quint32 parentId = parent ? parent->dept_id : 0;
		ui->show_index->setValue(
			DeptService::nextOrderNum(m_maxOrderNums.value(parentId, 0)));
		ui->show_index->setReadOnly(true);
		ui->show_index->setButtonSymbols(QAbstractSpinBox::NoButtons);
		ui->show_index->setToolTip(QStringLiteral("按同级部门的添加顺序自动编号，不可手动修改"));
	}
}

void DeptAddDlg::on_define_clicked()
{
	const bool create = isCreate();
	if (!ContextHolder::requireSuperAdmin(create
		? QStringLiteral("新增部门") : QStringLiteral("修改部门"))) {
		return;
	}

	const QString name = ui->DeptName->text().trimmed();
	if (name.isEmpty()) {
		NotifyTipManager::instance()->addNotifyTip(
			NotifyTipBox::IconType::Error, QStringLiteral("带*为必填项"));
		return;
	}
	// 查重只读内存里的全量部门名（DeptMgrPage::existingDeptNames()）；
	// 修改态要排除自己原来的名字，否则改别的字段也会被判重名
	const bool sameAsOrigin = m_editDept && m_editDept->dept_name == name;
	if (m_existingNames.contains(name) && !sameAsOrigin) {
		NotifyTipManager::instance()->addNotifyTip(
			NotifyTipBox::IconType::Error, QStringLiteral("部门名称已存在"));
		return;
	}
	// 敏感词闸门：部门名/负责人/备注任一命中就弹警告框并拦下这次保存。
	// 电话是纯数字、邮箱单独走 @91.com 校验，都不必再过词库。
	if (SensitiveGuard::hit({ { QStringLiteral("部门名称"), name },
			{ QStringLiteral("负责人"), ui->leader->text() },
			{ QStringLiteral("备注"), ui->remark->text() } },
		this, true)) {
		return;
	}
	// 邮箱不合规直接拦住：新增和修改都不许落库，红字已经挂在输入框下面了
	if (!applyEmailValidation(ui->email, ui->emailError)) {
		NotifyTipManager::instance()->addNotifyTip(
			NotifyTipBox::IconType::Error, EmailValidator::errorText());
		ui->email->setFocus();
		ui->email->selectAll();
		return;
	}

	auto dept = create ? std::make_shared<Dept>() : std::make_shared<Dept>(*m_editDept);
	dept->dept_name = name;
	// 新增态这个值只是占位：DeptService::insertDept 会按同级最大序号重新推导，
	// 权威值不来自界面；修改态才真正采用用户手填的顺序
	dept->order_num = static_cast<quint16>(ui->show_index->value());
	dept->leader = ui->leader->text().trimmed();
	dept->phone = ui->phone->text().trimmed();
	dept->email = EmailValidator::normalized(ui->email->text());
	dept->remark = ui->remark->text().trimmed();
	dept->is_active = ui->ActiveNo->isChecked() ? 0 : 1;

	if (create) {
		const auto parent = ui->PreviousDept->currentData().value<std::shared_ptr<Dept>>();
		dept->parent_id = parent ? parent->dept_id : 0;
	}

	ContextHolder::confirmSuperAdminWriteAsync(create
		? QStringLiteral("新增部门") : QStringLiteral("修改部门"),
		this,
		[this]() { close(); },   // 只隐藏，对象由 DeptMgrPage 复用，不能 WA_DeleteOnClose
		[dept, create]() -> AsyncWriteResult {
			auto* service = DeptService::instance();
			const bool ok = create ? service->insertDept(dept) : service->updateDept(dept);
			if (!ok) {
				return { false, QStringLiteral("保存失败，请检查部门层级或数据库连接") };
			}
			return { true, QStringLiteral("保存成功，ID:%1").arg(dept->dept_id) };
		},
		[this](const AsyncWriteResult& result) {
			NotifyTipManager::instance()->addNotifyTip(
				result.ok ? NotifyTipBox::IconType::Success : NotifyTipBox::IconType::Error,
				result.message);
			if (result.ok) {
				emit sig_saved();
			}
		});
}

void DeptAddDlg::on_remove_clicked()
{
	close();
}
