#pragma once

#include "Common/Base/SensitiveWords.hpp"
#include "Common/Utils/Coating.h"
#include "Common/Widgets/MsgBox/MsgBox.h"

#include <QPair>
#include <QPointer>
#include <QString>
#include <QWidget>
#include <initializer_list>

/*
 * 表单敏感词闸门（header-only）
 *
 * 用途：所有「可输入文本」的弹窗在点确定时，把要写库的文本字段一次性交给
 * SensitiveGuard::check()；命中就弹警告框并拦下这次提交，Service 层再兜一道。
 *
 * 用法（在 on_define_clicked 里，必填/查重之后、写库之前）：
 *
 *     if (SensitiveGuard::hit({ { QStringLiteral("部门名称"), name },
 *                               { QStringLiteral("负责人"), leader } })) {
 *         return;                     // 警告框已经弹出来，什么都不写
 *     }
 *
 * 为什么要走 MsgBox 而不是 NotifyTip：用户要求「警告弹窗」，MsgBox 是项目里
 * 统一的警告框；点确定/取消/右上角关闭都会发 Closed，这里借它把正在编辑的
 * 弹窗重新挂回遮罩（Coating 收起时会连带隐藏下层弹窗，不恢复的话用户改完
 * 敏感词还得重新打开、重填一遍）。
 */
namespace SensitiveGuard
{
	struct Hit {
		QString field;   // 命中的字段名，如「部门名称」
		QString word;    // 命中的词库原词，如「傻逼」

		bool isEmpty() const { return word.isEmpty(); }
	};

	// 逐字段检查，返回第一个命中项；全部干净返回空 Hit
	inline Hit firstHit(std::initializer_list<std::pair<QString, QString>> fields)
	{
		for (const auto& field : fields) {
			const QString word = SensitiveWords::firstMatch(field.second);
			if (!word.isEmpty()) {
				return { field.first, word };
			}
		}
		return {};
	}

	// 命中就弹警告框并返回 true（调用方直接 return，即拦下这次保存）
	// restoreOwner=true：警告框关掉后把 owner 这个弹窗重新挂回遮罩。
	//   新增/修改弹窗传 true；登录页、个人中心这类页面内的表单传 false。
	inline bool hit(std::initializer_list<std::pair<QString, QString>> fields,
		QWidget* owner = nullptr, bool restoreOwner = false)
	{
		const Hit found = firstHit(fields);
		if (found.isEmpty()) {
			return false;
		}

		// 复用同一个警告框：进程内只留一份，避免每次点确定都 new 一个无人回收的弹窗
		static QPointer<MsgBox> box;
		if (!box) {
			box = new MsgBox(MsgBox::Warning);
		}
		// 复用前清掉上一轮的回调，否则点第 N 次会连带执行前面几次捕获的恢复逻辑
		QObject::disconnect(box, nullptr, nullptr, nullptr);
		box->setText(QStringLiteral("「%1」包含敏感词：%2，请修改后再提交。")
			.arg(found.field, found.word));

		const QPointer<QWidget> keep = (restoreOwner && owner) ? QPointer<QWidget>(owner) : QPointer<QWidget>();
		if (keep) {
			QObject::connect(box, &MsgBox::Closed, box, [keep]() {
				if (keep && !keep->isVisible()) {
					Coating::instance()->popup(keep);
				}
			});
		}

		Coating::instance()->popup(box);
		return true;
	}
}   // namespace SensitiveGuard
