# HdyStudentManager 项目约定（精简版）

## 代码风格
- include 顺序：自定义 `"xxx.h"`（含 `ui_xxx.h`）在库头 `<...>` 之前。
- `User`/`Menu`/`RouterVo`/`MetaVo`/`Role` 都是 `struct`；前置声明写 `class` 会因 MSVC 装饰名不同导致 LNK2019。

## UI 准则
- `.ui` 顶层 widget 下垫一层 plain QWidget（`bg`/`Function_zone`）承载白底圆角样式；顶层 QWidget 子类样式表背景默认不生效。cpp 里 `setAttribute(Qt::WA_StyledBackground)`；必填项富文本红 `*` `rgb(255,0,0)`。
- **禁止 `QSignalBlocker blocker(model)` 包住 `removeRows + appendRow`**：`QTreeView/QTableView` 靠 `rowsInserted` 建行缓存，阻塞后数据进了 model 但视图空白，切页/隐藏再显示才出现（表现为"打开管理页看不到成员，刷新几次才有"）。三个管理页已全部移除；批量更新要用 `beginResetModel/endResetModel`，且 `QStandardItemModel::clear()` 会清表头需重设。
- 列表空/加载/失败状态统一用 `Common/Widgets/ListStateOverlay`（parent = view，eventFilter 跟 resize），别各页自己造覆盖层。分页器 `PagingDevice` 有跳页框 + 每页条数（10/20/50），`pageSizeChanged` 需调用方重新分页；后台 job 里 pageSize 必须按值捕获。
- 记住密码走 `PasswordObfuscation::encode/decode`（`enc:` 前缀 + XOR/Base64，兼容旧明文）；**这不是真加密**，别当安全存储用。
- 操作列按钮委托 `ButtonDelegate`：一个单元格就是一个盒子，加 1/2/3…个按钮都行，列宽按按钮数均分（90px÷3=30px，`sizeHint = N × 30`），图标在格子里居中、四周留 2.5px（图标 25px），按钮文字只作 tooltip。图标必须传 `QIcon`（`QPixmap` 是固定尺寸位图，放大就糊）；按钮高度按单元格实际高度算，**不能用表头高度**（会让按钮挤在顶部、下半截点不中）；操作列用 `ResizeToContents`，且必须在 `header()->restoreState()` **之后**设置，否则旧列宽配置会把按钮裁掉。删除按钮走 `addDangerData`（悬停 `rgb(255,0,0)` + 淡红底），其它 `addDefaultData`（悬停深蓝 + 淡蓝底）。
- `Coating::popup()` 弹窗 Hide 时摘 parent → 页面析构手动 `delete m_xxxDlg.data()`；不要 `WA_DeleteOnClose`。用 popup 的页面 `showEvent()` 必须 `setViewPort(this)`。复用 MsgBox 每次 popup 前 `disconnect(box, nullptr, this, nullptr)`。
- **资源三方对齐**：`Resource.qrc` == 源码 `:/Resources/...` 引用 == `Resources/` 磁盘文件，三者一一对应；不留未打包孤儿图，也不留没人用的打包图。删资源先全仓查引用（`out/_rescheck/check_resources.py` 复查），新增资源必须进 qrc。默认头像走 `:/Resources/man.jpg`（旧的 `:/image/defaultAvatar.png` 是坏引用，已修）。
- **管理页搜索按钮**：统一 `QPushButton` 纯文字，QSS 逐字一致（`rgb(85,170,255)` 底 / 白字 / `padding:5px 16px` / 悬停 `rgb(0,85,255)`），不带图标。别写 `border:none`——会抹掉默认内边距让文字贴边。`IconButton` 组件保留但已无页面使用。

