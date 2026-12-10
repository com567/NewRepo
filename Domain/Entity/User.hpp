#pragma once
#include "Common/Config/Config.h"
#include <QPixmap>
#include <QPixmapCache>
#include <QString>


struct User{
    qint32  id;
    QString userName;
    QString nickName;
    QString password;
    qint8 gender{0};
    QString dateBirth;
    QString avatar;
    QString creationTime;
    QString creator;
    QString onlineTime;
    QString remark;
    QString phoneNumber;
    qint8 user_state;
    qint8 is_unsubscribe;
    // 头像走全局缓存：列表逐行/滚动时不再重复读盘，也不把 QPixmap 塞进实体
    // （实体会在工作线程里构造，QPixmap 只应活在 GUI 线程）。
    QPixmap avatarPixmap() const
    {
        const QString key = avatar.isEmpty()
            ? QStringLiteral("avatar:default")
            : QStringLiteral("avatar:") + avatar;
        QPixmap pm;
        if (QPixmapCache::find(key, &pm)) {
            return pm;
        }
        pm.load(avatar.isEmpty()
            ? QStringLiteral(":/image/defaultAvatar.png")
            : Config::instance()->profilePath() + QLatin1Char('/') + avatar);
        if (!pm.isNull()) {
            QPixmapCache::insert(key, pm);
        }
        return pm;
    }
};