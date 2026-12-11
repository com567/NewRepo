#pragma once
#include "Domain/Vo/RouterVo.hpp"
#include "Dao/MenuDao.h"
class MenuService :public Singleton<MenuService>
{
	friend class Singleton<MenuService>;
public:
	QList<std::shared_ptr<Menu>> GetMenuList();
	QList<std::shared_ptr<Menu>> GetMenuListByUserId(const std::shared_ptr<Menu>& menu, const QString& userId);
	//按 role_key 取可分配给该角色的菜单（admin 全部，其它仅 common）
	QList<std::shared_ptr<Menu>> GetAssignableMenuList(const QString& roleKey);
	//全部启用菜单（平铺，含 admin 菜单），供角色弹窗展示完整菜单树
	QList<std::shared_ptr<Menu>> GetAllMenus();

	QList<std::shared_ptr<Menu>> GetMenuTree();
	QList<std::shared_ptr<Menu>> GetMenuTree(const std::shared_ptr<Menu>& menu);

	//组合查询：name 为空则不按名称过滤；is_frame 传 -1 表示不过滤，0=内链，1=外链
	QList<std::shared_ptr<Menu>> SearchMenu(const QString& name, int is_frame = -1);

	std::shared_ptr<Menu> NameSearch(const QString& name);
	bool insertMenu(const std::shared_ptr<Menu>& menu);
	bool updateMenu(const std::shared_ptr<Menu>& menu);
	bool DeleteMenu(const std::shared_ptr<Menu>& menu);
	/*
	 * 批量删除菜单：只允许叶子节点，任一选中项带子菜单就整批拒绝（超管也不例外）。
	 * message 带回给用户看的结果文案，失败时说明是哪个菜单挡住了。
	 */
	bool DeleteMenus(const QList<quint32>& ids, QString* message = nullptr);

	QList<std::shared_ptr<RouterVo>> GetRouters();
	//按指定用户（数字 id 或账号）生成可访问的路由；未登录时用 GetRouters()
	QList<std::shared_ptr<RouterVo>> GetRoutersByUserId(const QString& userId);
private:
	//根据menus生成前端路由
	QList<std::shared_ptr<RouterVo>> BuildMenus(const QList<std::shared_ptr<Menu>>& menus);
	//替换为前端路由格式
	QString InnerLinkReplaceEach(const QString& path);

	QList<std::shared_ptr<Menu>>setChild(const QList<std::shared_ptr<Menu>>& menus,qint32 id);
	QList<std::shared_ptr<Menu>>getChild(const QList<std::shared_ptr<Menu>>& menus,const std::shared_ptr<Menu>& parent);
	void recursionFn(const QList<std::shared_ptr<Menu>>& menus, const std::shared_ptr<Menu>& parent);
	/*std::shared_ptr<Menu> getParent(const std::shared_ptr<Menu>& menu);*/
	bool is_Perm( const std::shared_ptr<Menu>& parent);
	bool is_Child(const QList<std::shared_ptr<Menu>>& menus, const std::shared_ptr<Menu>& parent);
	bool is_ParentView(const std::shared_ptr<Menu>& menu);
	//判断是否为外部链接
	bool is_Externallink(const std::shared_ptr<Menu>& menu);
	//判断是否是菜单内链接
	bool is_MenuFrame(const std::shared_ptr<Menu>& menu);
	//非外链且是一级菜单
	bool is_MenuDir(const std::shared_ptr<Menu>& menu);
	//获取路由名称
	QString getRouteName(const std::shared_ptr<Menu>& menu);
	//获取路由路径
	QString getRoutePath(const std::shared_ptr<Menu>& menu);
	//获取组件
	QString getComponent(const std::shared_ptr<Menu>& menu);
};