## 构建（易踩坑）
- 手工设 MSVC `INCLUDE`/`LIB`/`PATH` 后跑 Ninja：`D:\Program Files\Microsoft Visual Studio\2022\Enterprise\Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja\ninja.exe -C D:\_Q2026\HdyStudentManager\out\build\debug HdyStudentManager`。SDK 在 `D:\Windows Kits\10`（不是 C 盘）。Qt 6.11.1 msvc2022_64，cmake `D:\CMake\bin`。
- 中文 `cl.exe` `/showIncludes` 是 GBK → Ninja 漏采依赖 → 改 `.h` 不重编 → 两个 TU `sizeof` 不一致 → 堆越界。已用 `file(GLOB_RECURSE)` 收全部 `.h/.hpp`（排除 out/、.workbuddy/）+ `OBJECT_DEPENDS` 兜住。**新增 `.h` 后必须重新 configure**。
- **改 `.ui` 同理会漏依赖**：uic 重新生成 `ui_*.h` 后 ninja 可能回 `no work to do`，obj 还是旧 QSS。判断方法：`ls -l --time-style=+%H:%M:%S HdyStudentManager_autogen/include/ui_XxxPage.h` 与对应 `*.obj` 时间对比，obj 更旧就是没重编。修法：删掉那几个 `CMakeFiles/HdyStudentManager.dir/.../*.obj` 再 build（`find -exec`/`xargs` 在 Git Bash 会报 "environment is too large"，要进目录逐个 `rm -f`）。
- 日志过滤 `error|FAILED|\[\d+/\d+\]|ninja:`。cmd 脚本必须纯 ASCII（GBK 读）。别往窗口类 `.h` 加私有成员（改所有 TU 类布局）。

## 对象所有权
- `HomePage` 不在 `.ui` 提升，登录收到 `sig_login_finished` 后 `make_unique<HomePage>` 加进容器，每次登录重建。`HomePage.cpp` 必须显式 `#include "HomePage.h"`。构造会抢 `NotifyTipManager` 视口，MainWindow 建完/析构后要 `setViewPort(this)`。
- `Coating::setViewPort()` 用 `setParent(view)`，已 connect `view->destroyed` 提前 `setParent(nullptr)` 防野指针。
- Qt 对象树托管的控件 → 只能用 `QPointer`，绝不能 `unique_ptr/shared_ptr`。无 parent 的顶层窗口 → `unique_ptr<QWidget>`。**绝不 `WA_DeleteOnClose` + `unique_ptr` 并用**。
- `HomePage::showPersonalPage<T>(onCreated={})` 模板定义在 `.h` 末尾；同类复用、异类重建。新增板块 = 菜单里一行调用，不加成员变量。

## 权限体系
- 身份判断全收口 `ContextHolder` 静态 API：`superAdminRole()`/`teacherRole()`/`superAdminRoleKey()`/`normalRoleKey()`/`teacherRoleKey()`/各自的 `isXxx`、`isLoggedIn()`/`isSuperAdmin()`/`isSelf(id)`/`selfId()`、`permissionHelpText()`、`requireSuperAdmin(action)`、`confirmSuperAdminWrite(action,context,onConfirm)`、`confirmSuperAdminWriteAsync(action,context,onAccepted,job,done)`。新增角色 key 必须加到 ContextHolder。
- 导航菜单按角色过滤：`MenuDao::GetMenuListByUserId(menu,userId,con)` 中 admin/teacher 全量；common 按 `Function_menu.perms` 放行所有非 admin 菜单（不查 role_menu 白名单）；perms=admin 的菜单及子树仅 admin/teacher 可见。teacher 只读，写操作仍由 `isSuperAdmin()` 拦。`GetAssignableMenuList(roleKey)` 同口径。
- 只读策略：普通用户/教职员工在管理界面只能看，写操作 UI 闸门 + Service `isSuperAdmin()` 兜底 + `Ok_clicked` 再兜。例外：`register_user`/`modify_password`/`modify_xxx` 个人资料不加闸门。
- 权限下拉：`PermissionCombo.hpp` 负责 fill/select/currentKey（data 是写库值）；角色 keyBox 三档 common/admin/teacher，菜单 powerBox 两档。旁挂 help.svg，toolTip 取 `ContextHolder::permissionHelpText()`。两处 `.ui` 都要 include `Resource.qrc`。

