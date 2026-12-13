#include "Common/Base/SensitiveWords.hpp"
#include "Common/Constants/UserConstant.hpp"
#include "Common/Redis/CacheCodec.hpp"
#include "Common/Redis/RedisCache.h"
#include "Common/Utils/StringUtils.h"
#include "ContextHolder.h"
#include "MenuService.h"
#include <QJsonDocument>
#include <QSet>
#include <functional>

namespace {

QList<std::shared_ptr<Menu>> cachedMenus(const QString& key,
	std::function<QList<std::shared_ptr<Menu>>()> load)
{
	QJsonDocument doc;
	if (RedisCache::instance()->getJson(key, doc) && doc.isArray()) {
		return CacheCodec::menusFromJson(doc.array());
	}
	auto menus = load();
	RedisCache::instance()->setJson(key, QJsonDocument(CacheCodec::menusToJson(menus)));
	return menus;
}

QList<std::shared_ptr<RouterVo>> cachedRouters(const QString& key,
	std::function<QList<std::shared_ptr<RouterVo>>()> load)
{
	QJsonDocument doc;
	if (RedisCache::instance()->getJson(key, doc) && doc.isArray()) {
		return CacheCodec::routersFromJson(doc.array());
	}
	auto routers = load();
	RedisCache::instance()->setJson(key, QJsonDocument(CacheCodec::routersToJson(routers)));
	return routers;
}

}   // namespace

QList<std::shared_ptr<Menu>> MenuService::GetMenuList()
{
	return cachedMenus(CacheCodec::keyMenuList(), [] { return MenuDao::instance()->GetMenuList(); });
}

QList<std::shared_ptr<Menu>> MenuService::GetMenuListByUserId(const std::shared_ptr<Menu>& menu, const QString& userId)
{
	return MenuDao::instance()->GetMenuListByUserId(menu, userId);
}

QList<std::shared_ptr<Menu>> MenuService::GetAssignableMenuList(const QString& roleKey)
{
	return MenuDao::instance()->GetAssignableMenuList(roleKey);
}

QList<std::shared_ptr<Menu>> MenuService::GetAllMenus()
{
	return cachedMenus(CacheCodec::keyMenuAll(), [] { return MenuDao::instance()->GetMenuTree(); });
}

QList<std::shared_ptr<Menu>> MenuService::GetMenuTree()
{
	return cachedMenus(CacheCodec::keyMenuTree(), [this] {
		auto menus = MenuDao::instance()->GetMenuList();
		return setChild(menus, 0);
	});
}

QList<std::shared_ptr<Menu>> MenuService::GetMenuTree(const std::shared_ptr<Menu>& menu)
{
	auto menus = MenuDao::instance()->GetMenuTree(menu);
	return setChild(menus, 0);
}

QList<std::shared_ptr<Menu>> MenuService::SearchMenu(const QString& name, int is_frame)
{
	auto menus = MenuDao::instance()->SearchMenu(name, is_frame);
	if (menus.isEmpty()) return {};

	//命中结果可能分散在多个父节点下（如筛"外链"时同时命中"管理"和"社区"的子菜单），
	//把它们的祖先也补进结果集，再从根拼树，避免子树整段丢失
	QHash<quint32, std::shared_ptr<Menu>> allMenu;
	for (auto& menu : MenuDao::instance()->GetMenuList()) {
		allMenu.insert(menu->function_id, menu);
	}

	QSet<quint32> hitIds;
	for (auto& menu : menus) {
		hitIds.insert(menu->function_id);
	}

	auto expanded = menus;
	for (auto& menu : menus) {
		auto parent = allMenu.value(menu->parent_id);
		while (parent && !hitIds.contains(parent->function_id)) {
			hitIds.insert(parent->function_id);
			expanded.append(parent);
			parent = allMenu.value(parent->parent_id);
		}
	}

	return setChild(expanded, 0);
}

std::shared_ptr<Menu> MenuService::NameSearch(const QString& name)
{
    if (name.isEmpty()) {
        // 保持与现有行为一致：不要抛异常，返回空指针
        return nullptr;
    }

    // 优先使用 DAO 提供的单条查找接口（精确匹配）
    auto menu = MenuDao::instance()->NameSearch(name);
    if (menu) return menu;

    // 退而求其次：模糊/多条查找，取第一个结果前务必检查非空
    auto list = MenuDao::instance()->SearchMenu(name);
    if (list.isEmpty()) return nullptr;
    return list.front();
}

