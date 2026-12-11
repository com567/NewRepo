#include "StringUtils.h"
#include <QRegularExpression>
bool StringUtils::is_HttpUrl(const QString& url)
{
	// 这里只是识别 URL 协议前缀，不发起任何请求，Sonar 的 S5332 属误报
	return (url.startsWith("http://") || url.startsWith("https://"));   //NOSONAR
}

QString StringUtils::Capitalize_FirstLetter(const QString& str)
{
	if (str.isEmpty())return QString();
	auto s = str;
	s.front() = s.front().toUpper();
	return s;
}

bool StringUtils::is_Password(const QString& str)
{
	
	if (str.size()>8 && str.contains(QRegularExpression("[0-9]")) && str.contains(QRegularExpression("[a-z]")) && str.contains(QRegularExpression("[A-Z]")))
		return true;
    else
        return false;

}