## 全量异步数据库访问
- **铁律：凡是能在内存直接查找的，绝不查数据库。** 搜索 / 过滤 / 查重 / 下拉选项一律基于内存数据（页面 `m_allMenus`、`m_pageCache`，弹窗 `m_initialChecked` + `QSortFilterProxyModel`）；只有首次加载和增删改后刷新才查库。新增搜索功能先看内存有没有全量数据，有就纯内存过滤（QSortFilterProxyModel 或集合差），不要发 query。
- `Common/Utils/AsyncDbTask.hpp` header-only 是**所有 DB 读写的唯一入口**：`AsyncDb::run(context, job, done)`（写，job 返回 `AsyncWriteResult{ok,message}`）、`AsyncDb::query<T>(context, job, done)`（读，done 收 `AsyncQueryResult<T>{ok,value,message}`）、`AsyncDb::Serial`（`next()`/`isCurrent(token)` 请求代次）。job 在 `QThreadPool`，异常转失败；done 用 `Qt::QueuedConnection` 回 context 线程，context 析构自动丢弃回调。**Serial 类必须定义在 `namespace AsyncDb` 内**。
- 读覆盖：登录/找回密码查用户、用户/角色分页 count+page、菜单全量树+筛选、角色弹窗菜单树+角色数、首页路由；写覆盖管理端增删改 + 注册/找回密码 + 个人资料 5 项 + 用户/菜单删除。UI 线程只在 done 里 appendRow / setRouterVo / 改 UI 和 `getSelf()` 内存。
- 分页查询新增 `requestPage(page, token)`：分页器触发 `loadPage` 时 `next()` 开新代次；搜索/翻页/下拉切换丢弃过期结果。查询条件、排序、roleKey 全部按值捕获进 job，后台 lambda 禁止读 `this`。
- `getConnection()` 按线程隔离（连接名带 `QThread::currentThreadId()`）；QSqlDatabase 只能创建线程用。job 里只碰 Service/Dao，禁止碰 QWidget/QStandardItemModel/QPixmap。
- popup 前 disconnect 清旧回调；context 传调用方 this。查重只读内存：角色页 `m_pageCache`、菜单页 `m_allMenus`，修改态排除自己；Service DB 唯一性校验保留兜底。

## 数据层
- 删除 = 伪删除（`UPDATE ... SET user_state=0`，整行保留）：`UserDao::delete_user_by_id()`、`RoleDao::delete_role_by_id()`。
- 注销 `UserDao::unsubscribe_user(id,password,con)` 参数化 UPDATE + `numRowsAffected()`；`UserService::unsubscribe_self()` 强制取 selfId。密码明文存库。
- Dao 方法都接受显式 `const QSqlDatabase& con`；测 DAO 传 `QSQLITE :memory:` 不会连远程 MySQL。
- **部门模块**：`Dept` 实体 + `DeptDao`/`DeptService` + `DeptMgrPage`/`DeptAddDlg`。三级 ID 固定 `1 / [2,50] / [51,max]`，四级不入库；`ancestors` 由 Service 维护，修改态锁死上级下拉避免级联重写。删除 = 伪删除，但**只允许叶子**：`deleteDept`/`deleteDepts` 先整批校验，有下级就整批拒绝（超管也不行），不再级联删子树。伪删除行仍占主键 → ID 不复用。Service 方法也收显式 `con`，内存库测试见 `out/_depttest`、`out/_treetest`。路由 `/system/management/dept`（菜单 58），`PostMgrPage` 仍占位。
- **树形删除铁律**：菜单树 / 部门树的删除只允许叶子，超管也不例外。校验两层：页面用**未过滤的全量树**（`m_allMenus`/`m_allDepts`）先拦并给人话提示，Service 再查库兜底（`MenuDao::hasChildren()` / `DeptService` 的 flat 子节点计数）——页面节点是过滤后的浅拷贝，`children` 可能被裁空，只看内存会把父节点当叶子。
- **树形批量删除**：`MenuMgrPage`/`DeptMgrPage` 与用户页同款「批量删除 → 确定/取消」，但勾选能力挂在**首列（树列）**的原生 `CheckStateRole` 上，走 `Common/Delegate/TreeCheckDelegate.h`（header-only，只把热区扩大到整格，且只对 `ItemIsUserCheckable` 响应）。别另开固定列居中画复选框——深度 ≥1 的行会和展开箭头叠在一起。只给叶子加可勾选标记；Service 侧 `MenuService::DeleteMenus(ids,&msg)` / `DeptService::deleteDepts(ids,&msg)` 做整批拒绝。
- 跨表事务必须同一 con：`RoleMenuDao::insertRoleWithMenus/updateRoleWithMenus/deleteRoleWithMenus` 全在一条 QSqlDatabase 上开事务，任一步失败 rollback。内部 `replacePairsInTx()`/`deletePairsOfRole()` 无事务，避免嵌套。
- **角色分配两张表**：`RoleUserDao::assignUsersToRole(roleId, checkedIds, roleRemark, con)` 同事务改 `role_user` + `user.remark`（写权限只认 remark，只改关联表无效）；勾选用户先删其所有旧绑定再插新 → **一个用户只能一个角色**；旧绑定但取消勾选的用户清 remark 回落普通用户。Service `RoleService::assignUsersToRole` 按 role_key 映射 remark，禁止超管取消自己的 admin。`role_user` 无 DDL，建议加 `UNIQUE(user_id)`。
- `Domain/Entity/RoleMenu.hpp`（联合主键 role_id+menu_id）：`fromIds()` 去重过滤排序，`toMenuIds()` 反查。
- `` `role` `` 是 MySQL 关键字，`RoleDao` 手写参数化 SQL，表名常量 `kRoleTableName` 在 `Dao/RoleDao.h`。