bool MenuService::insertMenu(const std::shared_ptr<Menu>& menu)
{
	// 菜单写操作专属超管：UI 闸门只负责体验，业务层再兜一道防绕过
	if (!ContextHolder::isSuperAdmin()) {
		return false;
	}
	if (!menu) {
        throw std::runtime_error("menu is null");
	}
	else if (NameSearch(menu->function_name)) {
		throw std::runtime_error("菜单名称已存在");
	}
	// 敏感词兜底（界面已弹过警告框，这里防绕过）：菜单名/路由/组件都会展示在导航与页面上
	if (const QString hit = SensitiveWords::firstMatch(menu->function_name); !hit.isEmpty()) {
		throw std::runtime_error(QStringLiteral("菜单名称包含敏感词：%1").arg(hit).toStdString());
	}
	if (const QString hit = SensitiveWords::firstMatch(menu->path); !hit.isEmpty()) {
		throw std::runtime_error(QStringLiteral("路由地址包含敏感词：%1").arg(hit).toStdString());
	}
	if (const QString hit = SensitiveWords::firstMatch(menu->component); !hit.isEmpty()) {
		throw std::runtime_error(QStringLiteral("组件路径包含敏感词：%1").arg(hit).toStdString());
	}

	// 按等级确定ID段位：一级1~50，二级51~250，三级251+
	quint32 lo, hi;
	if (menu->parent_id == 0) {
		lo = UserConstant::ID_RANGE_LEVEL1_MIN;
		hi = UserConstant::ID_RANGE_LEVEL1_MAX;
	}
	else {
		auto parent = MenuDao::instance()->GetMenuById(menu->parent_id);
		if (!parent)
			throw std::runtime_error("父菜单不存在");
		if (parent->parent_id == 0) {
			lo = UserConstant::ID_RANGE_LEVEL2_MIN;
			hi = UserConstant::ID_RANGE_LEVEL2_MAX;
		}
		else {
			lo = UserConstant::ID_RANGE_LEVEL3_MIN;
			hi = UserConstant::ID_RANGE_LEVEL3_MAX;
		}
	}
	// 算 ID + 插入放进同一事务，避免并发重号；role_menu 不涉及（新菜单还没被授权）
	const bool ok = MenuDao::instance()->insertMenuWithId(menu, lo, hi);
	if (ok) RedisCache::instance()->invalidateMenus();
	return ok;
}

bool MenuService::DeleteMenu(const std::shared_ptr<Menu>& menu)
{
	if (!ContextHolder::isSuperAdmin()) {
		return false;
	}
	if (!menu) {
		return false;
	}
	// 严格限制：只允许删叶子节点。内存里的 children 只作快速判断，
	// 最终以数据库为准——页面上的树是过滤后的浅拷贝，children 可能是空的。
	if (menu->children.size() > 0 || MenuDao::instance()->hasChildren(menu->function_id)) {
		return false;
	}
	// 删菜单同事务清 role_menu，防止 ID 回收复用后旧角色意外获得新菜单权限
	const bool ok = MenuDao::instance()->deleteMenuWithPairs(menu);
	if (ok) RedisCache::instance()->invalidateMenus();
	return ok;
}

bool MenuService::DeleteMenus(const QList<quint32>& ids, QString* message)
{
	auto setMessage = [message](const QString& text) {
		if (message) {
			*message = text;
		}
	};
	if (!ContextHolder::isSuperAdmin()) {
		setMessage(QStringLiteral("没有权限执行该操作"));
		return false;
	}
	if (ids.isEmpty()) {
		setMessage(QStringLiteral("请先勾选要删除的菜单"));
		return false;
	}

	auto* dao = MenuDao::instance();
	// 先整批校验，只要有一个节点带子菜单就整批拒绝（超管也不例外）。
	// 拒绝而不是跳过：否则用户以为全删了，实际只删了一部分。
	for (const quint32 id : ids) {
		if (dao->hasChildren(id)) {
			const auto menu = dao->GetMenuById(id);
			setMessage(QStringLiteral("「%1」下还有子菜单，请先删除它下面所有子菜单")
				.arg(menu ? menu->function_name : QString::number(id)));
			return false;
		}
	}

	int deleted = 0;
	for (const quint32 id : ids) {
		auto menu = std::make_shared<Menu>();
		menu->function_id = id;
		if (dao->deleteMenuWithPairs(menu)) {
			++deleted;
		}
	}
	if (deleted > 0) {
		RedisCache::instance()->invalidateMenus();
	}
	setMessage(deleted == ids.size()
		? QStringLiteral("成功删除 %1 个菜单").arg(deleted)
		: QStringLiteral("部分删除失败，成功删除 %1/%2 个菜单").arg(deleted).arg(ids.size()));
	return deleted == ids.size();
}

