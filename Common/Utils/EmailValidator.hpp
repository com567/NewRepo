#pragma once
#include <QRegularExpression>
#include <QString>

/*
 * 公司邮箱格式校验（单一来源，界面与 Service 共用同一套规则）。
 *
 * 规则：公司所有部门邮箱统一使用企业域名，必须是 name@91.com。
 *   - 本地部分：字母 / 数字 / . _ % + -，且不能以点开头或结尾、不能出现连续点
 *   - 域名部分：固定 @91.com，大小写不敏感（@91.COM 也算合法，落库前统一转小写）
 *   - 空串视为「未填写」：邮箱是选填项，空值合法；填了就必须合规
 *
 * 放在 header-only 里，界面（DeptAddDlg 等）和 Service（落库兜底）都能直接 include，
 * 新增的邮箱输入框只要调 EmailValidator::isValid 即可复用，不用各自再写一遍正则。
 */
namespace EmailValidator
{
// 企业域名后缀（含 @），提示文案与校验共用，避免两处字符串不一致
inline QString suffix()
{
	return QStringLiteral("@91.com");
}

// 输入框下方的红色提示文案
inline QString errorText()
{
	return QStringLiteral("邮箱格式不正确，必须是 name@91.com 形式");
}

/*
 * 只判断「非空且合规」。调用方需要先决定空值是否放行：
 *   - 选填字段：空直接跳过校验（isValid 对空串返回 true）
 *   - 必填字段：先判 isEmpty() 再调 isValid
 */
inline bool isValid(const QString& email)
{
	const QString value = email.trimmed();
	if (value.isEmpty()) {
		return true;
	}

	// 静态构造一次，避免每次输入都编译正则
	// (?!.*\.\.) 禁掉连续点；首尾字符限定为非点，顺带挡掉「.a@」和「a.@」
	static const QRegularExpression re(QStringLiteral(
		"^(?!.*\\.\\.)[A-Za-z0-9](?:[A-Za-z0-9._%+-]*[A-Za-z0-9_%+-])?@91\\.com$"),
		QRegularExpression::CaseInsensitiveOption);
	return re.match(value).hasMatch();
}

// 落库前的规范化：去空白 + 域名小写（本地部分保持原样，邮箱本地部分理论区分大小写）
inline QString normalized(const QString& email)
{
	const QString value = email.trimmed();
	if (value.isEmpty()) {
		return value;
	}
	const int at = value.lastIndexOf(QLatin1Char('@'));
	if (at < 0) {
		return value;
	}
	return value.left(at + 1) + value.mid(at + 1).toLower();
}
} // namespace EmailValidator
