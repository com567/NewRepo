#include "Common/Notify/NotifyTipManager.h"
#include "ContextHolder.h"
#include "Domain/Entity/Dept.hpp"
#include "Service/DeptService.h"
#include "DeptAddDlg.h"
#include <QComboBox>
#include <QStandardItemModel>

DeptAddDlg::DeptAddDlg(QWidget* parent)
	: QWidget(parent)
	, ui(std::make_unique<Ui::DeptAddDlgClass>())
{
	ui->setupUi(this);
	setAttribute(Qt::WA_StyledBackground);

	connect(ui->PreviousDept, &QComboBox::currentIndexChanged,
		this, &DeptAddDlg::refreshLevelHint);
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
	ui->leader->clear();
	ui->phone->clear();
	ui->email->clear();
	ui->remark->clear();
	ui->ActiveYes->setChecked(true);
	ui->ActiveNo->setChecked(false);
	ui->PreviousDept->setEnabled(true);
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

	auto dept = create ? std::make_shared<Dept>() : std::make_shared<Dept>(*m_editDept);
	dept->dept_name = name;
	dept->order_num = static_cast<quint16>(ui->show_index->value());
	dept->leader = ui->leader->text().trimmed();
	dept->phone = ui->phone->text().trimmed();
	dept->email = ui->email->text().trimmed();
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