//判断 target 是否在 subtree 内（含 subtree 自己）
static bool containsMenu(const QList<std::shared_ptr<Menu>>& subtree, quint32 target_id)
{
	for (const auto& m : subtree) {
		if (m->function_id == target_id || containsMenu(m->children, target_id))
			return true;
	}
	return false;
}

bool MenuService::updateMenu(const std::shared_ptr<Menu>& menu)
{
	if (!ContextHolder::isSuperAdmin()) {
		return false;
	}
	if (!menu) {
		throw std::runtime_error("menu is null");
	}
	if (menu->function_name.isEmpty() || menu->path.isEmpty()) {
		throw std::runtime_error("菜单名称和路由地址不能为空");
	}
	if (const QString hit = SensitiveWords::firstMatch(menu->function_name); !hit.isEmpty()) {
		throw std::runtime_error(QStringLiteral("菜单名称包含敏感词：%1").arg(hit).toStdString());
	}
	if (const QString hit = SensitiveWords::firstMatch(menu->path); !hit.isEmpty()) {
		throw std::runtime_error(QStringLiteral("路由地址包含敏感词：%1").arg(hit).toStdString());
	}
	if (const QString hit = SensitiveWords::firstMatch(menu->component); !hit.isEmpty()) {
		throw std::runtime_error(QStringLiteral("组件路径包含敏感词：%1").arg(hit).toStdString());
	}
	//改了父节点时，新父节点不能是自己或自己的后代，否则整棵子树成环
	if (menu->parent_id != 0) {
		auto newParent = MenuDao::instance()->GetMenuById(menu->parent_id);
		if (!newParent) {
			throw std::runtime_error("上级菜单不存在");
		}
		if (containsMenu(menu->children, menu->parent_id)) {
			throw std::runtime_error("上级菜单不能选择自己或自己的子菜单");
		}
	}
	//同名检查：别的菜单不能占用这个名字（排除自己）
	if (auto same = NameSearch(menu->function_name); same && same->function_id != menu->function_id) {
		throw std::runtime_error("菜单名称已存在");
	}
	const bool ok = MenuDao::instance()->updateMenu(menu);
	if (ok) RedisCache::instance()->invalidateMenus();
	return ok;
}

QList<std::shared_ptr<RouterVo>> MenuService::GetRoutersByUserId(const QString& userId)
{
	const qint32 numericId = userId.toInt();
	return cachedRouters(CacheCodec::keyRouters(numericId), [this, userId] {
		auto menus = MenuDao::instance()->GetMenuListByUserId(nullptr, userId);
		return BuildMenus(setChild(menus, 0));
	});
}

QList<std::shared_ptr<RouterVo>> MenuService::GetRouters()
{
	// 已登录就按当前用户角色过滤菜单，没登录（如登录页/自测）保持原来的全量行为
	if (ContextHolder::isLoggedIn()) {
		return GetRoutersByUserId(QString::number(ContextHolder::selfId()));
	}
	auto menus = MenuDao::instance()->GetMenuTree();
	return BuildMenus(setChild(menus, 0));
}

QList<std::shared_ptr<RouterVo>> MenuService::BuildMenus(const QList<std::shared_ptr<Menu>>& menus)
{
	//qDebug() << InnerLinkReplaceEach("https://box.iduoyu.net/music/?msclkid=1528703c84041b8889a31a0dc4588d80");
	//替换后
	//"box/iduoyu/net/music/?msclkid=1528703c84041b8889a31a0dc4588d80"
	QList<std::shared_ptr<RouterVo>> routers;
	for (auto& menu : menus) {
		auto router = std::make_shared<RouterVo>();
		router->hidden = (menu->is_visible!=1);
		router->name= getRouteName(menu);
		router->path = getRoutePath(menu);
        router->component = getComponent(menu);
		router->meta = std::make_shared<MetaVo>(menu->function_name, menu->path);
		if (menu->children.size() > 0 &&menu->menu_type==UserConstant::TYPE_DIR) {
			router->rdeirct = UserConstant::NO_REDIRECT;
			router->children= BuildMenus(menu->children);
		}
		else if (is_MenuFrame(menu)) {
			std::shared_ptr<RouterVo> child=std::make_shared<RouterVo>();
			child->path = menu->path;
			child->component = menu->component;
			child->name = StringUtils::Capitalize_FirstLetter(menu->path);
            child->meta = std::make_shared<MetaVo>(menu->function_name, menu->path);
            router->children.append(child);
		}
		else if (!is_Externallink(menu)&&menu->parent_id==0) {
			router->meta= std::make_shared<MetaVo>(menu->function_name, menu->path);
			router->path = "/";
			std::shared_ptr<RouterVo> child=std::make_shared<RouterVo>();
			child->path = InnerLinkReplaceEach(menu->path);
			child->component = UserConstant::INNER_LINK;
			child->name = StringUtils::Capitalize_FirstLetter(menu->path);
			child->meta = std::make_shared<MetaVo>(menu->function_name, menu->path);
			router->children.append(child);
		}
        routers.append(router);
	}
	return routers;
}

