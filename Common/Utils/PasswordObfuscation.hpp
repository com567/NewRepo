#pragma once

#include <QByteArray>
#include <QCryptographicHash>
#include <QString>

// 记住密码的轻量混淆：只让 ini 里不再是明文，避免一眼可读。
// 固定 key 意味着这不是抗攻击的加密；真要安全应交给系统凭据管理器。
namespace PasswordObfuscation {

inline const QByteArray kKey = QByteArrayLiteral("hdysm-remember-me-2026");

inline QByteArray xorWithKey(const QByteArray& data)
{
	QByteArray stream;
	while (stream.size() < data.size()) {
		stream.append(QCryptographicHash::hash(kKey + stream, QCryptographicHash::Md5));
	}
	QByteArray out = data;
	for (int i = 0; i < out.size(); ++i) {
		out[i] = static_cast<char>(out[i] ^ stream[i]);
	}
	return out;
}

inline QString encode(const QString& password)
{
	return QStringLiteral("enc:")
		+ QString::fromLatin1(xorWithKey(password.toUtf8()).toBase64());
}

// 带 enc: 前缀才解密，旧配置里的明文直接原样返回
inline QString decode(const QString& stored)
{
	if (stored.startsWith(QLatin1String("enc:"))) {
		return QString::fromUtf8(
			xorWithKey(QByteArray::fromBase64(stored.mid(4).toLatin1())));
	}
	return stored;
}

}   // namespace PasswordObfuscation