## 角色模块
- 系统角色 admin/teacher 在 `RoleService` 禁止删除/停用/改名/改权限标识，UI 同步置灰。teacher 由超管新增。
- `RoleAddDlg::setRole(nullptr)` 默认 `sortSpin = RoleService::search_roles_count()+1`，手工夹到 [1,255]（Qt6 `qBound<qint64>` MSVC C2666）。
- 修改/删除角色都走两表一事务：`RoleService::updateRole(role, QSet<quint32> menuIds)` → `updateRoleWithMenus()`；`deleteRoleById()` → `deleteRoleWithMenus()`。
- 路由 `/system/management/role`（+ 别名/default 兜底），菜单表须有 `is_active=1` 记录。
- 操作列第 0 个按钮是「分配」（`assign_roles.svg`）→ `AssignRole` 弹窗列出全部用户并勾选已分配者；顶部 Add 仍是新增角色。`UserAddDlg` 的二档角色下拉仍会写 remark，与分配功能构成双写源，改动角色体系时要一起收口。

## 管理端弹窗
- 三模块各一个弹窗切态：`UserAddDlg::setUser()`、`RoleAddDlg::setRole()`、`MenuAddDlg::setEditMenu()/setMenus()`，统一 `sig_saved()`，页面只 connect 一次。复用时 `setXxx()` 必须完整重填/清空。
- `UserAddDlg` 修改态账号/密码禁用；roleBox 始终 `setEnabled(isSuperAdmin())`。`MenuAddDlg` 修改态禁用上级菜单下拉。
- 两套用户新增不能混用：登录 `register_user`（昵称+随机 12 位账号）vs 管理端 `insertUser`（全字段自定义）。`searchUser_name()` 要求 12 位，管理端查重直接调 Dao。
- 敏感词库 `Common/Base/SensitiveWords.hpp`：内置 43 词，`firstMatch/contains/matches/mask`，normalize 去空白和分隔符。写入口 `register_user`/`insertUser`/`updateUser`/`modify_nickName`。

## 已知遗留
- 旧编辑弹窗 `UserUpdataDlg`/`MenuUpdataDlg`/`RoleEditDlg`/`RoleUpdateDlg` 已删。`FloatingLayout` 零引用。
- `AddUser/`、`AddRole/`、`Module/Home/HelpCenter/` 仍 git untracked。README.md 是完整架构文档，改架构顺手同步。