QString MenuService::InnerLinkReplaceEach(const QString& path)
{
	static const char*before[] = {"http://","https://",".","/"};   //NOSONAR 只是剥协议前缀，不发请求
    static const char*after[] = {"","","/","/"};
	auto str = path;
	for (int i = 0; i < sizeof(before) / sizeof(before[0]); i++) {
        str = str.replace(before[i], after[i]);
	}
	return str;
}


QList<std::shared_ptr<Menu>> MenuService::setChild(const QList<std::shared_ptr<Menu>>& menus, qint32 id)
{
	QList<std::shared_ptr<Menu>> menuList;
	for (auto& menu : menus) {
		if (menu->parent_id == id) {
			recursionFn(menus, menu);
			menuList.append(menu);
		}
	}
	return menuList;
}

QList<std::shared_ptr<Menu>> MenuService::getChild(const QList<std::shared_ptr<Menu>>& menus,const std::shared_ptr<Menu>& parent)
{
	QList<std::shared_ptr<Menu>> menuList;
	if (!parent) return menuList;
	for (auto& menu : menus) {
		if (menu->parent_id == parent->function_id) {
			menuList.append(menu);
		}
	}
	return menuList;
}

void MenuService::recursionFn(const QList<std::shared_ptr<Menu>>& menus, const std::shared_ptr<Menu>& parent)
{
	if (!parent) return;
	auto children = getChild(menus, parent);
		for (auto& menu : children) {
			if (is_Child(menus, menu)) {
				recursionFn(menus, menu);
			}
		}
	parent->children = children;
}


bool MenuService::is_Perm(const std::shared_ptr<Menu>& parent)
{
	if(!parent) return false;
	if (parent->parent_id == 0)
		return false;

	return true;
}

bool MenuService::is_Child(const QList<std::shared_ptr<Menu>>& menus, const std::shared_ptr<Menu>& parent)
{
	if (!parent) return false;
	for (auto& menu : menus) {
		if (menu->parent_id == parent->function_id) {
			return true;
		}
	}
	return false;
}

bool MenuService::is_ParentView(const std::shared_ptr<Menu>& menu)
{
	return (menu->parent_id != 0&&menu->menu_type==UserConstant::TYPE_DIR);
}

bool MenuService::is_Externallink(const std::shared_ptr<Menu>& menu)
{
	if (!menu) return false;
	return (menu->is_frame && StringUtils::is_HttpUrl(menu->path));
}

bool MenuService::is_MenuFrame(const std::shared_ptr<Menu>& menu)
{
	if (!menu) return false;
	return (!menu->is_frame&& menu->parent_id == 0 && menu->menu_type == UserConstant::TYPE_MENU);
}

bool MenuService::is_MenuDir(const std::shared_ptr<Menu>& menu)
{
	return (!menu->is_frame && menu->parent_id == 0 && menu->menu_type == UserConstant::TYPE_DIR);
}

QString MenuService::getRouteName(const std::shared_ptr<Menu>& menu)
{
	if (!menu) return QString();
	auto routeName = StringUtils::Capitalize_FirstLetter(menu->path);
	if (is_MenuDir(menu)) {
		routeName.clear();
	}
	return routeName;
}

QString MenuService::getRoutePath(const std::shared_ptr<Menu>& menu)
{
	if (!menu) return QString("/");
	auto routePath = menu->path;
	if (is_Externallink(menu)&&menu->parent_id!=0) {
		routePath = InnerLinkReplaceEach(routePath);
	}
	else if (is_MenuDir(menu)) {
		routePath = "/"+menu->path;
	}
	else
		routePath = "/";
	return routePath;
}

QString MenuService::getComponent(const std::shared_ptr<Menu>& menu)
{
	if(!menu||menu->component.isEmpty())return UserConstant::LAYOUT;
	auto component = menu->component;
    if (menu->parent_id!=0&&!is_Externallink(menu)) {
        component = UserConstant::INNER_LINK;
	}
	else if (is_ParentView(menu)) {
		component = UserConstant::PARENT_VIEW;
	}
	return component;
}
