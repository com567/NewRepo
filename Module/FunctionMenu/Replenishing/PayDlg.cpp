#include "Common/Notify/NotifyTipManager.h"
#include "PayDlg.h"

#include <QDateTime>
#include <QImage>
#include <QMessageBox>
#include <QPainter>
#include <QPolygonF>
#include <QRandomGenerator>

PayDlg::PayDlg(quint32 amount, QWidget* parent)
	: QWidget(parent)
	, ui(std::make_unique<Ui::PayDlgClass>())
	, m_amount(amount)
{
	ui->setupUi(this);

	setAttribute(Qt::WA_StyledBackground);

	// 生成订单号：HDY + 时间戳 + 4位随机数
	m_orderNo = QString("HDY%1%2")
		.arg(QDateTime::currentDateTime().toString("yyyyMMddHHmmsszzz"))
		.arg(QRandomGenerator::global()->bounded(1000, 10000));

	// 各页金额
	QString amountText = QString("%1元").arg(m_amount);
	ui->MethodAmountLab->setText(amountText);
	ui->PayAmountLab->setText(amountText);
	ui->SuccessAmountLab->setText(amountText);
	ui->OrderNoLab->setText(QString("订单号：%1").arg(m_orderNo));

	// 伪二维码占位（界面演示用，不包含真实支付信息）
	ui->QrCodeLab->setPixmap(makeFakeQr());
	ui->CheckLab->setPixmap(makeCheckIcon());

	ui->pages->setCurrentWidget(ui->MethodPage);

	connect(ui->CloseBtn, &QToolButton::clicked, this, &PayDlg::close);
	connect(ui->WechatBtn, &QPushButton::clicked, this, [this] { enterPay(QStringLiteral("微信支付")); });
	connect(ui->AlipayBtn, &QPushButton::clicked, this, [this] { enterPay(QStringLiteral("支付宝支付")); });
	connect(ui->UnionPayBtn, &QPushButton::clicked, this, [this] { enterPay(QStringLiteral("云闪付支付")); });
	connect(ui->CancelBtn, &QPushButton::clicked, this, &PayDlg::close);
	connect(ui->ExitPayBtn, &QPushButton::clicked, this, &PayDlg::close);
	connect(ui->DoneBtn, &QPushButton::clicked, this, &PayDlg::close);
	connect(ui->ConfirmPayBtn, &QPushButton::clicked, this, [this] {
		// 模拟支付成功，不涉及真实转账逻辑
		NotifyTipManager::instance()->addNotifyTip(NotifyTipBox::IconType::Success, "支付成功");
		ui->pages->setCurrentWidget(ui->SuccessPage);
		});
}

PayDlg::~PayDlg()
{
}

QString PayDlg::orderNo() const
{
	return m_orderNo;
}

void PayDlg::enterPay(const QString& method)
{
	m_method = method;
	ui->MethodLab->setText(QString("支付方式：%1").arg(m_method));
	ui->pages->setCurrentWidget(ui->PayPage);
}

void PayDlg::hideEvent(QHideEvent* event)
{
	QWidget::hideEvent(event);
	// 弹窗被关闭（取消/退出/完成）时通知页面清除金额高亮
	emit finished();
}

void PayDlg::closeEvent(QCloseEvent* event)
{
	// 仅支付界面（未完成支付）离开时需确认，选择方式页与成功页直接关闭
	if (ui->pages->currentWidget() == ui->PayPage) {
		auto ret = QMessageBox::question(this, QStringLiteral("支付提醒"),
			QStringLiteral("支付尚未完成，是否要离开支付界面？"),
			QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
		if (ret == QMessageBox::Yes)
			event->accept();
		else
			event->ignore();
	}
	else {
		event->accept();
	}
}

QPixmap PayDlg::makeFakeQr()
{
	const int N = 29;            // 模块数
	const int scale = 8;         // 每模块像素
	const int quiet = 4 * scale; // 留白区
	const QSize size(N * scale + quiet * 2, N * scale + quiet * 2);

	QImage img(size, QImage::Format_RGB32);
	img.fill(Qt::white);

	QPainter p(&img);
	p.setPen(Qt::NoPen);
	p.setBrush(Qt::black);

	// 固定种子的LCG，保证每次生成的图案一致
	quint32 seed = 20260909;
	auto rand = [&seed]() {
		seed = seed * 1103515245 + 12345;
		return (seed >> 8) & 0x7FFF;
	};

	// 随机数据区（避开三个定位角）
	for (int r = 0; r < N; ++r) {
		for (int c = 0; c < N; ++c) {
			bool inFinder = (r < 7 && c < 7) || (r < 7 && c >= N - 7) || (r >= N - 7 && c < 7);
			if (inFinder)
				continue;
			if (rand() % 100 < 47) {
				p.fillRect(QRect(c * scale + quiet, r * scale + quiet, scale, scale), Qt::black);
			}
		}
	}

	// 7x7 定位角（回字纹）
	auto drawFinder = [&](int row, int col) {
		QRect outer(col * scale + quiet, row * scale + quiet, 7 * scale, 7 * scale);
		p.fillRect(outer, Qt::black);
		p.fillRect(outer.adjusted(scale, scale, -scale, -scale), Qt::white);
		p.fillRect(outer.adjusted(2 * scale, 2 * scale, -2 * scale, -2 * scale), Qt::black);
	};
	drawFinder(0, 0);
	drawFinder(0, N - 7);
	drawFinder(N - 7, 0);

	p.end();
	return QPixmap::fromImage(img);
}

QPixmap PayDlg::makeCheckIcon()
{
	const int s = 96;
	QPixmap pm(s, s);
	pm.fill(Qt::transparent);

	QPainter p(&pm);
	p.setRenderHint(QPainter::Antialiasing);
	p.setPen(Qt::NoPen);
	p.setBrush(QColor(46, 204, 113)); // 绿色圆底
	p.drawEllipse(0, 0, s, s);

	QPen pen(Qt::white, 8, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
	p.setPen(pen);
	QPolygonF poly;
	poly << QPointF(s * 0.27, s * 0.52) << QPointF(s * 0.45, s * 0.70) << QPointF(s * 0.75, s * 0.35);
	p.drawPolyline(poly);
	p.end();
	return pm;
}
