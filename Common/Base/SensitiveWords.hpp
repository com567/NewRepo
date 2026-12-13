#pragma once

#include <QString>
#include <QStringList>

#include <algorithm>
#include <vector>

/*
 * 敏感词库（内存版，header-only）
 *
 * 设计要点：
 *  1. 内置词表是只读常量，可写词库是函数内静态容器 —— 避免跨 TU 的静态初始化顺序问题，
 *     也保证任何 TU include 这个头拿到的都是同一份内存词库。
 *  2. 运行时可以 add / remove / reset，改的是进程内存，不落盘；退出进程即恢复内置词表。
 *  3. 检测前先归一化：去掉空白与常见分隔符、英文转小写，挡住「毛 泽-东」「_admin_」这类
 *     简单拆分绕过。返回的是词库里的原词，方便 UI 提示「用户名包含敏感词：XX」。
 *
 * 用法：
 *     if (auto hit = SensitiveWords::firstMatch(name); !hit.isEmpty()) { ... }
 *     SensitiveWords::add("自定义词");
 */
class SensitiveWords final
{
public:
	// 命中第一个敏感词则返回词库原词，未命中返回空串
	static QString firstMatch(const QString& text);

	// 是否包含敏感词
	static bool contains(const QString& text)
	{
		return !firstMatch(text).isEmpty();
	}

	// 全部命中的原词（去重，按词库顺序）
	static QStringList matches(const QString& text);

	// 把命中的词替换成 maskChar（默认 *），用于展示/日志脱敏
	static QString mask(const QString& text, QChar maskChar = QChar(u'*'));

	// 运行时维护内存词库
	static void add(const QString& word);
	static bool remove(const QString& word);
	static void reset();

	static int size();
	static QStringList all();

private:
	static std::vector<QString>& words();
	static QString normalize(const QString& text);
};

namespace sensitive_words_detail {

/*
 * 内置词库分四组：
 *   1. 政治人物（近现代 / 当代 / 外国）—— 不适合当作用户账号、昵称、部门名展示；
 *   2. 侮辱性辱骂词汇；
 *   3. 歧视性 / 侮辱性称谓；
 *   4. 历史伤痛类称谓。
 * 后三组是"任何可输入文本的字段"都不该出现的词，由各表单在点确定时统一拦截。
 * 需要扩充时优先调 SensitiveWords::add()，或在这里按同样格式加 QStringLiteral。
 */
inline const std::vector<QString>& builtin()
{
	static const std::vector<QString> dict = {
		// —— 中国近现代领导人 / 历史人物 ——
		QStringLiteral("毛泽东"),
		QStringLiteral("周恩来"),
		QStringLiteral("蒋介石"),
		QStringLiteral("邓小平"),
		QStringLiteral("江泽民"),
		QStringLiteral("胡锦涛"),
		QStringLiteral("刘少奇"),
		QStringLiteral("华国锋"),
		QStringLiteral("宋庆龄"),
		QStringLiteral("宋美龄"),
		QStringLiteral("汪精卫"),
		QStringLiteral("李鸿章"),

		// —— 新中国当代领导人 ——
		QStringLiteral("习近平"),
		QStringLiteral("李克强"),
		QStringLiteral("温家宝"),
		QStringLiteral("朱镕基"),
		QStringLiteral("李鹏"),
		QStringLiteral("胡耀邦"),
		QStringLiteral("陈云"),
		QStringLiteral("万里"),
		QStringLiteral("乔石"),

		// —— 其他知名国家领导人 ——
		QStringLiteral("特朗普"),
		QStringLiteral("川普"),          // 特朗普的常见别称
		QStringLiteral("拜登"),
		QStringLiteral("奥巴马"),
		QStringLiteral("小布什"),
		QStringLiteral("高市早苗"),
		QStringLiteral("安倍晋三"),
		QStringLiteral("岸田文雄"),
		QStringLiteral("菅义伟"),
		QStringLiteral("马克龙"),
		QStringLiteral("默克尔"),
		QStringLiteral("朔尔茨"),
		QStringLiteral("普京"),
		QStringLiteral("梅德韦杰夫"),
		QStringLiteral("金正恩"),
		QStringLiteral("文在寅"),
		QStringLiteral("尹锡悦"),
		QStringLiteral("莫迪"),
		QStringLiteral("斯塔默"),
		QStringLiteral("苏纳克"),
		QStringLiteral("梅洛尼"),
		QStringLiteral("卢拉"),

		// —— 侮辱性 / 辱骂词汇 ——
		// 命中即拦：这些词出现在账号、昵称、部门名、菜单名、角色名、备注里都是不当展示
		QStringLiteral("你他妈"),
		QStringLiteral("他妈的"),
		QStringLiteral("妈的"),
		QStringLiteral("去你妈"),
		QStringLiteral("滚你妈"),
		QStringLiteral("操你妈"),
		QStringLiteral("草你妈"),
		QStringLiteral("日你妈"),
		QStringLiteral("草泥马"),
		QStringLiteral("狗日的"),
		QStringLiteral("狗娘养的"),
		QStringLiteral("王八蛋"),
		QStringLiteral("傻逼"),
		QStringLiteral("傻B"),
		QStringLiteral("傻比"),
		QStringLiteral("煞笔"),
		QStringLiteral("沙比"),
		QStringLiteral("二逼"),
		QStringLiteral("贱人"),
		QStringLiteral("贱货"),
		QStringLiteral("婊子"),
		QStringLiteral("畜生"),
		QStringLiteral("杂种"),
		QStringLiteral("卧槽"),
		QStringLiteral("我操"),

		// —— 歧视性 / 侮辱性称谓 ——
		QStringLiteral("东亚病夫"),
		QStringLiteral("支那"),
		QStringLiteral("小日本"),
		QStringLiteral("日本鬼子"),
		QStringLiteral("高丽棒子"),
		QStringLiteral("阿三"),
		QStringLiteral("黑鬼"),
		QStringLiteral("尼哥"),
		QStringLiteral("娘炮"),

		// —— 历史伤痛类称谓：不作为名称/备注等展示字段出现 ——
		QStringLiteral("慰安妇")
	};
	return dict;
}

}   // namespace sensitive_words_detail

inline std::vector<QString>& SensitiveWords::words()
{
	// 函数内静态：首次调用才构造，且全程序共享同一份
	static std::vector<QString> dict = sensitive_words_detail::builtin();
	return dict;
}

inline QString SensitiveWords::normalize(const QString& text)
{
	QString out;
	out.reserve(text.size());
	for (QChar ch : text) {
		// 空白（含全角空格）和常见分隔符都丢掉，防止简单插入符号绕过
		if (ch.isSpace() || ch == QChar(u'-') || ch == QChar(u'_') || ch == QChar(u'.')
			|| ch == QChar(u'·') || ch == QChar(u'/') || ch == QChar(u'\\')) {
			continue;
		}
		out.append(ch.toLower());
	}
	return out;
}

inline QString SensitiveWords::firstMatch(const QString& text)
{
	if (text.isEmpty()) {
		return QString();
	}
	const QString hay = normalize(text);
	if (hay.isEmpty()) {
		return QString();
	}
	for (const QString& word : words()) {
		const QString needle = normalize(word);
		if (!needle.isEmpty() && hay.contains(needle)) {
			return word;   // 返回原词，调用方可以直接拿去提示
		}
	}
	return QString();
}

inline QStringList SensitiveWords::matches(const QString& text)
{
	QStringList result;
	if (text.isEmpty()) {
		return result;
	}
	const QString hay = normalize(text);
	for (const QString& word : words()) {
		const QString needle = normalize(word);
		if (!needle.isEmpty() && hay.contains(needle) && !result.contains(word)) {
			result.append(word);
		}
	}
	return result;
}

inline QString SensitiveWords::mask(const QString& text, QChar maskChar)
{
	QString out = text;
	for (const QString& word : words()) {
		if (!word.isEmpty()) {
			out.replace(word, QString(word.size(), maskChar), Qt::CaseInsensitive);
		}
	}
	return out;
}

inline void SensitiveWords::add(const QString& word)
{
	const QString trimmed = word.trimmed();
	if (trimmed.isEmpty()) {
		return;
	}
	auto& dict = words();
	if (std::find(dict.begin(), dict.end(), trimmed) == dict.end()) {
		dict.push_back(trimmed);
	}
}

inline bool SensitiveWords::remove(const QString& word)
{
	auto& dict = words();
	const auto it = std::find(dict.begin(), dict.end(), word);
	if (it == dict.end()) {
		return false;
	}
	dict.erase(it);
	return true;
}

inline void SensitiveWords::reset()
{
	words() = sensitive_words_detail::builtin();
}

inline int SensitiveWords::size()
{
	return static_cast<int>(words().size());
}

inline QStringList SensitiveWords::all()
{
	QStringList result;
	for (const QString& word : words()) {
		result.append(word);
	}
	return result;
}
